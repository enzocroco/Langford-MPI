#include <bit>
#include <stdexcept>

#include "langford/kernel.hpp"

namespace langford {

std::vector<Task> generate_tasks(int n, int depth) {
    if (n < 1 || n > kMaxN) throw std::invalid_argument("generate_tasks: n out of range");
    if (depth < 1 || depth > n) throw std::invalid_argument("generate_tasks: depth must be in [1, n]");
    const Problem P(n);

    // Level 1: value n on the non-mirrored half only.
    std::vector<Task> level, next;
    for (int i = 0; i <= P.max_first; ++i) {
        const std::uint64_t occ = (1ULL << i) | (1ULL << (i + n + 1));
        level.push_back(Task{occ, n - 1, i == P.axis ? 1 : 2});
    }
    // Following levels: every valid start of the next value.
    for (int d = 1; d < depth; ++d) {
        next.clear();
        for (const Task& t : level) {
            const int k = t.k;
            std::uint64_t cand = ~t.occ & ~(t.occ >> (k + 1)) & P.valid[k];
            while (cand) {
                const int i = std::countr_zero(cand);
                cand &= cand - 1;
                next.push_back(Task{t.occ | (1ULL << i) | (1ULL << (i + k + 1)), k - 1, t.weight});
            }
        }
        level.swap(next);
    }
    return level;
}

}  // namespace langford
