// Minimal host test harness: TEST(name) { CHECK(expr); CHECK_EQ(a, b); }
#pragma once
#include <cstdio>
#include <string>
#include <vector>

namespace hosttest {
struct Case {
    const char* name;
    void (*fn)(int* failures);
};
std::vector<Case>& Registry();
struct Register {
    Register(const char* name, void (*fn)(int*)) { Registry().push_back({name, fn}); }
};
}  // namespace hosttest

#define TEST(name)                                                    \
    static void name(int* hosttest_failures);                         \
    static ::hosttest::Register name##_registration(#name, &name);    \
    static void name(int* hosttest_failures)

#define CHECK(expr)                                                             \
    do {                                                                        \
        if (!(expr)) {                                                          \
            std::printf("  %s:%d: CHECK(%s) failed\n", __FILE__, __LINE__, #expr); \
            ++*hosttest_failures;                                               \
        }                                                                       \
    } while (0)

#define CHECK_EQ(actual, expected)                                                       \
    do {                                                                                 \
        const auto& hosttest_a = (actual);                                               \
        const auto& hosttest_e = (expected);                                             \
        if (!(hosttest_a == hosttest_e)) {                                               \
            std::printf("  %s:%d: %s != %s\n", __FILE__, __LINE__, #actual, #expected);  \
            ++*hosttest_failures;                                                        \
        }                                                                                \
    } while (0)
