#include "test_common.hpp"

#include "decimal.hpp"

#include <string>

void test_decimal_basic() {
  const auto p = parse_decimal_scaled("43250.12", kPriceScale);
  expect(p.has_value(), "parse price");
  expect_eq(*p, 4325012000000LL, "price value");

  const auto q = parse_decimal_scaled("0.001", kQtyScale);
  expect(q.has_value(), "parse qty");
  expect_eq(*q, 100000LL, "qty value");

  const auto zero = parse_decimal_scaled("0", kPriceScale);
  expect(zero.has_value(), "parse zero");
  expect_eq(*zero, 0LL, "zero value");

  const auto whole = parse_decimal_scaled("59232", kPriceScale);
  expect(whole.has_value(), "parse whole");
  expect_eq(*whole, 5923200000000LL, "whole scaled");
}

void test_decimal_edge_cases() {
  expect(!parse_decimal_scaled("", kPriceScale).has_value(), "empty string");
  expect(!parse_decimal_scaled("abc", kPriceScale).has_value(), "non-numeric");
  expect(!parse_decimal_scaled("12.34.56", kPriceScale).has_value(), "double dot");

  const auto neg = parse_decimal_scaled("-1.5", kPriceScale);
  expect(neg.has_value(), "negative");
  expect_eq(*neg, -150000000LL, "negative value");

  const auto trail = parse_decimal_scaled("1.234567890", kPriceScale);
  expect(trail.has_value(), "extra fraction digits");
  expect_eq(*trail, 123456789LL, "truncated fraction");
}

void test_decimal_stress() {
  for (int i = 1; i <= 5000; ++i) {
    const std::string text = std::to_string(1000 + i) + ".0";
    const auto v = parse_decimal_scaled(text, kPriceScale);
    expect(v.has_value(), "stress parse ok");
    expect_eq(*v, static_cast<int64_t>(1000 + i) * kPriceScale, "stress parse value");
  }
}

void test_decimal() {
  RUN_SUITE(test_decimal_basic);
  RUN_SUITE(test_decimal_edge_cases);
  RUN_SUITE(test_decimal_stress);
}
