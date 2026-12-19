#pragma once
// Value-driven bitmask backtracking kernel (solver v3), shared by the
// sequential, OpenMP, MPI and hybrid solvers.
//
// Values are placed from n down to 1: large values have the fewest possible
// positions, so the tree is pruned early. The board is a 64-bit occupancy
// mask; value k may start at cell i iff cells i and i + k + 1 are free and
// i + k + 1 < 2n. All candidate starts are obtained in three operations:
//
//     cand = ~occ & ~(occ >> (k + 1)) & valid[k]
//
// Mirror symmetry: value n has first positions 0 .. n - 2 and the mirror maps
// i to n - 2 - i. Only i <= (n - 2) / 2 is explored. For even n the middle
// position is its own image, so it gets weight 1 instead of 2: every count
// below is *twice* the number of solutions (no Langford sequence is a
// palindrome, so no solution is counted on its own).

#include <bit>
#include <cstdint>
#include <vector>

#include "langford/types.hpp"

namespace langford {

struct Problem {
    int n = 0;
    int max_first = 0;  // largest first position explored for value n
    int axis = -1;      // self-mirrored first position of n (even n only)
    std::uint64_t valid[kMaxN + 1] = {};

    explicit Problem(int order)
        : n(order), max_first((order - 2) / 2), axis(order % 2 == 0 ? (order - 2) / 2 : -1) {
        for (int k = 1; k <= n; ++k) {
            const int starts = 2 * n - k - 1;  // i in [0, 2n - k - 2]
            valid[k] = (starts >= 64) ? ~0ULL : ((1ULL << starts) - 1);
        }
    }
};

// A node of the search tree: values k..1 remain to be placed on `occ`.
struct Task {
    std::uint64_t occ;
    int k;
    int weight;  // 2, or 1 below the self-mirrored placement of n
};

// Optional node counter, removed at compile time when not requested.
struct NoStats {
    static constexpr bool enabled = false;
    void node() noexcept {}
};
struct NodeStats {
    static constexpr bool enabled = true;
    std::uint64_t nodes = 0;
    void node() noexcept { ++nodes; }
};

// Number of completions of `occ` with values k..1 (not weighted).
template <class Stats>
Count search(const Problem& P, std::uint64_t occ, int k, Stats& stats) {
    stats.node();
    if (k == 0) return 1;
    std::uint64_t cand = ~occ & ~(occ >> (k + 1)) & P.valid[k];
    Count c = 0;
    while (cand) {
        const int i = std::countr_zero(cand);
        cand &= cand - 1;
        c += search(P, occ | (1ULL << i) | (1ULL << (i + k + 1)), k - 1, stats);
    }
    return c;
}

// Weighted contribution of a task: 2 x (solutions below it) or 1 x on the axis.
template <class Stats>
Count search(const Problem& P, const Task& t, Stats& stats) {
    return static_cast<Count>(t.weight) * search(P, t.occ, t.k, stats);
}

// Expands the tree down to `depth` >= 1 placed values (n, n-1, ...), breaking
// the mirror symmetry on value n, and returns the frontier in a deterministic
// order. Summing the weighted task counts gives 2 L(2, n).
std::vector<Task> generate_tasks(int n, int depth);

}  // namespace langford
