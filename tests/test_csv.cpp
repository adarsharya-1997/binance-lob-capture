#include "test_common.hpp"

#include "csv.hpp"

#include <sstream>
#include <string>

void test_csv_escape() {
  expect_streq(csv_escape("plain"), "plain", "plain field");
  expect_streq(csv_escape("a,b"), "\"a,b\"", "comma field");
  expect_streq(csv_escape("say \"hi\""), "\"say \"\"hi\"\"\"", "quote field");
  expect_streq(csv_escape("line\nbreak"), "\"line\nbreak\"", "newline field");
}

void test_csv_write_row() {
  std::ostringstream oss;
  write_csv_row(oss, {"a", "b", "c"});
  expect_streq(oss.str(), "a,b,c\n", "simple row");

  std::ostringstream oss2;
  write_csv_row(oss2, {"x", "has,comma", "z"});
  expect_streq(oss2.str(), "x,\"has,comma\",z\n", "quoted row");
}

void test_csv_stress() {
  std::ostringstream oss;
  for (int i = 0; i < 2000; ++i) {
    write_csv_row(oss, {std::to_string(i), "val," + std::to_string(i), "end"});
  }
  const auto s = oss.str();
  expect(s.find('\n') != std::string::npos, "stress output non-empty");
  expect(s.size() > 20000, "stress output size");
}

void test_csv() {
  RUN_SUITE(test_csv_escape);
  RUN_SUITE(test_csv_write_row);
  RUN_SUITE(test_csv_stress);
}
