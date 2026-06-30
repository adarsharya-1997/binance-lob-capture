#pragma once

#include "types.hpp"

#include <iostream>

inline void print_latency(const char* label, const LatencyStats& s) {
  if (s.count() == 0) {
    std::cerr << label << " count=0\n";
    return;
  }
  std::cerr << label << " count=" << s.count() << " min_ns=" << s.min_ns()
            << " mean_ns=" << s.mean_ns() << " p50_ns=" << s.percentile(0.50)
            << " p95_ns=" << s.percentile(0.95) << " p99_ns=" << s.percentile(0.99)
            << " max_ns=" << s.max_ns() << '\n';
}

inline void print_metrics(const Metrics& m) {
  std::cerr << "metrics messages=" << m.messages << " parse_errors=" << m.parse_errors
            << " reconnects=" << m.reconnects << " market_rows=" << m.market_rows
            << " orderbook_rows=" << m.orderbook_rows << " dropped_diffs=" << m.dropped_diffs
            << '\n';
  print_latency("latency_e2e", m.e2e_latency);
}
