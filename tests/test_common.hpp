#pragma once

#include <cstring>
#include <iostream>
#include <string>

inline int g_tests_run = 0;
inline int g_tests_failed = 0;

inline void expect(bool cond, const char* msg) {
  ++g_tests_run;
  if (!cond) {
    ++g_tests_failed;
    std::cerr << "FAIL: " << msg << '\n';
  }
}

inline void expect_eq(int64_t got, int64_t want, const char* msg) {
  ++g_tests_run;
  if (got != want) {
    ++g_tests_failed;
    std::cerr << "FAIL: " << msg << " got=" << got << " want=" << want << '\n';
  }
}

inline void expect_eq(uint64_t got, uint64_t want, const char* msg) {
  expect_eq(static_cast<int64_t>(got), static_cast<int64_t>(want), msg);
}

inline void expect_streq(std::string_view got, std::string_view want, const char* msg) {
  ++g_tests_run;
  if (got != want) {
    ++g_tests_failed;
    std::cerr << "FAIL: " << msg << " got='" << got << "' want='" << want << "'\n";
  }
}

#define RUN_SUITE(fn)                                                                            \
  do {                                                                                           \
    std::cerr << "== " #fn " ==\n";                                                              \
    fn();                                                                                        \
  } while (0)

inline int test_summary() {
  std::cerr << "ran " << g_tests_run << " checks, " << g_tests_failed << " failed\n";
  return g_tests_failed == 0 ? 0 : 1;
}
