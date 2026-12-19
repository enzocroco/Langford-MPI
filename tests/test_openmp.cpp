// OpenMP solvers must return the reference count for every strategy, depth
// and thread count, including more threads than tasks.

#include <omp.h>

#include "check.hpp"
#include "langford/parallel.hpp"

using namespace langford;

TEST_CASE(backtracking_all_strategies) {
    for (const char* strategy : {"static", "cyclic", "dynamic", "guided", "tasks"}) {
        for (int threads : {1, 2, 3, 8}) {
            omp_set_num_threads(threads);
            for (int n : {3, 4, 7, 8, 11, 12}) {
                for (int depth : {1, 2, 4}) {
                    const auto res = omp_backtrack(n, std::min(depth, n), strategy, 1);
                    EXPECT_EQ(res.count, *reference_count(n));
                    if (res.count != *reference_count(n))
                        std::printf("    %s T=%d n=%d d=%d\n", strategy, threads, n, depth);
                }
            }
        }
    }
}

TEST_CASE(non_existing_orders_give_zero) {
    omp_set_num_threads(4);
    for (int n : {5, 6, 9, 10}) {
        EXPECT_EQ(omp_backtrack(n, 2, "dynamic", 1).count, 0u);
        EXPECT_EQ(omp_godfrey(n, "static", 0).count, 0u);
    }
}

TEST_CASE(godfrey_all_strategies) {
    for (const char* strategy : {"static", "dynamic"}) {
        for (int threads : {1, 3, 8}) {
            omp_set_num_threads(threads);
            for (int n : {3, 4, 7, 8, 11, 12}) {
                for (std::uint64_t ranges : {0ULL, 5ULL, 1000ULL}) {
                    EXPECT_EQ(omp_godfrey(n, strategy, ranges).count, *reference_count(n));
                }
            }
        }
    }
}

TEST_CASE(worker_stats_cover_all_tasks) {
    omp_set_num_threads(4);
    const auto res = omp_backtrack(12, 3, "dynamic", 1);
    std::uint64_t done = 0;
    for (const auto& w : res.workers) done += w.work_items;
    EXPECT_EQ(done, res.tasks);
    EXPECT_TRUE(res.imbalance() >= 1.0);
}

int main() { return check::run_all(); }
