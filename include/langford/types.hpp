#pragma once
// Basic types and reference values for the Langford pairing problem L(2, n).

#include <cstdint>
#include <optional>

namespace langford {

using Count = std::uint64_t;

// Largest n supported by the 64-bit position masks (2n cells <= 64).
inline constexpr int kMaxN = 32;

// A Langford sequence of order n exists iff n = 0 or 3 (mod 4).
constexpr bool exists(int n) noexcept {
    return n > 0 && (n % 4 == 0 || n % 4 == 3);
}

// Number of solutions, a sequence and its mirror image counted once
// (OEIS A014552). Values beyond n = 24 do not fit in 64 bits.
inline std::optional<Count> reference_count(int n) {
    switch (n) {
        case 3:  return 1ULL;
        case 4:  return 1ULL;
        case 7:  return 26ULL;
        case 8:  return 150ULL;
        case 11: return 17'792ULL;
        case 12: return 108'144ULL;
        case 15: return 39'809'640ULL;
        case 16: return 326'721'800ULL;
        case 19: return 256'814'891'280ULL;
        case 20: return 2'636'337'861'200ULL;
        case 23: return 3'799'455'942'515'488ULL;
        case 24: return 46'845'158'056'515'936ULL;
        default:
            if (n > 0 && !exists(n)) return 0ULL;
            return std::nullopt;
    }
}

}  // namespace langford
