#include "test_common.hpp"

#include "time_util.hpp"

#include <regex>

void test_time_format() {
  const Timestamp ts{1700000000, 123456789};
  const auto s = format_path_date(ts);
  expect(std::regex_match(s, std::regex(R"(\d{4}-\d{2}-\d{2})")), "path date format");

  const auto today = utc_date_string();
  expect(std::regex_match(today, std::regex(R"(\d{4}-\d{2}-\d{2})")), "utc date format");
}

void test_now_timestamp() {
  const auto a = now_timestamp();
  const auto b = now_timestamp();
  expect(a.sec > 1600000000LL, "timestamp sec plausible");
  expect(a.nsec >= 0 && a.nsec < 1000000000, "timestamp nsec range");
  expect(b.sec >= a.sec, "timestamp monotonic sec");
}

void test_time() {
  RUN_SUITE(test_time_format);
  RUN_SUITE(test_now_timestamp);
}
