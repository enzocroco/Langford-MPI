#pragma once
// Sequential solvers. Each version adds one idea to the previous one so that
// the effect of every optimisation can be measured on its own.
//
//   v0  value-driven backtracking, values 1..n, cell array, no symmetry
//   v1  v0 with the values placed from n down to 1 (most constrained first)
//   v2  v1 with the mirror symmetry broken on value n
//   v3  v2 with the board stored in a 64-bit mask (bitwise candidate search)
//   v4  position-driven backtracking on a shifted mask (kernel.hpp)
//   godfrey_ref  algebraic counting, O(n 4^n), one 128-bit product per factor
//   godfrey      same with 64-bit grouped products
//
// All solvers return the number of solutions with a sequence and its mirror
// image counted once, and optionally the number of visited search nodes.

#include <cstdint>
#include <string_view>
#include <vector>

#include "langford/types.hpp"

namespace langford {

struct SolveResult {
    Count count = 0;
    std::uint64_t nodes = 0;  // 0 when statistics were not requested
};

SolveResult solve_v0(int n, bool stats = false);
SolveResult solve_v1(int n, bool stats = false);
SolveResult solve_v2(int n, bool stats = false);
SolveResult solve_v3(int n, bool stats = false);
SolveResult solve_v4(int n, bool stats = false);
SolveResult solve_godfrey_ref(int n, bool stats = false);
SolveResult solve_godfrey(int n, bool stats = false);

using Solver = SolveResult (*)(int, bool);

// Returns nullptr for an unknown name.
Solver find_solver(std::string_view name);
const std::vector<std::string_view>& solver_names();

// --- Verification helpers (small n only) ---------------------------------

// All Langford sequences of order n, mirror images included.
std::vector<std::vector<int>> enumerate_solutions(int n);

// True if `seq` is a Langford sequence: every value 1..n appears exactly
// twice and its two occurrences are separated by exactly k cells.
bool is_langford(const std::vector<int>& seq);

}  // namespace langford
