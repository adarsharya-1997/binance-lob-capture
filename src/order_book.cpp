#include "order_book.hpp"

#include "decimal.hpp"

#include <simdjson.h>

namespace {

template <typename Compare>
bool apply_levels(std::map<int64_t, int64_t, Compare>& book, simdjson::ondemand::array& arr,
                  std::string& err) {
  for (auto level : arr) {
    simdjson::ondemand::array pair;
    if (auto error = level.get_array().get(pair); error) {
      err = simdjson::error_message(error);
      return false;
    }

    auto it = pair.begin();
    std::string_view price_sv;
    if (auto error = (*it).get_string().get(price_sv); error) {
      err = simdjson::error_message(error);
      return false;
    }
    ++it;
    std::string_view qty_sv;
    if (auto error = (*it).get_string().get(qty_sv); error) {
      err = simdjson::error_message(error);
      return false;
    }

    const auto price = parse_decimal_scaled(price_sv, kPriceScale);
    const auto qty = parse_decimal_scaled(qty_sv, kQtyScale);
    if (!price || !qty) {
      err = "decimal parse failed";
      return false;
    }

    if (*qty == 0) {
      book.erase(*price);
    } else {
      book[*price] = *qty;
    }
  }
  return true;
}

} // namespace

int32_t instrument_id_for_symbol(std::string_view symbol) {
  uint32_t hash = 2166136261u;
  for (char c : symbol) {
    hash ^= static_cast<uint8_t>(c);
    hash *= 16777619u;
  }
  return static_cast<int32_t>(hash & 0x7fffffff);
}

OrderBook::OrderBook(std::string symbol)
    : symbol_(std::move(symbol)), instrument_id_(instrument_id_for_symbol(symbol_)) {}

void OrderBook::reset() {
  bids_.clear();
  asks_.clear();
  ready_ = false;
  have_last_u_ = false;
  last_u_ = 0;
}

void OrderBook::set_sequence_state(uint64_t u) {
  last_u_ = u;
  have_last_u_ = true;
  ready_ = true;
}

bool OrderBook::check_and_update_sequence(uint64_t U, uint64_t u, uint64_t pu,
                                          std::string& err) {
  if (!have_last_u_) {
    set_sequence_state(u);
    return true;
  }

  if (pu != 0 && pu != last_u_) {
    err = "pu mismatch";
    ready_ = false;
    return false;
  }

  if (U > last_u_ + 1) {
    err = "sequence gap";
    ready_ = false;
    return false;
  }

  if (u < last_u_) {
    err = "stale update";
    return false;
  }

  last_u_ = u;
  ready_ = true;
  return true;
}

bool OrderBook::read_sequence_fields(simdjson::ondemand::document& doc, uint64_t& U, uint64_t& u,
                                     uint64_t& pu, std::string& err) {
  if (auto error = doc["U"].get_uint64().get(U); error) {
    err = simdjson::error_message(error);
    return false;
  }
  if (auto error = doc["u"].get_uint64().get(u); error) {
    err = simdjson::error_message(error);
    return false;
  }

  pu = 0;
  auto result = doc["pu"].get_uint64();
  if (!result.error()) {
    pu = result.value_unsafe();
  }
  return true;
}

bool OrderBook::read_depth5_sequence_field(simdjson::ondemand::document& doc, uint64_t& seq,
                                            std::string& err) {
  auto last_id = doc["lastUpdateId"].get_uint64();
  if (!last_id.error()) {
    seq = last_id.value_unsafe();
    return true;
  }

  uint64_t U = 0;
  uint64_t u = 0;
  uint64_t pu = 0;
  if (read_sequence_fields(doc, U, u, pu, err)) {
    seq = u;
    return true;
  }
  return false;
}

bool OrderBook::apply_levels_from_key(simdjson::ondemand::document& doc, const char* primary,
                                      const char* fallback, bool is_bid, std::string& err) {
  simdjson::ondemand::array arr;
  if (auto error = doc[primary].get_array().get(arr); error) {
    if (auto fb_error = doc[fallback].get_array().get(arr); fb_error) {
      err = simdjson::error_message(fb_error);
      return false;
    }
  }

  if (is_bid) {
    return apply_levels(bids_, arr, err);
  }
  return apply_levels(asks_, arr, err);
}

bool OrderBook::apply_depth5(const char* payload, size_t len, std::string& err) {
  simdjson::padded_string json(payload, len);
  simdjson::ondemand::document doc;
  if (auto error = parser_.iterate(json).get(doc); error) {
    err = simdjson::error_message(error);
    return false;
  }

  uint64_t seq = 0;
  std::string seq_err;
  if (read_depth5_sequence_field(doc, seq, seq_err)) {
    set_sequence_state(seq);
  }

  bids_.clear();
  asks_.clear();
  if (!apply_levels_from_key(doc, "bids", "b", true, err)) {
    return false;
  }
  if (!apply_levels_from_key(doc, "asks", "a", false, err)) {
    return false;
  }

  ready_ = true;
  return true;
}

bool OrderBook::apply_depth_diff(const char* payload, size_t len, std::string& err) {
  simdjson::padded_string json(payload, len);
  simdjson::ondemand::document doc;
  if (auto error = parser_.iterate(json).get(doc); error) {
    err = simdjson::error_message(error);
    return false;
  }

  uint64_t U = 0;
  uint64_t u = 0;
  uint64_t pu = 0;
  if (!read_sequence_fields(doc, U, u, pu, err)) {
    return false;
  }
  if (!check_and_update_sequence(U, u, pu, err)) {
    return false;
  }

  simdjson::ondemand::array bids;
  if (auto error = doc["b"].get_array().get(bids); error) {
    err = simdjson::error_message(error);
    return false;
  }
  if (!apply_levels(bids_, bids, err)) {
    return false;
  }

  simdjson::ondemand::array asks;
  if (auto error = doc["a"].get_array().get(asks); error) {
    err = simdjson::error_message(error);
    return false;
  }
  if (!apply_levels(asks_, asks, err)) {
    return false;
  }
  return true;
}

TopOfBook OrderBook::top5() const {
  TopOfBook top{};
  int i = 0;
  for (const auto& [price, qty] : bids_) {
    if (i >= 5) {
      break;
    }
    top.bids[i++] = Level{price, qty};
  }
  i = 0;
  for (const auto& [price, qty] : asks_) {
    if (i >= 5) {
      break;
    }
    top.asks[i++] = Level{price, qty};
  }
  return top;
}
