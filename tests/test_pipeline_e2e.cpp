#include "test_common.hpp"

#include "csv.hpp"
#include "json_fields.hpp"
#include "latency.hpp"
#include "order_book.hpp"
#include "replay.hpp"

#include <chrono>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace fs = std::filesystem;

static const char* kCombinedDepth =
    R"({"stream":"btcusdt@depth@100ms","data":{"e":"depthUpdate","U":101,"u":101,"b":[["100.0","1.0"]],"a":[["101.0","2.0"]]}})";

static const char* kCombinedDepth5 =
    R"({"stream":"btcusdt@depth5@100ms","data":{"lastUpdateId":100,"bids":[["100.0","1.0"]],"asks":[["101.0","2.0"]]}})";

void test_pipeline_message_latency() {
  LatencyStats stats;
  OrderBook book("BTCUSDT");
  std::ostringstream market_out;
  std::ostringstream orderbook_out;

  write_csv_row(market_out, {"recv_tsec", "recv_tnsec", "venue", "stream_kind", "shard_id",
                               "conn_epoch", "conn_seq", "symbol", "payload_json"});
  write_csv_row(orderbook_out,
                {"tsec", "tnsec", "seqNo", "id", "type", "side", "bid0", "bid1", "bid2", "bid3",
                 "bid4", "bid_size0", "bid_size1", "bid_size2", "bid_size3", "bid_size4", "ask0",
                 "ask1", "ask2", "ask3", "ask4", "ask_size0", "ask_size1", "ask_size2",
                 "ask_size3", "ask_size4"});

  for (int i = 0; i < 500; ++i) {
    const auto t0 = std::chrono::steady_clock::now();

    const char* frame = (i % 5 == 0) ? kCombinedDepth5 : kCombinedDepth;
    const size_t len = std::strlen(frame);

    std::string stream;
    std::string payload;
    std::string err;
    expect(extract_stream_and_payload(frame, len, stream, payload, err), "pipeline extract");

    const auto kind = classify_stream(stream);
    const auto top_after = [&]() {
      if (kind == StreamKind::Depth5) {
        expect(book.apply_depth5(payload.data(), payload.size(), err), "pipeline depth5");
      } else {
        expect(book.apply_depth_diff(payload.data(), payload.size(), err), "pipeline diff");
      }
      return book.top5();
    }();
    const auto top = top_after;

    std::vector<std::string> ob_row = {"1", "0", "1", std::to_string(book.instrument_id()),
                                       kind == StreamKind::Depth5 ? "5" : "D", "N"};
    for (int j = 0; j < 5; ++j) {
      ob_row.push_back(std::to_string(top.bids[j].price));
    }
    for (int j = 0; j < 5; ++j) {
      ob_row.push_back(std::to_string(top.bids[j].qty));
    }
    for (int j = 0; j < 5; ++j) {
      ob_row.push_back(std::to_string(top.asks[j].price));
    }
    for (int j = 0; j < 5; ++j) {
      ob_row.push_back(std::to_string(top.asks[j].qty));
    }
    write_csv_row(orderbook_out, ob_row);

    write_csv_row(market_out, {"1", "0", "spot", std::string(stream_kind_name(kind)), "0", "1",
                               std::to_string(i), "BTCUSDT", payload});

    stats.record(static_cast<uint64_t>(
        steady_elapsed_ns(t0, std::chrono::steady_clock::now())));
  }

  expect_eq(stats.count(), 500ULL, "pipeline samples");
  expect(stats.percentile(0.99) > 0, "pipeline p99 positive");
  expect(stats.percentile(0.99) < 50'000'000ULL, "pipeline p99 under 50ms");
  expect(stats.mean_ns() < 10'000'000ULL, "pipeline mean under 10ms");
}

void test_replay_e2e_latency() {
  const fs::path dir = fs::path(TEST_SOURCE_DIR) / "tests" / "tmp" / "e2e_latency";
  fs::remove_all(dir);
  fs::create_directories(dir);

  const fs::path market = dir / "market.csv";
  const fs::path ob = dir / "orderbook.csv";
  std::ofstream out(market, std::ios::binary);
  write_csv_row(out, {"recv_tsec", "recv_tnsec", "venue", "stream_kind", "shard_id", "conn_epoch",
                      "conn_seq", "symbol", "payload_json"});
  for (int i = 0; i < 200; ++i) {
    const bool is_depth5 = (i % 10 == 0);
    const std::string kind = is_depth5 ? "depth5" : "depth_diff";
    const std::string payload =
        is_depth5
            ? R"({"lastUpdateId":)" + std::to_string(100 + i) +
                  R"(,"bids":[["100.0","1.0"]],"asks":[["101.0","2.0"]]})"
            : R"({"e":"depthUpdate","U":)" + std::to_string(101 + i) + R"(,"u":)" +
                  std::to_string(101 + i) + R"(,"b":[["100.0","1.0"]],"a":[["101.0","2.0"]]})";
    write_csv_row(out, {std::to_string(i), "0", "spot", kind, "0", "1", std::to_string(i + 1),
                        "BTCUSDT", payload});
  }
  out.close();

  const auto t0 = std::chrono::steady_clock::now();
  Metrics metrics{};
  expect(run_replay(ReplayConfig{market.string(), ob.string()}, metrics) == 0, "replay latency");
  const auto elapsed = steady_elapsed_ns(t0, std::chrono::steady_clock::now());

  expect(metrics.orderbook_rows > 0, "replay produced rows");
  expect(elapsed > 0, "replay elapsed positive");
  expect(elapsed < 2'000'000'000LL, "replay under 2s for 200 events");

  fs::remove_all(dir);
}

void test_pipeline_e2e() {
  RUN_SUITE(test_pipeline_message_latency);
  RUN_SUITE(test_replay_e2e_latency);
}
