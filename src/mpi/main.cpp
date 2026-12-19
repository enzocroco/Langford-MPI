// Pure MPI driver (one process per core).
//   mpirun -np 8 langford_mpi --n 15 --algo v3 --strategy rma --depth 4 --chunk 4
//   mpirun -np 8 langford_mpi --n 15 --algo godfrey
//
// Every rank builds the same task list (deterministic and cheap), so tasks
// are identified by their index and never sent over the network.
//   block   rank r processes a contiguous block of tasks
//   cyclic  rank r processes tasks r, r + P, r + 2P, ...
//   master  rank 0 hands out chunks of indices on request (dedicated master)
//   rma     chunks are taken from an atomic counter on rank 0 (MPI-3 RMA)
// Godfrey: the Gray-code space is split into P equal blocks.
//   --weak W  weak scaling: only the first W x P Gray-code steps are summed,
//             so every rank does exactly W steps whatever P is (the partial
//             sum is not a solution count and is not checked).

#include <mpi.h>

#include <cstdio>
#include <exception>

#include "langford/bench.hpp"
#include "langford/kernel.hpp"
#include "mpi_common.hpp"

namespace {

using namespace langford;

constexpr int kTagRequest = 1;
constexpr int kTagWork = 2;

struct LocalResult {
    Count twice = 0;
    WorkerStats stats;
};

void run_task(const Problem& P, const std::vector<Task>& tasks, std::int64_t t, LocalResult& out) {
    const double t0 = MPI_Wtime();
    NoStats st;
    out.twice += search(P, tasks[static_cast<std::size_t>(t)], st);
    out.stats.busy_s += MPI_Wtime() - t0;
    ++out.stats.work_items;
}

LocalResult backtrack(int n, int depth, const std::string& strategy, std::int64_t chunk, int rank,
                      int size, std::uint64_t& ntasks_out) {
    LocalResult res;
    if (!exists(n)) return res;
    const Problem P(n);
    const std::vector<Task> tasks = generate_tasks(n, depth);
    const auto ntasks = static_cast<std::int64_t>(tasks.size());
    ntasks_out = tasks.size();
    if (chunk < 1) chunk = 1;

    if (strategy == "block") {
        const auto [b, e] = block_range(tasks.size(), size, rank);
        for (auto t = static_cast<std::int64_t>(b); t < static_cast<std::int64_t>(e); ++t)
            run_task(P, tasks, t, res);
    } else if (strategy == "cyclic") {
        for (std::int64_t t = rank; t < ntasks; t += size) run_task(P, tasks, t, res);
    } else if (strategy == "master") {
        if (size < 2) throw std::invalid_argument("master strategy needs at least 2 ranks");
        if (rank == 0) {
            std::int64_t next = 0;
            int active = size - 1;
            while (active > 0) {
                int dummy = 0;
                MPI_Status st;
                MPI_Recv(&dummy, 1, MPI_INT, MPI_ANY_SOURCE, kTagRequest, MPI_COMM_WORLD, &st);
                const std::int64_t start = (next < ntasks) ? next : -1;  // -1: no work left
                if (start < 0) --active;
                next += chunk;
                MPI_Send(&start, 1, MPI_INT64_T, st.MPI_SOURCE, kTagWork, MPI_COMM_WORLD);
            }
        } else {
            for (;;) {
                int dummy = 0;
                std::int64_t start = 0;
                MPI_Send(&dummy, 1, MPI_INT, 0, kTagRequest, MPI_COMM_WORLD);
                MPI_Recv(&start, 1, MPI_INT64_T, 0, kTagWork, MPI_COMM_WORLD, MPI_STATUS_IGNORE);
                if (start < 0) break;
                for (std::int64_t t = start; t < std::min(start + chunk, ntasks); ++t) run_task(P, tasks, t, res);
            }
        }
    } else if (strategy == "rma") {
        mpi::SharedCounter counter(MPI_COMM_WORLD);
        for (;;) {
            const std::int64_t start = counter.fetch_add(chunk);
            if (start >= ntasks) break;
            for (std::int64_t t = start; t < std::min(start + chunk, ntasks); ++t) run_task(P, tasks, t, res);
        }
    } else {
        throw std::invalid_argument("unknown MPI strategy: " + strategy);
    }
    return res;
}

}  // namespace

int main(int argc, char** argv) {
    MPI_Init(&argc, &argv);
    int rank = 0, size = 1;
    MPI_Comm_rank(MPI_COMM_WORLD, &rank);
    MPI_Comm_size(MPI_COMM_WORLD, &size);
    int status = 0;
    try {
        const Args args(argc, argv);
        const int n = static_cast<int>(args.get_int("n", 12));
        const std::string algo = args.get("algo", "v3");
        const std::string strategy = args.get("strategy", algo == "godfrey" ? "block" : "rma");
        const int depth = static_cast<int>(args.get_int("depth", 4));
        const std::int64_t chunk = args.get_int("chunk", 1);
        const int reps = static_cast<int>(args.get_int("reps", 1));
        const auto weak = static_cast<std::uint64_t>(args.get_int("weak", 0));
        if (algo != "v3" && algo != "godfrey") throw std::invalid_argument("--algo must be v3 or godfrey");
        if (weak && algo != "godfrey") throw std::invalid_argument("--weak is only defined for godfrey");
        if (rank == 0 && args.has("header")) std::puts(csv_header());

        for (int rep = 0; rep < reps; ++rep) {
            MPI_Barrier(MPI_COMM_WORLD);
            const double t0 = MPI_Wtime();
            Count count = 0;
            std::uint64_t ntasks = 0;
            WorkerStats mine;
            if (algo == "godfrey") {
                if (n > 24) throw std::invalid_argument("godfrey: n > 24 overflows 128-bit sums");
                Wide part = 0;
                if (exists(n)) {
                    const std::uint64_t total_steps =
                        weak ? std::min(godfrey_steps(n), weak * static_cast<std::uint64_t>(size))
                             : godfrey_steps(n);
                    const auto [b, e] = block_range(total_steps, size, rank);
                    const double s0 = MPI_Wtime();
                    part = godfrey_partial(n, b, e);
                    mine = WorkerStats{MPI_Wtime() - s0, 1};
                }
                const Wide total = mpi::reduce_wide(part, MPI_COMM_WORLD);
                count = (exists(n) && !weak) ? godfrey_finish(n, total) : 0;
                ntasks = static_cast<std::uint64_t>(size);
            } else {
                const LocalResult local = backtrack(n, depth, strategy, chunk, rank, size, ntasks);
                Count twice = 0;
                MPI_Reduce(&local.twice, &twice, 1, MPI_UINT64_T, MPI_SUM, 0, MPI_COMM_WORLD);
                count = twice / 2;
                mine = local.stats;
            }
            const double t1 = MPI_Wtime();
            auto all = mpi::gather_stats({mine}, MPI_COMM_WORLD);
            if (rank == 0) {
                // The dedicated master does no counting: leave it out of the balance metric.
                if (algo != "godfrey" && strategy == "master" && !all.empty()) all.erase(all.begin());
                ParallelResult pr;
                pr.workers = all;
                Record r;
                r.impl = "mpi";
                r.algo = algo;
                r.strategy = algo == "godfrey" ? (weak ? "weak" : "block") : strategy;
                r.n = n;
                r.procs = size;
                r.depth = algo == "godfrey" ? 0 : depth;
                r.chunk = algo == "godfrey" ? static_cast<long long>(weak) : chunk;
                r.check = (weak == 0);
                if (args.has("tag")) r.strategy += "@" + args.get("tag", "");
            r.rep = rep;
                r.time_s = t1 - t0;
                r.count = count;
                r.tasks = ntasks;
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
