#pragma once
// Shared definitions for the parallel solvers.

#include <algorithm>
#include <cstdint>
#include <numeric>
#include <string>
#include <vector>

#include "langford/types.hpp"

namespace langford {

// Per-worker accounting, padded to a cache line so that workers updating
// their own entry never invalidate each other's line (false sharing).
struct alignas(64) WorkerStats {
    double busy_s = 0.0;           // time spent inside the counting kernels
    std::uint64_t work_items = 0;  // tasks or Gray-code ranges processed
};

struct ParallelResult {
    Count count = 0;
    std::uint64_t tasks = 0;        // number of work items generated
    std::vector<WorkerStats> workers;

    // max(busy) / mean(busy): 1 is perfect balance.
    double imbalance() const {
        if (workers.empty()) return 1.0;
        double mx = 0.0, sum = 0.0;
        for (const auto& w : workers) {
            mx = std::max(mx, w.busy_s);
            sum += w.busy_s;
        }
        const double mean = sum / static_cast<double>(workers.size());
        return mean > 0.0 ? mx / mean : 1.0;
    }
};

// Splits [0, total) into `parts` near-equal contiguous ranges; returns range p.
inline std::pair<std::uint64_t, std::uint64_t> block_range(std::uint64_t total, std::uint64_t parts,
                                                           std::uint64_t p) {
    const std::uint64_t q = total / parts, r = total % parts;
    const std::uint64_t begin = p * q + std::min(p, r);
    return {begin, begin + q + (p < r ? 1 : 0)};
}

#ifdef LANGFORD_HAVE_OPENMP
// OpenMP backtracking. strategy: static | cyclic | dynamic | guided | tasks.
// depth: number of values fixed to build the tasks (cutoff for "tasks").
// chunk: OpenMP chunk size for dynamic/guided (0 = runtime default).
ParallelResult omp_backtrack(int n, int depth, const std::string& strategy, int chunk);

// OpenMP Godfrey. strategy: static | dynamic. `ranges`: number of Gray-code
// ranges the iteration space is cut into (0 = one per thread).
ParallelResult omp_godfrey(int n, const std::string& strategy, std::uint64_t ranges);
#endif

}  // namespace langford
