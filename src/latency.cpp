#include "latency.hpp"

#include <algorithm>
#include <chrono>
#include <limits>

void LatencyStats::record(uint64_t ns) {
  samples_.push_back(ns);
  total_ += ns;
}

void LatencyStats::reset() {
  samples_.clear();
  total_ = 0;
}

uint64_t LatencyStats::min_ns() const {
  if (samples_.empty()) {
    return 0;
  }
  return *std::min_element(samples_.begin(), samples_.end());
}

uint64_t LatencyStats::max_ns() const {
  if (samples_.empty()) {
    return 0;
  }
  return *std::max_element(samples_.begin(), samples_.end());
}

uint64_t LatencyStats::mean_ns() const {
  if (samples_.empty()) {
    return 0;
  }
  return total_ / samples_.size();
}

uint64_t LatencyStats::percentile(double p) const {
  if (samples_.empty()) {
    return 0;
  }
  if (p <= 0.0) {
    return min_ns();
  }
  if (p >= 1.0) {
    return max_ns();
  }

  auto sorted = samples_;
  std::sort(sorted.begin(), sorted.end());
  const double rank = p * static_cast<double>(sorted.size() - 1);
  const size_t lo = static_cast<size_t>(rank);
  const size_t hi = std::min(lo + 1, sorted.size() - 1);
  const double frac = rank - static_cast<double>(lo);
  const double value =
      static_cast<double>(sorted[lo]) * (1.0 - frac) + static_cast<double>(sorted[hi]) * frac;
  return static_cast<uint64_t>(value);
}
