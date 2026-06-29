#include "replay.hpp"

#include "csv.hpp"
#include "json_fields.hpp"
#include "metrics.hpp"
#include "order_book.hpp"
#include "time_util.hpp"

#include <fstream>
#include <iostream>
#include <sstream>
#include <unordered_map>
#include <vector>

namespace {

std::vector<std::string> split_csv_simple(const std::string& line) {
  std::vector<std::string> fields;
  std::string cur;
  bool in_quote = false;
  for (size_t i = 0; i < line.size(); ++i) {
    const char c = line[i];
    if (in_quote) {
      if (c == '"') {
        if (i + 1 < line.size() && line[i + 1] == '"') {
          cur.push_back('"');
          ++i;
        } else {
          in_quote = false;
        }
      } else {
        cur.push_back(c);
      }
    } else if (c == ',') {
      fields.push_back(cur);
      cur.clear();
    } else if (c == '"') {
      in_quote = true;
    } else {
      cur.push_back(c);
    }
  }
  fields.push_back(cur);
  return fields;
}

void write_orderbook_row(std::ofstream& out, const Timestamp& ts, uint64_t seq, int32_t id,
                         char type, char side, const TopOfBook& top) {
  std::vector<std::string> row;
  row.reserve(26);
  row.push_back(std::to_string(ts.sec));
  row.push_back(std::to_string(ts.nsec));
  row.push_back(std::to_string(seq));
  row.push_back(std::to_string(id));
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
  write_csv_row(out, row);
}

} // namespace

int run_replay(const ReplayConfig& cfg, Metrics& metrics) {
  std::ifstream in(cfg.input_csv);
  if (!in) {
    std::cerr << "failed to open " << cfg.input_csv << '\n';
    return 1;
  }

  std::ofstream out(cfg.output_orderbook, std::ios::binary);
  if (!out) {
    std::cerr << "failed to open " << cfg.output_orderbook << '\n';
    return 1;
  }

  write_csv_row(out,
                {"tsec", "tnsec", "seqNo", "id", "type", "side", "bid0", "bid1", "bid2", "bid3",
                 "bid4", "bid_size0", "bid_size1", "bid_size2", "bid_size3", "bid_size4", "ask0",
                 "ask1", "ask2", "ask3", "ask4", "ask_size0", "ask_size1", "ask_size2",
                 "ask_size3", "ask_size4"});

  std::string line;
  std::getline(in, line);

  std::unordered_map<std::string, OrderBook> books;
  std::unordered_map<std::string, uint64_t> ob_seq_by_symbol;
  uint64_t last_epoch = 0;

  while (std::getline(in, line)) {
    if (line.empty()) {
      continue;
    }
  const auto fields = split_csv_simple(line);
    if (fields.size() < 9) {
      ++metrics.parse_errors;
      continue;
    }

    const Timestamp ts{std::stoll(fields[0]), static_cast<int32_t>(std::stoll(fields[1]))};
    const auto& stream_kind = fields[3];
    const uint64_t conn_epoch = std::stoull(fields[5]);
    const auto& symbol = fields[7];
    const auto& payload = fields[8];

    if (conn_epoch != last_epoch) {
      books.clear();
      ob_seq_by_symbol.clear();
      last_epoch = conn_epoch;
    }

    auto& book = books.try_emplace(symbol, symbol).first->second;
    std::string err;

    if (stream_kind == "trade") {
      continue;
    }

    if (stream_kind == "depth5") {
      if (!book.apply_depth5(payload.data(), payload.size(), err)) {
        ++metrics.parse_errors;
        continue;
      }
      auto& ob_seq = ob_seq_by_symbol[symbol];
      ++ob_seq;
      write_orderbook_row(out, ts, ob_seq, book.instrument_id(), '5', 'N', book.top5());
      ++metrics.orderbook_rows;
      continue;
    }

    if (stream_kind == "depth_diff") {
      if (!book.apply_depth_diff(payload.data(), payload.size(), err)) {
        ++metrics.dropped_diffs;
        if (err == "sequence gap" || err == "pu mismatch") {
          book.reset();
        }
        continue;
      }
      auto& ob_seq = ob_seq_by_symbol[symbol];
      ++ob_seq;
      write_orderbook_row(out, ts, ob_seq, book.instrument_id(), 'D', 'N', book.top5());
      ++metrics.orderbook_rows;
    }
  }

  return 0;
}
