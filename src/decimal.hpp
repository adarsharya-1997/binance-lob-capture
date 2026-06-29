#pragma once

#include <cstdint>
#include <optional>
#include <string_view>

constexpr int64_t kPriceScale = 100000000;
constexpr int64_t kQtyScale = 100000000;

std::optional<int64_t> parse_decimal_scaled(std::string_view text, int64_t scale);
