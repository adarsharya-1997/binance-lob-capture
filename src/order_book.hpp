#pragma once

#include "types.hpp"

#include <simdjson.h>

#include <cstdint>
#include <map>
#include <optional>
#include <string>

class OrderBook {
public:
  explicit OrderBook(std::string symbol);

  void reset();
  bool ready() const { return ready_; }

  bool apply_depth5(const char* payload, size_t len, std::string& err);
  bool apply_depth_diff(const char* payload, size_t len, std::string& err);

  void set_sequence_state(uint64_t u);
  bool check_and_update_sequence(uint64_t U, uint64_t u, uint64_t pu, std::string& err);

  TopOfBook top5() const;
  int32_t instrument_id() const { return instrument_id_; }

private:
  bool apply_levels_from_key(simdjson::ondemand::document& doc, const char* primary,
                             const char* fallback, bool is_bid, std::string& err);
  bool read_sequence_fields(simdjson::ondemand::document& doc, uint64_t& U, uint64_t& u,
                            uint64_t& pu, std::string& err);
  bool read_depth5_sequence_field(simdjson::ondemand::document& doc, uint64_t& seq,
                                  std::string& err);

  std::string symbol_;
  int32_t instrument_id_;
  bool ready_ = false;
  bool have_last_u_ = false;
  uint64_t last_u_ = 0;

  simdjson::ondemand::parser parser_;
  std::map<int64_t, int64_t, std::greater<int64_t>> bids_;
  std::map<int64_t, int64_t> asks_;
};

int32_t instrument_id_for_symbol(std::string_view symbol);
