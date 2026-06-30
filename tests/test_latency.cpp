#include "test_common.hpp"

#include "latency.hpp"

void test_latency_basic() {
  LatencyStats stats;
  stats.record(100);
  stats.record(300);
  stats.record(200);

  expect_eq(stats.count(), 3ULL, "count");
  expect_eq(stats.min_ns(), 100ULL, "min");
  expect_eq(stats.max_ns(), 300ULL, "max");
  expect_eq(stats.mean_ns(), 200ULL, "mean");
  expect_eq(stats.percentile(0.50), 200ULL, "p50");
}

void test_latency_empty() {
  LatencyStats stats;
  expect_eq(stats.count(), 0ULL, "empty count");
  expect_eq(stats.mean_ns(), 0ULL, "empty mean");
  expect_eq(stats.percentile(0.99), 0ULL, "empty p99");
}

void test_latency_percentiles() {
  LatencyStats stats;
  for (uint64_t i = 1; i <= 100; ++i) {
    stats.record(i * 1000);
  }
  expect_eq(stats.min_ns(), 1000ULL, "pctl min");
  expect_eq(stats.max_ns(), 100000ULL, "pctl max");
  expect(stats.percentile(0.99) >= 98000, "p99 high");
  expect(stats.percentile(0.50) >= 49000 && stats.percentile(0.50) <= 51000, "p50 mid");
}

void test_latency_reset() {
  LatencyStats stats;
  stats.record(500);
  stats.reset();
  expect_eq(stats.count(), 0ULL, "reset count");
}

void test_latency_stress() {
  LatencyStats stats;
  for (uint64_t i = 0; i < 10000; ++i) {
    stats.record(i % 500);
  }
  expect_eq(stats.count(), 10000ULL, "stress count");
  expect(stats.max_ns() < 500, "stress max bound");
}

void test_steady_elapsed_ns() {
  const auto t0 = std::chrono::steady_clock::now();
  const auto t1 = t0 + std::chrono::nanoseconds(2500);
  expect_eq(steady_elapsed_ns(t0, t1), 2500LL, "elapsed ns");
}

void test_latency() {
  RUN_SUITE(test_latency_basic);
  RUN_SUITE(test_latency_empty);
  RUN_SUITE(test_latency_percentiles);
  RUN_SUITE(test_latency_reset);
  RUN_SUITE(test_latency_stress);
  RUN_SUITE(test_steady_elapsed_ns);
}
