#include "langford/sequential.hpp"

#include <bit>
#include <stdexcept>
#include <string>
#include <utility>

#include "langford/godfrey.hpp"
#include "langford/kernel.hpp"

namespace langford {
namespace {

void check_order(int n) {
    if (n < 1 || n > kMaxN) throw std::invalid_argument("n must be in [1, 32], got " + std::to_string(n));
}

// ---------------------------------------------------------------------------
// v0 / v1 / v2: value-driven backtracking on a cell array.
// cells[i] == 0 means free. Value k occupies i and i + k + 1.
// ---------------------------------------------------------------------------
struct ArraySearch {
    int n;
    std::vector<int> cells;
    std::uint64_t nodes = 0;
    bool stats;

    ArraySearch(int order, bool s) : n(order), cells(2 * order, 0), stats(s) {}

    // Increasing order: k = 1, 2, ..., n.
    Count up(int k) {
        if (stats) ++nodes;
        if (k > n) return 1;
        Count c = 0;
        for (int i = 0; i + k + 1 < 2 * n; ++i) {
            if (cells[i] == 0 && cells[i + k + 1] == 0) {
                cells[i] = cells[i + k + 1] = k;
                c += up(k + 1);
                cells[i] = cells[i + k + 1] = 0;
            }
        }
        return c;
    }

    // Decreasing order: k = n, n-1, ..., 1.
    Count down(int k) {
        if (stats) ++nodes;
        if (k == 0) return 1;
        Count c = 0;
        for (int i = 0; i + k + 1 < 2 * n; ++i) {
            if (cells[i] == 0 && cells[i + k + 1] == 0) {
                cells[i] = cells[i + k + 1] = k;
                c += down(k - 1);
                cells[i] = cells[i + k + 1] = 0;
            }
        }
        return c;
    }
};

// Places value n only on first positions 0 .. (n-2)/2 and returns twice the
// number of solutions (weight 1 on the self-mirrored middle position).
template <class Place>
Count symmetric_top(int n, Place&& place) {
    const int max_first = (n - 2) / 2;
    const int axis = (n % 2 == 0) ? max_first : -1;
    Count twice = 0;
    for (int i = 0; i <= max_first; ++i) {
        const Count w = (i == axis) ? 1 : 2;
        twice += w * place(i);
    }
    return twice;
}

// ---------------------------------------------------------------------------
// v3: value-driven backtracking on a 64-bit mask (shared kernel, kernel.hpp).
// ---------------------------------------------------------------------------
template <class Stats>
SolveResult run_v3(int n) {
    const Problem P(n);
    Stats st;
    Count twice = 0;
    for (const Task& t : generate_tasks(n, 1)) twice += search(P, t, st);
    std::uint64_t nodes = 0;
    if constexpr (Stats::enabled) nodes = st.nodes + 1;  // + root
    return {twice / 2, nodes};
}

// ---------------------------------------------------------------------------
// v4: position-driven backtracking on a shifted mask.
// The leftmost free cell p must hold the first occurrence of some value k
// (every cell left of p is filled, so p - k - 1 cannot be free). The free
// cells are kept shifted so that p is bit 0; value k then needs bit k + 1
// and all candidates are  cand = (free >> 2) & unused  (bit j = value j+1).
// Symmetry: value n must start at p <= (n-2)/2, weight 1 on the axis.
// Kept as a measured negative result: it visits more nodes than v3.
// ---------------------------------------------------------------------------
struct PositionSearch {
    int n, max_first, axis;
    std::uint32_t n_bit;
    std::uint64_t nodes = 0;

    explicit PositionSearch(int order)
        : n(order), max_first((order - 2) / 2), axis(order % 2 == 0 ? (order - 2) / 2 : -1),
          n_bit(1u << (order - 1)) {}

    template <bool Stats>
    Count run(std::uint64_t free, std::uint32_t unused, int offset, int weight) {
        if constexpr (Stats) ++nodes;
        if (unused == 0) return static_cast<Count>(weight);
        if ((unused & n_bit) && offset > max_first) return 0;
        std::uint32_t cand = static_cast<std::uint32_t>(free >> 2) & unused;
        Count total = 0;
        while (cand) {
            const int j = std::countr_zero(cand);
            cand &= cand - 1;
            const std::uint64_t nf = free & ~(1ULL | (1ULL << (j + 2)));
            const int w = (j + 1 == n && offset == axis) ? 1 : weight;
            const int shift = nf ? std::countr_zero(nf) : 0;
            total += run<Stats>(nf >> shift, unused & ~(1u << j), offset + shift, w);
        }
        return total;
    }
};

template <bool Stats>
SolveResult run_v4(int n) {
    PositionSearch s(n);
    const std::uint64_t all = (n == 32) ? ~0ULL : ((1ULL << (2 * n)) - 1);
    const std::uint32_t vals = (n == 32) ? ~0u : ((1u << n) - 1);
    const Count twice = s.run<Stats>(all, vals, 0, 2);
    return {twice / 2, Stats ? s.nodes : 0};
}

}  // namespace

SolveResult solve_v0(int n, bool stats) {
    check_order(n);
    if (!exists(n)) return {0, 0};
    ArraySearch s(n, stats);
    const Count all = s.up(1);
    return {all / 2, s.nodes};
}

SolveResult solve_v1(int n, bool stats) {
    check_order(n);
    if (!exists(n)) return {0, 0};
    ArraySearch s(n, stats);
    const Count all = s.down(n);
    return {all / 2, s.nodes};
}

SolveResult solve_v2(int n, bool stats) {
    check_order(n);
    if (!exists(n)) return {0, 0};
    ArraySearch s(n, stats);
    auto place = [&](int i) {
        s.cells[i] = s.cells[i + n + 1] = n;
        const Count c = s.down(n - 1);
        s.cells[i] = s.cells[i + n + 1] = 0;
        return c;
    };
    const Count twice = symmetric_top(n, place);
    return {twice / 2, stats ? s.nodes + 1 : 0};
}

SolveResult solve_v3(int n, bool stats) {
    check_order(n);
    if (!exists(n)) return {0, 0};
    return stats ? run_v3<NodeStats>(n) : run_v3<NoStats>(n);
}

SolveResult solve_v4(int n, bool stats) {
    check_order(n);
    if (!exists(n)) return {0, 0};
    return stats ? run_v4<true>(n) : run_v4<false>(n);
}

namespace {
template <Wide (*Partial)(int, std::uint64_t, std::uint64_t)>
SolveResult run_godfrey(int n, bool stats) {
    check_order(n);
    if (n > 24) throw std::invalid_argument("godfrey: n > 24 overflows 128-bit sums");
    if (!exists(n)) return {0, 0};
    const Count c = godfrey_finish(n, Partial(n, 0, godfrey_steps(n)));
    return {c, stats ? godfrey_steps(n) : 0};
}
}  // namespace

SolveResult solve_godfrey_ref(int n, bool stats) { return run_godfrey<godfrey_partial_ref>(n, stats); }
SolveResult solve_godfrey(int n, bool stats) { return run_godfrey<godfrey_partial>(n, stats); }

const std::vector<std::string_view>& solver_names() {
    static const std::vector<std::string_view> names{"v0", "v1", "v2", "v3", "v4", "godfrey_ref", "godfrey"};
    return names;
}

Solver find_solver(std::string_view name) {
    static const std::pair<std::string_view, Solver> table[] = {
        {"v0", solve_v0}, {"v1", solve_v1}, {"v2", solve_v2},
        {"v3", solve_v3}, {"v4", solve_v4}, {"godfrey_ref", solve_godfrey_ref},
        {"godfrey", solve_godfrey},
    };
    for (const auto& [key, fn] : table)
        if (key == name) return fn;
    return nullptr;
}

// ---------------------------------------------------------------------------
// Verification helpers.
// ---------------------------------------------------------------------------
namespace {
void enumerate_rec(int n, int k, std::vector<int>& cells, std::vector<std::vector<int>>& out) {
    if (k == 0) {
        out.push_back(cells);
        return;
    }
    for (int i = 0; i + k + 1 < 2 * n; ++i) {
        if (cells[i] == 0 && cells[i + k + 1] == 0) {
            cells[i] = cells[i + k + 1] = k;
            enumerate_rec(n, k - 1, cells, out);
            cells[i] = cells[i + k + 1] = 0;
        }
    }
}
}  // namespace

std::vector<std::vector<int>> enumerate_solutions(int n) {
    check_order(n);
    std::vector<std::vector<int>> out;
    std::vector<int> cells(2 * n, 0);
    enumerate_rec(n, n, cells, out);
    return out;
}

bool is_langford(const std::vector<int>& seq) {
    if (seq.empty() || seq.size() % 2 != 0) return false;
    const int n = static_cast<int>(seq.size() / 2);
    std::vector<int> first(n + 1, -1), seen(n + 1, 0);
    for (int i = 0; i < 2 * n; ++i) {
        const int k = seq[i];
        if (k < 1 || k > n) return false;
        if (++seen[k] == 1) {
            first[k] = i;
        } else if (seen[k] > 2 || i - first[k] != k + 1) {
            return false;
        }
    }
    for (int k = 1; k <= n; ++k)
        if (seen[k] != 2) return false;
    return true;
}

}  // namespace langford
