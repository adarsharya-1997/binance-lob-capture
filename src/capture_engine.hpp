#pragma once

#include "order_book.hpp"
#include "types.hpp"

#include <fstream>
#include <functional>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

struct CaptureConfig {
  Venue venue = Venue::Spot;
  std::vector<std::string> symbols;
  std::string output_dir = "./output";
  int duration_sec = 0;
  int shard_id = 0;
};

class CaptureEngine {
public:
  explicit CaptureEngine(CaptureConfig cfg);
  int run();

private:
  struct SymbolState {
    std::unique_ptr<OrderBook> book;
    std::unique_ptr<std::ofstream> market_out;
    std::unique_ptr<std::ofstream> orderbook_out;
    uint64_t conn_seq = 0;
    uint64_t ob_seq = 0;
    std::string market_path;
    std::string orderbook_path;
    std::vector<char> market_file_buf;
    std::vector<char> orderbook_file_buf;
    std::vector<std::string> market_row;
    std::vector<std::string> orderbook_row;
  };

  void on_message(const char* data, size_t len);
  void on_connected();
  void on_disconnected();
  void handle_payload(const Timestamp& recv_ts, std::string_view symbol, StreamKind kind,
                      const std::string& payload);
  void write_market_row(SymbolState& state, const std::string& symbol, const Timestamp& ts,
                        StreamKind kind, const std::string& payload);
  void write_orderbook_row(SymbolState& state, const Timestamp& ts, char type, char side);
  std::string symbol_from_stream(std::string_view stream) const;
  SymbolState& state_for(std::string_view symbol);
  void open_outputs(SymbolState& state, const std::string& symbol);
  std::string build_ws_url() const;

  CaptureConfig cfg_;
  Metrics metrics_;
  uint64_t conn_epoch_ = 1;
  std::unordered_map<std::string, SymbolState> states_;
};
