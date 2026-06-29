#include "decimal.hpp"

#include <algorithm>
#include <cctype>

std::optional<int64_t> parse_decimal_scaled(std::string_view text, int64_t scale) {
  if (text.empty()) {
    return std::nullopt;
  }

  bool negative = false;
  size_t i = 0;
  if (text[i] == '-') {
    negative = true;
    ++i;
  } else if (text[i] == '+') {
    ++i;
  }

  int64_t whole = 0;
  while (i < text.size() && std::isdigit(static_cast<unsigned char>(text[i]))) {
    whole = whole * 10 + (text[i] - '0');
    ++i;
  }

  int64_t frac = 0;
  int64_t frac_scale = scale;
  if (i < text.size() && text[i] == '.') {
    ++i;
    while (i < text.size() && std::isdigit(static_cast<unsigned char>(text[i])) && frac_scale > 1) {
      frac_scale /= 10;
      frac = frac * 10 + (text[i] - '0');
      ++i;
    }
    while (i < text.size() && std::isdigit(static_cast<unsigned char>(text[i]))) {
      ++i;
    }
  }

  if (i != text.size()) {
    return std::nullopt;
  }

  frac *= frac_scale;
  int64_t value = whole * scale + frac;
  return negative ? -value : value;
}
