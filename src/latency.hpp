#pragma once

#include <chrono>
#include <cstdint>
#include <vector>

class LatencyStats {
public:
  void record(uint64_t ns);
  void reset();

  uint64_t count() const { return samples_.size(); }
  uint64_t total_ns() const { return total_; }
  uint64_t min_ns() const;
  uint64_t max_ns() const;
  uint64_t mean_ns() const;
  uint64_t percentile(double p) const;

private:
  std::vector<uint64_t> samples_;
  uint64_t total_ = 0;
};

inline int64_t steady_elapsed_ns(std::chrono::steady_clock::time_point start,
                                 std::chrono::steady_clock::time_point end) {
  using namespace std::chrono;
  return duration_cast<nanoseconds>(end - start).count();
}
