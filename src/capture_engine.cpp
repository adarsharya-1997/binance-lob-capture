#include "capture_engine.hpp"

#include "csv.hpp"
#include "json_fields.hpp"
#include "latency.hpp"
#include "metrics.hpp"
#include "replay.hpp"
#include "time_util.hpp"
#include "ws_client.hpp"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <filesystem>
#include <iostream>
#include <sstream>

namespace fs = std::filesystem;

static std::string upper_symbol(std::string s) {
  for (char& c : s) {
    c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
  }
  return s;
}

static std::string lower_symbol(std::string s) {
  for (char& c : s) {
    c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  }
  return s;
}

CaptureEngine::CaptureEngine(CaptureConfig cfg) : cfg_(std::move(cfg)) {
  for (const auto& sym : cfg_.symbols) {
    const auto upper = upper_symbol(sym);
    SymbolState state;
    state.book = std::make_unique<OrderBook>(upper);
    open_outputs(state, upper);
    states_.emplace(upper, std::move(state));
  }
}

void CaptureEngine::open_outputs(SymbolState& state, const std::string& symbol) {
  fs::create_directories(cfg_.output_dir);
  const auto date = utc_date_string();
  state.market_path = cfg_.output_dir + "/market_data_" + std::string(venue_name(cfg_.venue)) +
                      "_" + symbol + "_" + date + ".csv";
  state.orderbook_path = state.market_path;
  state.orderbook_path.replace(state.orderbook_path.size() - 4, 4, "_orderbook.csv");

  state.market_out = std::make_unique<std::ofstream>(state.market_path, std::ios::binary);
  state.orderbook_out = std::make_unique<std::ofstream>(state.orderbook_path, std::ios::binary);

  constexpr size_t kFileBuf = 64 * 1024;
  state.market_file_buf.resize(kFileBuf);
  state.orderbook_file_buf.resize(kFileBuf);
  state.market_out->rdbuf()->pubsetbuf(state.market_file_buf.data(),
                                       static_cast<std::streamsize>(state.market_file_buf.size()));
  state.orderbook_out->rdbuf()->pubsetbuf(state.orderbook_file_buf.data(),
                                          static_cast<std::streamsize>(state.orderbook_file_buf.size()));

  state.market_row.reserve(9);
  state.orderbook_row.reserve(26);

  write_csv_row(*state.market_out,
                {"recv_tsec", "recv_tnsec", "venue", "stream_kind", "shard_id", "conn_epoch",
                 "conn_seq", "symbol", "payload_json"});
  write_csv_row(*state.orderbook_out,
                {"tsec", "tnsec", "seqNo", "id", "type", "side", "bid0", "bid1", "bid2", "bid3",
                 "bid4", "bid_size0", "bid_size1", "bid_size2", "bid_size3", "bid_size4", "ask0",
                 "ask1", "ask2", "ask3", "ask4", "ask_size0", "ask_size1", "ask_size2",
                 "ask_size3", "ask_size4"});
}

std::string CaptureEngine::build_ws_url() const {
  std::ostringstream oss;
  if (cfg_.venue == Venue::Spot) {
    oss << "wss://stream.binance.com:9443/stream?streams=";
  } else {
    oss << "wss://fstream.binance.com/public/stream?streams=";
  }

  bool first = true;
  for (const auto& sym : cfg_.symbols) {
    if (!first) {
      oss << '/';
    }
    first = false;
    const auto lower = lower_symbol(sym);
    oss << lower << "@depth@100ms/" << lower << "@depth5@100ms/" << lower << "@trade";
  }
  return oss.str();
}

std::string CaptureEngine::symbol_from_stream(std::string_view stream) const {
  const auto at = stream.find('@');
  if (at == std::string_view::npos) {
    return {};
  }
  return upper_symbol(std::string(stream.substr(0, at)));
}

CaptureEngine::SymbolState& CaptureEngine::state_for(std::string_view symbol) {
  return states_.at(upper_symbol(std::string(symbol)));
}

void CaptureEngine::write_market_row(SymbolState& state, const std::string& symbol,
                                     const Timestamp& ts, StreamKind kind,
                                     const std::string& payload) {
  ++state.conn_seq;
  auto& row = state.market_row;
  row.clear();
  row.push_back(std::to_string(ts.sec));
  row.push_back(std::to_string(ts.nsec));
  row.push_back(std::string(venue_name(cfg_.venue)));
  row.push_back(std::string(stream_kind_name(kind)));
  row.push_back(std::to_string(cfg_.shard_id));
  row.push_back(std::to_string(conn_epoch_));
  row.push_back(std::to_string(state.conn_seq));
  row.push_back(symbol);
  row.push_back(payload);
  write_csv_row(*state.market_out, row);
  ++metrics_.market_rows;
}

void CaptureEngine::write_orderbook_row(SymbolState& state, const Timestamp& ts, char type,
                                        char side) {
  ++state.ob_seq;
  const auto top = state.book->top5();
  auto& row = state.orderbook_row;
  row.clear();
  row.push_back(std::to_string(ts.sec));
  row.push_back(std::to_string(ts.nsec));
  row.push_back(std::to_string(state.ob_seq));
  row.push_back(std::to_string(state.book->instrument_id()));
  row.push_back(std::string(1, type));
  row.push_back(std::string(1, side));

  for (int i = 0; i < 5; ++i) {
    row.push_back(std::to_string(top.bids[i].price));
  }
  for (int i = 0; i < 5; ++i) {
    row.push_back(std::to_string(top.bids[i].qty));
  }
  for (int i = 0; i < 5; ++i) {
    row.push_back(std::to_string(top.asks[i].price));
  }
  for (int i = 0; i < 5; ++i) {
    row.push_back(std::to_string(top.asks[i].qty));
  }

  write_csv_row(*state.orderbook_out, row);
  ++metrics_.orderbook_rows;
}

void CaptureEngine::handle_payload(const Timestamp& recv_ts, std::string_view symbol,
                                   StreamKind kind, const std::string& payload) {
  auto& state = state_for(symbol);
  std::string err;

  if (kind == StreamKind::Trade) {
    return;
  }

  if (kind == StreamKind::Depth5) {
    if (!state.book->apply_depth5(payload.data(), payload.size(), err)) {
      ++metrics_.parse_errors;
      return;
    }

    write_orderbook_row(state, recv_ts, '5', 'N');
    return;
  }

  if (!state.book->apply_depth_diff(payload.data(), payload.size(), err)) {
    ++metrics_.dropped_diffs;
    if (err == "sequence gap" || err == "pu mismatch") {
      state.book->reset();
    }
    return;
  }

  write_orderbook_row(state, recv_ts, 'D', 'N');
}

void CaptureEngine::on_message(const char* data, size_t len) {
  const auto t0 = std::chrono::steady_clock::now();
  ++metrics_.messages;
  const Timestamp recv_ts = now_timestamp();

  std::string stream;
  std::string payload;
  std::string err;
  if (!extract_stream_and_payload(data, len, stream, payload, err)) {
    ++metrics_.parse_errors;
    metrics_.e2e_latency.record(
        static_cast<uint64_t>(steady_elapsed_ns(t0, std::chrono::steady_clock::now())));
    return;
  }

  const auto kind = classify_stream(stream);
  const auto symbol = symbol_from_stream(stream);
  if (symbol.empty() || !states_.count(symbol)) {
    ++metrics_.parse_errors;
    metrics_.e2e_latency.record(
        static_cast<uint64_t>(steady_elapsed_ns(t0, std::chrono::steady_clock::now())));
    return;
  }

  auto& state = state_for(symbol);
  write_market_row(state, symbol, recv_ts, kind, payload);
  handle_payload(recv_ts, symbol, kind, payload);

  metrics_.e2e_latency.record(
      static_cast<uint64_t>(steady_elapsed_ns(t0, std::chrono::steady_clock::now())));
}

void CaptureEngine::on_connected() {
  for (auto& [sym, state] : states_) {
    (void)sym;
    state.conn_seq = 0;
    state.ob_seq = 0;
    state.book->reset();
  }
}

void CaptureEngine::on_disconnected() {
  ++conn_epoch_;
  ++metrics_.reconnects;
}

int CaptureEngine::run() {
  const auto url = build_ws_url();
  std::cerr << "connecting " << url << '\n';

  WsClient client(WsClientConfig{
      .url = url,
      .on_open = [this] { on_connected(); },
      .on_message = [this](const char* data, size_t len) { on_message(data, len); },
      .on_error = [](const std::string& msg) { std::cerr << "ws error: " << msg << '\n'; },
      .on_close = [this] { on_disconnected(); },
  });

  client.run_for_seconds(cfg_.duration_sec);
  print_metrics(metrics_);
  return 0;
}
