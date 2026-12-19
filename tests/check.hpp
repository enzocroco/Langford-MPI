#pragma once
// Minimal assertion helpers: the project has no external test dependency.

#include <cstdio>
#include <cstdlib>
#include <functional>
#include <string>
#include <vector>

namespace check {

inline int& failures() {
    static int f = 0;
    return f;
}

struct Case {
    std::string name;
    std::function<void()> fn;
};

inline std::vector<Case>& registry() {
    static std::vector<Case> r;
    return r;
}

struct Register {
    Register(const char* name, std::function<void()> fn) { registry().push_back({name, std::move(fn)}); }
};

inline int run_all() {
    for (const auto& c : registry()) {
        const int before = failures();
        c.fn();
        std::printf("[%s] %s\n", failures() == before ? " OK " : "FAIL", c.name.c_str());
    }
    std::printf("%d failure(s)\n", failures());
    return failures() == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}

}  // namespace check

#define TEST_CASE(name)                                         \
    static void name();                                         \
    static const check::Register name##_reg(#name, name);       \
    static void name()

#define EXPECT_TRUE(cond)                                                              \
    do {                                                                               \
        if (!(cond)) {                                                                 \
            ++check::failures();                                                       \
            std::printf("  %s:%d: expected %s\n", __FILE__, __LINE__, #cond);          \
        }                                                                              \
    } while (0)

#define EXPECT_EQ(a, b)                                                                     \
    do {                                                                                    \
        const auto va_ = (a);                                                               \
        const auto vb_ = (b);                                                               \
        if (!(va_ == vb_)) {                                                                \
            ++check::failures();                                                            \
            std::printf("  %s:%d: %s == %s failed (%llu vs %llu)\n", __FILE__, __LINE__, #a, \
                        #b, static_cast<unsigned long long>(va_),                           \
                        static_cast<unsigned long long>(vb_));                              \
        }                                                                                   \
    } while (0)
