#include "test_common.hpp"

#include "types.hpp"

void test_types() {
  expect_streq(stream_kind_name(StreamKind::DepthDiff), "depth_diff", "depth_diff name");
  expect_streq(stream_kind_name(StreamKind::Depth5), "depth5", "depth5 name");
  expect_streq(stream_kind_name(StreamKind::Trade), "trade", "trade name");
  expect_streq(venue_name(Venue::Spot), "spot", "spot venue");
  expect_streq(venue_name(Venue::Usdm), "usdm", "usdm venue");
}

void test_types_suite() {
  RUN_SUITE(test_types);
}
