// OpenMP solvers.
//
// Backtracking: the search tree is cut at a fixed depth into independent
// tasks (see generate_tasks). Tasks have very different sizes, so the loop
// scheduling policy decides the load balance:
//   static   contiguous blocks of tasks per thread (one block each)
//   cyclic   schedule(static, 1): task i goes to thread i mod T
//   dynamic  threads grab `chunk` tasks at a time from a shared counter
//   guided   like dynamic with decreasing chunk sizes
//   tasks    no pre-generation: OpenMP tasks are spawned recursively down to
//            the cutoff depth and executed by the runtime's work queues
//
// Godfrey: the Gray-code index space is cut into ranges of equal length,
// every range costs the same, so a static distribution should suffice.

#include <omp.h>

#include <bit>
#include <stdexcept>

#include "langford/bench.hpp"
#include "langford/godfrey.hpp"
#include "langford/kernel.hpp"
#include "langford/parallel.hpp"

namespace langford {
namespace {

omp_sched_t parse_schedule(const std::string& s) {
    if (s == "static" || s == "cyclic") return omp_sched_static;
    if (s == "dynamic") return omp_sched_dynamic;
    if (s == "guided") return omp_sched_guided;
    throw std::invalid_argument("unknown OpenMP strategy: " + s);
}

// Recursive task spawning for the "tasks" strategy.
Count spawn(const Problem& P, std::uint64_t occ, int k, int level, int cutoff,
            std::vector<WorkerStats>& ws) {
    if (level >= cutoff || k == 0) {
        const double t0 = omp_get_wtime();
        NoStats st;
        const Count c = search(P, occ, k, st);
        WorkerStats& w = ws[omp_get_thread_num()];
        w.busy_s += omp_get_wtime() - t0;
        ++w.work_items;
        return c;
    }
    Count total = 0;
    std::uint64_t cand = ~occ & ~(occ >> (k + 1)) & P.valid[k];
    while (cand) {
        const int i = std::countr_zero(cand);
        cand &= cand - 1;
        const std::uint64_t child = occ | (1ULL << i) | (1ULL << (i + k + 1));
#pragma omp task default(none) shared(P, ws, total) firstprivate(child, k, level, cutoff)
        {
            const Count c = spawn(P, child, k - 1, level + 1, cutoff, ws);
#pragma omp atomic
            total += c;
        }
    }
#pragma omp taskwait
    return total;
}

}  // namespace

ParallelResult omp_backtrack(int n, int depth, const std::string& strategy, int chunk) {
    ParallelResult res;
    res.workers.assign(static_cast<std::size_t>(omp_get_max_threads()), WorkerStats{});
    if (!exists(n)) return res;
    const Problem P(n);
    auto& ws = res.workers;

    if (strategy == "tasks") {
        // Level 1 (value n, symmetry-broken) is spawned here; deeper levels in spawn().
        Count twice = 0;
#pragma omp parallel default(none) shared(P, ws, twice, n, depth)
#pragma omp single
        {
            for (int i = 0; i <= P.max_first; ++i) {
                const std::uint64_t occ = (1ULL << i) | (1ULL << (i + n + 1));
                const Count w = (i == P.axis) ? 1 : 2;
#pragma omp task default(none) shared(P, ws, twice) firstprivate(occ, w, n, depth)
                {
                    const Count c = w * spawn(P, occ, n - 1, 1, depth, ws);
#pragma omp atomic
                    twice += c;
                }
            }
        }
        res.count = twice / 2;
        for (const auto& w : ws) res.tasks += w.work_items;
        return res;
    }

    const std::vector<Task> tasks = generate_tasks(n, depth);
    res.tasks = tasks.size();
    omp_set_schedule(parse_schedule(strategy), strategy == "cyclic" ? 1 : chunk);
    const long long ntasks = static_cast<long long>(tasks.size());
    Count twice = 0;

#pragma omp parallel default(none) shared(P, tasks, ws, ntasks) reduction(+ : twice)
    {
        WorkerStats local;  // accumulated privately, written once at the end
#pragma omp for schedule(runtime) nowait
        for (long long t = 0; t < ntasks; ++t) {
            const double t0 = omp_get_wtime();
            NoStats st;
            twice += search(P, tasks[static_cast<std::size_t>(t)], st);
            local.busy_s += omp_get_wtime() - t0;
            ++local.work_items;
        }
        ws[omp_get_thread_num()] = local;
    }
    res.count = twice / 2;
    return res;
}

ParallelResult omp_godfrey(int n, const std::string& strategy, std::uint64_t ranges) {
    ParallelResult res;
    const int T = omp_get_max_threads();
    res.workers.assign(static_cast<std::size_t>(T), WorkerStats{});
    if (!exists(n)) return res;
    if (n > 24) throw std::invalid_argument("godfrey: n > 24 overflows 128-bit sums");
    const std::uint64_t steps = godfrey_steps(n);
    if (ranges == 0) ranges = static_cast<std::uint64_t>(T);
    ranges = std::min(ranges, steps);
    res.tasks = ranges;
    if (strategy != "static" && strategy != "dynamic")
        throw std::invalid_argument("godfrey strategy must be static or dynamic");
    omp_set_schedule(parse_schedule(strategy), 1);

    // OpenMP has no reduction on unsigned __int128: each thread sums locally
    // and the partial sums are combined in a critical section (T additions).
    Wide total = 0;
    auto& ws = res.workers;
    const long long nr = static_cast<long long>(ranges);
#pragma omp parallel default(none) shared(ws, total, nr, steps, ranges, n)
    {
        WorkerStats local;
        Wide sum = 0;
#pragma omp for schedule(runtime) nowait
        for (long long r = 0; r < nr; ++r) {
            const double t0 = omp_get_wtime();
            const auto [b, e] = block_range(steps, ranges, static_cast<std::uint64_t>(r));
            sum += godfrey_partial(n, b, e);
            local.busy_s += omp_get_wtime() - t0;
            ++local.work_items;
        }
#pragma omp critical
        total += sum;
        ws[omp_get_thread_num()] = local;
    }
    res.count = godfrey_finish(n, total);
    return res;
}

}  // namespace langford
