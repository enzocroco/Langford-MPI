#pragma once
// Godfrey's algebraic method (M. Godfrey, 2002).
//
// For x in {-1, +1}^{2n} let  S_k(x) = sum_{i=1}^{2n-k-1} x_i x_{i+k+1}.
// Expanding  prod_i x_i * prod_k S_k(x)  gives one monomial per way of
// choosing a position i_k for every value k. Summed over all x, a monomial
// survives (and contributes 2^{2n}) only if every x_j has an even exponent,
// i.e. if every cell is covered exactly once: a Langford sequence. Hence
//
//     2 L(2,n) * 2^{2n} = sum_x prod_i x_i prod_k S_k(x).
//
// The summand is unchanged under x -> -x (2n factors x_i, S_k quadratic), so
// we fix x_1 = +1 and walk the 2^{2n-1} remaining vectors in Gray-code order:
// one coordinate changes per step and every S_k is updated in O(1), giving
// O(n) work per vector.
//
// Intermediate products exceed 64 bits; they are computed modulo 2^128,
// which is exact because the final sum is below 2^127 for n <= 24.

#include <cstdint>

#include "langford/types.hpp"

namespace langford {

using Wide = unsigned __int128;

// Number of Gray-code steps for order n (x_1 fixed).
inline std::uint64_t godfrey_steps(int n) { return 1ULL << (2 * n - 1); }

// Partial sum over Gray-code indices [begin, end). Independent ranges can be
// evaluated in parallel and added.
//   godfrey_partial      factors multiplied in 64-bit groups whose product
//                        provably fits (|S_k| <= 2n-k-1), then 1-2 wide products
//   godfrey_partial_ref  one 128-bit multiplication per factor (reference)
Wide godfrey_partial(int n, std::uint64_t begin, std::uint64_t end);
Wide godfrey_partial_ref(int n, std::uint64_t begin, std::uint64_t end);

// Converts the full sum into L(2, n).
inline Count godfrey_finish(int n, Wide sum) {
    return static_cast<Count>(sum >> (2 * n));
}

}  // namespace langford
