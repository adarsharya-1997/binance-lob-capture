#include "time_util.hpp"

#include <ctime>
#include <iomanip>
#include <sstream>

Timestamp now_timestamp() {
  using namespace std::chrono;
  const auto now = system_clock::now().time_since_epoch();
  const auto ns = duration_cast<nanoseconds>(now).count();
  Timestamp ts;
  ts.sec = static_cast<int64_t>(ns / 1000000000LL);
  ts.nsec = static_cast<int32_t>(ns % 1000000000LL);
  return ts;
}

std::string utc_date_string() {
  const auto now = std::chrono::system_clock::now();
  const std::time_t t = std::chrono::system_clock::to_time_t(now);
  std::tm tm{};
  gmtime_r(&t, &tm);
  std::ostringstream oss;
  oss << std::put_time(&tm, "%Y-%m-%d");
  return oss.str();
}

std::string format_path_date(const Timestamp& ts) {
  const std::time_t t = static_cast<std::time_t>(ts.sec);
  std::tm tm{};
  gmtime_r(&t, &tm);
  std::ostringstream oss;
  oss << std::put_time(&tm, "%Y-%m-%d");
  return oss.str();
}
