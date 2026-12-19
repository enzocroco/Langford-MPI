// Correctness tests for the sequential solvers, the task decomposition and
// Godfrey's method. Three independent checks are combined:
//   1. explicit enumeration + validation of every sequence (small n);
//   2. agreement with the published values (OEIS A014552);
//   3. agreement between algorithms that share no code (backtracking vs
//      algebraic counting).

#include <algorithm>
#include <set>

#include "check.hpp"
#include "langford/godfrey.hpp"
#include "langford/kernel.hpp"
#include "langford/sequential.hpp"

using namespace langford;

TEST_CASE(existence_condition) {
    for (int n = 1; n <= 24; ++n) {
        const bool expected = (n % 4 == 0 || n % 4 == 3);
        EXPECT_EQ(exists(n), expected);
    }
}

TEST_CASE(validator_rejects_bad_sequences) {
    EXPECT_TRUE(is_langford({2, 3, 1, 2, 1, 3}));
    EXPECT_TRUE(is_langford({3, 1, 2, 1, 3, 2}));   // mirror image
    EXPECT_TRUE(!is_langford({1, 2, 1, 3, 2, 3}));  // wrong gap for 3
    EXPECT_TRUE(!is_langford({1, 1, 2, 2}));
    EXPECT_TRUE(!is_langford({2, 3, 1, 2, 1}));     // odd length
    EXPECT_TRUE(!is_langford({2, 3, 1, 2, 1, 4}));  // out-of-range value
    EXPECT_TRUE(!is_langford({}));
}

TEST_CASE(enumeration_is_valid_and_complete) {
    for (int n : {3, 4, 7, 8, 11}) {
        const auto sols = enumerate_solutions(n);
        EXPECT_EQ(sols.size(), 2 * *reference_count(n));
        std::set<std::vector<int>> unique(sols.begin(), sols.end());
        EXPECT_EQ(unique.size(), sols.size());
        for (const auto& s : sols) {
            EXPECT_TRUE(is_langford(s));
            std::vector<int> mirror(s.rbegin(), s.rend());
            EXPECT_TRUE(mirror != s);            // no palindrome
            EXPECT_TRUE(unique.count(mirror));   // the mirror is a solution
        }
    }
    for (int n : {1, 2, 5, 6, 9, 10}) EXPECT_EQ(enumerate_solutions(n).size(), 0u);
}

TEST_CASE(all_solvers_match_reference) {
    for (auto name : solver_names()) {
        const Solver solve = find_solver(name);
        const int max_n = 12;
        for (int n = 1; n <= max_n; ++n) {
            const Count got = solve(n, false).count;
            EXPECT_EQ(got, *reference_count(n));
            if (got != *reference_count(n)) std::printf("    solver %s, n = %d\n", name.data(), n);
        }
    }
}

TEST_CASE(statistics_do_not_change_counts) {
    for (auto name : solver_names()) {
        const Solver solve = find_solver(name);
        const auto a = solve(11, false);
        const auto b = solve(11, true);
        EXPECT_EQ(a.count, b.count);
        EXPECT_TRUE(b.nodes > 0);
    }
}

TEST_CASE(optimisations_shrink_the_tree) {
    // Each structural optimisation must visit fewer nodes than the previous one.
    const int n = 11;
    const auto v0 = solve_v0(n, true).nodes, v1 = solve_v1(n, true).nodes;
    const auto v2 = solve_v2(n, true).nodes, v3 = solve_v3(n, true).nodes;
    const auto v4 = solve_v4(n, true).nodes;
    EXPECT_TRUE(v1 < v0);
    EXPECT_TRUE(v2 < v1);
    EXPECT_EQ(v3, v2);  // same tree, different data structure
    EXPECT_TRUE(v4 > v3);  // measured: position-driven search is worse here
}

TEST_CASE(fast_solvers_n15) {
    EXPECT_EQ(solve_v3(15).count, *reference_count(15));
    EXPECT_EQ(solve_godfrey(15).count, *reference_count(15));
}

TEST_CASE(task_decomposition_preserves_count) {
    for (int n : {7, 8, 11, 12}) {
        const Problem P(n);
        for (int depth = 1; depth <= 6; ++depth) {
            const auto tasks = generate_tasks(n, depth);
            NoStats st;
            Count twice = 0;
            for (const Task& t : tasks) twice += search(P, t, st);
            EXPECT_EQ(twice / 2, *reference_count(n));
        }
    }
}

TEST_CASE(godfrey_ranges_add_up) {
    for (int n : {7, 8, 11, 12}) {
        const std::uint64_t steps = godfrey_steps(n);
        for (std::uint64_t parts : {2ULL, 3ULL, 7ULL, 64ULL}) {
            Wide sum = 0;
            for (std::uint64_t p = 0; p < parts; ++p)
                sum += godfrey_partial(n, steps * p / parts, steps * (p + 1) / parts);
            EXPECT_EQ(godfrey_finish(n, sum), *reference_count(n));
        }
    }
}

int main() { return check::run_all(); }
