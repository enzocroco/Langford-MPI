#include "langford/godfrey.hpp"

#include <array>
#include <bit>

namespace langford {

Wide godfrey_partial(int n, std::uint64_t begin, std::uint64_t end) {
    if (begin >= end) return 0;
    const int m = 2 * n;
    // x[pad + i] holds x_i for i in 1..m; zero padding on both sides removes
    // every bound check from the update loop (x_j = 0 outside the board).
    constexpr int pad = kMaxN + 2;
    std::array<int, 2 * pad + 2 * kMaxN + 2> x{};
    std::array<long long, kMaxN + 1> S{};

    // Gray code g(t) = t ^ (t >> 1); bit j of g gives the sign of x_{j+2}.
    const std::uint64_t g = begin ^ (begin >> 1);
    x[pad + 1] = 1;
    int sign = 1;
    for (int j = 0; j < m - 1; ++j) {
        x[pad + j + 2] = ((g >> j) & 1) ? -1 : 1;
        sign *= x[pad + j + 2];
    }
    for (int k = 1; k <= n; ++k) {
        long long s = 0;
        for (int i = 1; i + k + 1 <= m; ++i) s += x[pad + i] * x[pad + i + k + 1];
        S[k] = s;
    }

    auto term = [&]() -> Wide {
        Wide p = 1;
        for (int k = 1; k <= n; ++k) {
            if (S[k] == 0) return 0;
            p *= static_cast<Wide>(static_cast<__int128>(S[k]));  // two's complement wrap
        }
        return sign > 0 ? p : static_cast<Wide>(0) - p;
    };

    Wide sum = term();
    for (std::uint64_t t = begin + 1; t < end; ++t) {
        const int j = pad + std::countr_zero(t) + 2;  // flipped coordinate
        const int v = x[j];
        for (int k = 1; k <= n; ++k) {
            const int d = k + 1;
            S[k] -= 2 * v * (x[j - d] + x[j + d]);
        }
        x[j] = -v;
        sign = -sign;
        sum += term();
    }
    return sum;
}

}  // namespace langford
