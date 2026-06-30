#include "test_common.hpp"

#include <iostream>

void test_decimal();
void test_csv();
void test_json();
void test_time();
void test_order_book();
void test_types_suite();
void test_replay_e2e();
void test_latency();
void test_pipeline_e2e();

int main() {
  test_decimal();
  test_csv();
  test_json();
  test_time();
  test_types_suite();
  test_order_book();
  test_latency();
  test_replay_e2e();
  test_pipeline_e2e();

  const int rc = test_summary();
  if (rc == 0) {
    std::cout << "all tests passed\n";
  }
  return rc;
}
