// Minimal test harness: no third-party dependency, prints every check with its
// measured value so CI logs are usable as evidence (docs/TEST_MATRIX.md).
#pragma once

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <string>
#include <vector>

namespace check
{
struct Registry
{
    std::vector<std::pair<std::string, std::function<void()>>> tests;
    int failures = 0, checks = 0;
    static Registry& get() { static Registry r; return r; }
};

struct Register
{
    Register (const char* name, std::function<void()> fn) { Registry::get().tests.emplace_back (name, std::move (fn)); }
};

inline void expect (bool ok, const char* what, const char* file, int line)
{
    auto& r = Registry::get();
    ++r.checks;
    if (! ok) { ++r.failures; std::printf ("    FAIL %s  (%s:%d)\n", what, file, line); }
}

inline void near (double actual, double expected, double tol, const char* what, const char* file, int line)
{
    auto& r = Registry::get();
    ++r.checks;
    const bool ok = std::abs (actual - expected) <= tol || (std::isinf (actual) && actual == expected);
    std::printf ("    %s %-48s measured=%.9g expected=%.9g tol=%.3g\n", ok ? "ok  " : "FAIL", what, actual, expected, tol);
    if (! ok) { ++r.failures; std::printf ("         at %s:%d\n", file, line); }
}

inline int runAll (const char* suite)
{
    auto& r = Registry::get();
    std::printf ("== %s\n", suite);
    for (auto& [name, fn] : r.tests)
    {
        const int before = r.failures;
        std::printf ("  [%s]\n", name.c_str());
        fn();
        std::printf ("  [%s] %s\n", name.c_str(), r.failures == before ? "PASS" : "FAIL");
    }
    std::printf ("== %s: %d checks, %d failures\n", suite, r.checks, r.failures);
    return r.failures == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
} // namespace check

#define CHECK_CAT2(a, b) a##b
#define CHECK_CAT(a, b) CHECK_CAT2 (a, b)
#define TEST_CASE(name) \
    static void CHECK_CAT (test_fn_, __LINE__)(); \
    static check::Register CHECK_CAT (test_reg_, __LINE__) (name, CHECK_CAT (test_fn_, __LINE__)); \
    static void CHECK_CAT (test_fn_, __LINE__)()
#define EXPECT(cond) check::expect ((cond), #cond, __FILE__, __LINE__)
#define EXPECT_NEAR(actual, expected, tol, what) check::near ((actual), (expected), (tol), (what), __FILE__, __LINE__)
