#pragma once

#include "latency.hpp"

#include <cstdint>
#include <string>
#include <string_view>

enum class Venue { Spot, Usdm };

enum class StreamKind { DepthDiff, Depth5, Trade };

inline std::string_view stream_kind_name(StreamKind k) {
  switch (k) {
  case StreamKind::DepthDiff:
    return "depth_diff";
  case StreamKind::Depth5:
    return "depth5";
  case StreamKind::Trade:
    return "trade";
  }
  return "unknown";
}

inline std::string_view venue_name(Venue v) {
  return v == Venue::Spot ? "spot" : "usdm";
}

struct Timestamp {
  int64_t sec = 0;
  int32_t nsec = 0;
};

struct Level {
  int64_t price = 0;
  int64_t qty = 0;
};

struct TopOfBook {
  Level bids[5]{};
  Level asks[5]{};
};

struct Metrics {
  uint64_t messages = 0;
  uint64_t parse_errors = 0;
  uint64_t reconnects = 0;
  uint64_t market_rows = 0;
  uint64_t orderbook_rows = 0;
  uint64_t dropped_diffs = 0;
  LatencyStats e2e_latency;
};
