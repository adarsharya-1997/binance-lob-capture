#pragma once

#include "types.hpp"

#include <iostream>

inline void print_metrics(const Metrics& m) {
  std::cerr << "metrics messages=" << m.messages << " parse_errors=" << m.parse_errors
            << " reconnects=" << m.reconnects << " market_rows=" << m.market_rows
            << " orderbook_rows=" << m.orderbook_rows << " dropped_diffs=" << m.dropped_diffs
            << '\n';
}
