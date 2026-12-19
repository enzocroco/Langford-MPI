// Hybrid MPI + OpenMP driver: one MPI process per node (or socket), OpenMP
// threads inside it. Fewer processes means fewer messages and one task list
// per node instead of one per core.
//   mpirun -np 2 langford_hybrid --n 15 --algo v3 --strategy rma --depth 5 --chunk 8
//
// Backtracking strategies:
//   static  tasks dealt cyclically to the ranks, OpenMP dynamic loop inside
//   rma     every thread of every rank takes chunks from the global atomic
//           counter (needs MPI_THREAD_MULTIPLE): one shared work queue
// Godfrey: Gray-code space split into P blocks, each block into T ranges.

#include <mpi.h>
#include <omp.h>

#include <cstdio>
#include <exception>

#include "langford/bench.hpp"
#include "langford/kernel.hpp"
#include "mpi_common.hpp"

namespace {

using namespace langford;

struct HybridResult {
    Count twice = 0;
    std::vector<WorkerStats> threads;
    std::uint64_t ntasks = 0;
};

HybridResult backtrack(int n, int depth, const std::string& strategy, std::int64_t chunk, int rank,
                       int size, bool thread_multiple) {
    HybridResult res;
    res.threads.assign(static_cast<std::size_t>(omp_get_max_threads()), WorkerStats{});
    if (!exists(n)) return res;
    const Problem P(n);
    const std::vector<Task> tasks = generate_tasks(n, depth);
    const auto ntasks = static_cast<std::int64_t>(tasks.size());
    res.ntasks = tasks.size();
    if (chunk < 1) chunk = 1;
    Count twice = 0;
    auto& ws = res.threads;

    if (strategy == "static") {
        const std::int64_t mine = (ntasks > rank) ? (ntasks - rank + size - 1) / size : 0;
#pragma omp parallel default(none) shared(P, tasks, ws, mine, rank, size, chunk) reduction(+ : twice)
        {
            WorkerStats local;
#pragma omp for schedule(dynamic, chunk) nowait
            for (std::int64_t i = 0; i < mine; ++i) {
                const double t0 = omp_get_wtime();
                NoStats st;
                twice += search(P, tasks[static_cast<std::size_t>(rank + i * size)], st);
                local.busy_s += omp_get_wtime() - t0;
                ++local.work_items;
            }
            ws[omp_get_thread_num()] = local;
        }
    } else if (strategy == "rma") {
        if (!thread_multiple) throw std::runtime_error("rma strategy needs MPI_THREAD_MULTIPLE");
        mpi::SharedCounter counter(MPI_COMM_WORLD);
#pragma omp parallel default(none) shared(P, tasks, ws, ntasks, chunk, counter) reduction(+ : twice)
        {
            WorkerStats local;
            for (;;) {
                const std::int64_t start = counter.fetch_add(chunk);
                if (start >= ntasks) break;
                const double t0 = omp_get_wtime();
                NoStats st;
                for (std::int64_t t = start; t < std::min(start + chunk, ntasks); ++t) {
                    twice += search(P, tasks[static_cast<std::size_t>(t)], st);
                    ++local.work_items;
                }
                local.busy_s += omp_get_wtime() - t0;
            }
            ws[omp_get_thread_num()] = local;
        }
    } else {
        throw std::invalid_argument("unknown hybrid strategy: " + strategy);
    }
    res.twice = twice;
    return res;
}

HybridResult godfrey(int n, int rank, int size, Wide& part) {
    HybridResult res;
    const int T = omp_get_max_threads();
    res.threads.assign(static_cast<std::size_t>(T), WorkerStats{});
    res.ntasks = static_cast<std::uint64_t>(size) * T;
    part = 0;
    if (!exists(n)) return res;
    const auto range = block_range(godfrey_steps(n), size, rank);
    const std::uint64_t rb = range.first, re = range.second;
    auto& ws = res.threads;
    Wide total = 0;
#pragma omp parallel default(none) shared(ws, total, rb, re, n, T)
    {
        const int t = omp_get_thread_num();
        const auto sub = block_range(re - rb, static_cast<std::uint64_t>(T), static_cast<std::uint64_t>(t));
        const double t0 = omp_get_wtime();
        const Wide s = godfrey_partial(n, rb + sub.first, rb + sub.second);
        ws[t] = WorkerStats{omp_get_wtime() - t0, 1};
#pragma omp critical
        total += s;
    }
    part = total;
    return res;
}

}  // namespace

int main(int argc, char** argv) {
    int provided = 0;
    MPI_Init_thread(&argc, &argv, MPI_THREAD_MULTIPLE, &provided);
    const bool thread_multiple = provided >= MPI_THREAD_MULTIPLE;
    int rank = 0, size = 1;
    MPI_Comm_rank(MPI_COMM_WORLD, &rank);
    MPI_Comm_size(MPI_COMM_WORLD, &size);
    int status = 0;
    try {
        const Args args(argc, argv);
        const int n = static_cast<int>(args.get_int("n", 12));
        const std::string algo = args.get("algo", "v3");
        const std::string strategy = args.get("strategy", algo == "godfrey" ? "block" : "rma");
        const int depth = static_cast<int>(args.get_int("depth", 5));
        const std::int64_t chunk = args.get_int("chunk", 4);
        const int reps = static_cast<int>(args.get_int("reps", 1));
        if (args.has("threads")) omp_set_num_threads(static_cast<int>(args.get_int("threads", 1)));
        if (algo != "v3" && algo != "godfrey") throw std::invalid_argument("--algo must be v3 or godfrey");
        if (algo == "godfrey" && n > 24) throw std::invalid_argument("godfrey: n > 24 overflows 128-bit sums");
        if (rank == 0 && args.has("header")) std::puts(csv_header());

        for (int rep = 0; rep < reps; ++rep) {
            MPI_Barrier(MPI_COMM_WORLD);
            const double t0 = MPI_Wtime();
            Count count = 0;
            HybridResult local;
            if (algo == "godfrey") {
                Wide part = 0;
                local = godfrey(n, rank, size, part);
                const Wide total = mpi::reduce_wide(part, MPI_COMM_WORLD);
                count = exists(n) ? godfrey_finish(n, total) : 0;
            } else {
                local = backtrack(n, depth, strategy, chunk, rank, size, thread_multiple);
                Count twice = 0;
                MPI_Reduce(&local.twice, &twice, 1, MPI_UINT64_T, MPI_SUM, 0, MPI_COMM_WORLD);
                count = twice / 2;
            }
            const double t1 = MPI_Wtime();
            const auto all = mpi::gather_stats(local.threads, MPI_COMM_WORLD);
            if (rank == 0) {
                ParallelResult pr;
                pr.workers = all;
                Record r;
                r.impl = "hybrid";
                r.algo = algo;
                r.strategy = algo == "godfrey" ? "block" : strategy;
                r.n = n;
                r.procs = size;
                r.threads = static_cast<int>(local.threads.size());
                r.depth = algo == "godfrey" ? 0 : depth;
                r.chunk = algo == "godfrey" ? 0 : chunk;
                if (args.has("tag")) r.strategy += "@" + args.get("tag", "");
            r.rep = rep;
                r.time_s = t1 - t0;
                r.count = count;
                r.tasks = local.ntasks;
                r.imbalance = pr.imbalance();
                if (!print_record(r)) status = 1;
            }
        }
    } catch (const std::exception& e) {
        std::fprintf(stderr, "rank %d error: %s\n", rank, e.what());
        MPI_Abort(MPI_COMM_WORLD, 2);
    }
    MPI_Bcast(&status, 1, MPI_INT, 0, MPI_COMM_WORLD);
    MPI_Finalize();
    return status;
}
