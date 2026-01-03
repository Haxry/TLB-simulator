/**
 * ==============================================================================================
 * File: mini_gtest.hpp
 * Purpose:
 *   A tiny, dependency-free, header-only unit-test framework that mimics the subset of the
 *   GoogleTest API used by this project (TEST, EXPECT_*, ASSERT_TRUE, RUN_ALL_TESTS).
 *
 *   Why bundled instead of real GoogleTest?
 *     GoogleTest isn't installed on every machine and may need network access to fetch.
 *     This lets `g++ tlb_tests.cpp -o tlb_tests && ./tlb_tests` work out of the box.
 *     The test file (tlb_tests.cpp) is written in genuine GoogleTest syntax, so switching
 *     to the real library is just: replace `#include "mini_gtest.hpp"` with
 *     `#include <gtest/gtest.h>` and link against -lgtest -lgtest_main.
 * ==============================================================================================
 */
#ifndef MINI_GTEST_HPP
#define MINI_GTEST_HPP

#include <iostream>
#include <sstream>
#include <string>
#include <vector>
#include <functional>

namespace minitest {

struct TestCase {
    std::string suite;
    std::string name;
    std::function<void()> fn;
};

inline std::vector<TestCase>& registry() { static std::vector<TestCase> r; return r; }
inline int& currentFailures()            { static int c = 0; return c; }

struct Registrar {
    Registrar(const std::string& suite, const std::string& name, std::function<void()> fn) {
        registry().push_back({suite, name, std::move(fn)});
    }
};

inline int runAll() {
    const auto& tests = registry();
    int passed = 0, failed = 0;
    std::cout << "========================================================\n";
    std::cout << "  Running " << tests.size() << " test(s)\n";
    std::cout << "========================================================\n";
    for (const auto& t : tests) {
        currentFailures() = 0;
        const std::string full = t.suite + "." + t.name;
        try {
            t.fn();
        } catch (const std::exception& e) {
            currentFailures()++;
            std::cerr << "  [EXCEPTION] " << e.what() << "\n";
        } catch (...) {
            currentFailures()++;
            std::cerr << "  [EXCEPTION] unknown\n";
        }
        if (currentFailures() == 0) {
            std::cout << "  [ PASS ] " << full << "\n";
            ++passed;
        } else {
            std::cout << "  [ FAIL ] " << full << "\n";
            ++failed;
        }
    }
    std::cout << "--------------------------------------------------------\n";
    std::cout << "  TOTAL: " << tests.size() << "   PASSED: " << passed
              << "   FAILED: " << failed << "\n";
    std::cout << "========================================================\n";
    return failed == 0 ? 0 : 1;
}

} // namespace minitest

// ---- Test declaration macro (GoogleTest-style) -----------------------------
#define TEST(suite, name)                                                      \
    static void suite##_##name##_body();                                       \
    static ::minitest::Registrar suite##_##name##_reg(                         \
        #suite, #name, suite##_##name##_body);                                 \
    static void suite##_##name##_body()

// ---- Assertion macros ------------------------------------------------------
#define MT_REPORT(expr_str)                                                    \
    do {                                                                       \
        ::minitest::currentFailures()++;                                       \
        std::cerr << "    [FAIL] " << __FILE__ << ":" << __LINE__              \
                  << "  " << expr_str << "\n";                                 \
    } while (0)

#define EXPECT_TRUE(cond)                                                      \
    do { if (!(cond)) MT_REPORT("EXPECT_TRUE(" #cond ")"); } while (0)

#define EXPECT_FALSE(cond)                                                     \
    do { if ((cond)) MT_REPORT("EXPECT_FALSE(" #cond ")"); } while (0)

#define MT_BINOP(a, b, op, opname)                                             \
    do {                                                                       \
        auto _va = (a); auto _vb = (b);                                        \
        if (!(_va op _vb)) {                                                   \
            std::ostringstream _oss;                                           \
            _oss << opname "(" #a ", " #b ")  ->  " << _va << " vs " << _vb;   \
            MT_REPORT(_oss.str());                                             \
        }                                                                      \
    } while (0)

#define EXPECT_EQ(a, b) MT_BINOP(a, b, ==, "EXPECT_EQ")
#define EXPECT_NE(a, b) MT_BINOP(a, b, !=, "EXPECT_NE")
#define EXPECT_GE(a, b) MT_BINOP(a, b, >=, "EXPECT_GE")
#define EXPECT_LE(a, b) MT_BINOP(a, b, <=, "EXPECT_LE")
#define EXPECT_GT(a, b) MT_BINOP(a, b, >,  "EXPECT_GT")
#define EXPECT_LT(a, b) MT_BINOP(a, b, <,  "EXPECT_LT")

// ASSERT_TRUE aborts the current test body (return) on failure.
#define ASSERT_TRUE(cond)                                                      \
    do { if (!(cond)) { MT_REPORT("ASSERT_TRUE(" #cond ")"); return; } } while (0)

#define RUN_ALL_TESTS() ::minitest::runAll()

#endif // MINI_GTEST_HPP
