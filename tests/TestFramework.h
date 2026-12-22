#pragma once

// Minimal self-contained test framework (no external dependencies).

#include <cmath>
#include <cstdio>
#include <functional>
#include <string>
#include <vector>

namespace mod8test
{

struct TestCase
{
    const char* name;
    std::function<void()> fn;
};

inline std::vector<TestCase>& registry()
{
    static std::vector<TestCase> r;
    return r;
}

inline int& failures()
{
    static int f = 0;
    return f;
}

struct Registrar
{
    Registrar (const char* name, std::function<void()> fn) { registry().push_back ({ name, std::move (fn) }); }
};

} // namespace mod8test

#define MOD8_CONCAT2(a, b) a##b
#define MOD8_CONCAT(a, b) MOD8_CONCAT2 (a, b)

#define TEST_CASE(name)                                                                  \
    static void MOD8_CONCAT (test_fn_, __LINE__)();                                      \
    static mod8test::Registrar MOD8_CONCAT (test_reg_, __LINE__) (name, MOD8_CONCAT (test_fn_, __LINE__)); \
    static void MOD8_CONCAT (test_fn_, __LINE__)()

#define CHECK(cond)                                                                      \
    do                                                                                   \
    {                                                                                    \
        if (! (cond))                                                                    \
        {                                                                                \
            std::printf ("    FAILED %s:%d: %s\n", __FILE__, __LINE__, #cond);           \
            ++mod8test::failures();                                                      \
        }                                                                                \
    } while (0)

#define CHECK_NEAR(a, b, tol)                                                            \
    do                                                                                   \
    {                                                                                    \
        const double va_ = (double) (a), vb_ = (double) (b);                             \
        if (! (std::abs (va_ - vb_) <= (double) (tol)))                                  \
        {                                                                                \
            std::printf ("    FAILED %s:%d: %s = %.9g, expected %.9g (tol %g)\n",        \
                         __FILE__, __LINE__, #a, va_, vb_, (double) (tol));              \
            ++mod8test::failures();                                                      \
        }                                                                                \
    } while (0)
