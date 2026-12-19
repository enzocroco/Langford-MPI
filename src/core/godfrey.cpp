#include "langford/godfrey.hpp"

#include <array>
#include <bit>

namespace langford {
namespace {

// Splits the factors S_1..S_n into consecutive groups whose product is
// guaranteed to fit in a signed 64-bit integer, using |S_k| <= 2n - k - 1.
// group_end[g] is one past the last k of group g.
struct Groups {
    int count = 0;
    std::array<int, kMaxN + 1> end{};

    explicit Groups(int n) {
        const unsigned __int128 limit = static_cast<unsigned __int128>(INT64_MAX);
        unsigned __int128 bound = 1;
        for (int k = 1; k <= n; ++k) {
            const auto b = static_cast<unsigned __int128>(2 * n - k - 1);
            if (bound * b > limit) {
                end[count++] = k;
                bound = 1;
            }
            bound *= b;
        }
        end[count++] = n + 1;
    }
};

template <bool Grouped>
Wide partial(int n, std::uint64_t begin, std::uint64_t end) {
    if (begin >= end) return 0;
    const int m = 2 * n;
    // x[pad + i] holds x_i for i in 1..m; zero padding on both sides removes
    // every bound check from the update loop (x_j = 0 outside the board).
    constexpr int pad = kMaxN + 2;
    // xr is x mirrored (xr[pad + m + 1 - i] = x_i) so that both neighbours
    // x_{j-d} and x_{j+d} are read with increasing addresses: the S update
    // loop becomes contiguous and the compiler vectorises it.
    std::array<int, 2 * pad + 2 * kMaxN + 2> x{}, xr{};
    std::array<int, kMaxN + 2> S{};
    const Groups groups(n);

    // Gray code g(t) = t ^ (t >> 1); bit j of g gives the sign of x_{j+2}.
    const std::uint64_t g = begin ^ (begin >> 1);
    x[pad + 1] = 1;
    int sign = 1;
    for (int j = 0; j < m - 1; ++j) {
        x[pad + j + 2] = ((g >> j) & 1) ? -1 : 1;
        sign *= x[pad + j + 2];
    }
    for (int i = 1; i <= m; ++i) xr[pad + m + 1 - i] = x[pad + i];
    for (int k = 1; k <= n; ++k) {
        int s = 0;
        for (int i = 1; i + k + 1 <= m; ++i) s += x[pad + i] * x[pad + i + k + 1];
        S[k] = s;
    }

    // prod_k S_k modulo 2^128 (two's complement wrap is exact, see header).
    auto term = [&]() -> Wide {
        Wide p = 1;
        if constexpr (Grouped) {
            int k = 1;
            for (int gi = 0; gi < groups.count; ++gi) {
                long long q = 1;
                for (; k < groups.end[gi]; ++k) q *= S[k];
                p *= static_cast<Wide>(static_cast<__int128>(q));  // no branch: zeros propagate
            }
        } else {
            for (int k = 1; k <= n; ++k) {
                if (S[k] == 0) return 0;
                p *= static_cast<Wide>(static_cast<__int128>(S[k]));
            }
        }
        return sign > 0 ? p : static_cast<Wide>(0) - p;
    };

    Wide sum = term();
    for (std::uint64_t t = begin + 1; t < end; ++t) {
        const int i = std::countr_zero(t) + 2;  // flipped coordinate x_i
        const int j = pad + i;                  // x_{i+d}  = x[j + d]
        const int r = pad + m + 1 - i;          // x_{i-d}  = xr[r + d]
        const int v2 = 2 * x[j];
        for (int k = 1; k <= n; ++k) S[k] -= v2 * (xr[r + k + 1] + x[j + k + 1]);
        x[j] = -x[j];
        xr[r] = -xr[r];
        sign = -sign;
        sum += term();
    }
    return sum;
}

}  // namespace

Wide godfrey_partial(int n, std::uint64_t begin, std::uint64_t end) {
    return partial<true>(n, begin, end);
}

Wide godfrey_partial_ref(int n, std::uint64_t begin, std::uint64_t end) {
    return partial<false>(n, begin, end);
}

}  // namespace langford
