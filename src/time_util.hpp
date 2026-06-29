#pragma once

#include "types.hpp"

#include <chrono>
#include <string>

Timestamp now_timestamp();
std::string utc_date_string();
std::string format_path_date(const Timestamp& ts);
