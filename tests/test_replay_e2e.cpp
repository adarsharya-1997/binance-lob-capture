#include "test_common.hpp"

#include "csv.hpp"
#include "replay.hpp"

#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

namespace fs = std::filesystem;

static fs::path make_test_dir(const char* name) {
  const fs::path dir = fs::path(TEST_SOURCE_DIR) / "tests" / "tmp" / name;
  fs::remove_all(dir);
  fs::create_directories(dir);
  return dir;
}

static std::vector<std::string> read_lines(const fs::path& path) {
  std::ifstream in(path);
  std::vector<std::string> lines;
  std::string line;
  while (std::getline(in, line)) {
    lines.push_back(line);
  }
  return lines;
}

static size_t count_columns(const std::string& line) {
  size_t cols = 1;
  bool in_quote = false;
  for (char c : line) {
    if (c == '"') {
      in_quote = !in_quote;
    } else if (c == ',' && !in_quote) {
      ++cols;
    }
  }
  return cols;
}

static void write_market_fixture(const fs::path& market) {
  std::ofstream out(market, std::ios::binary);
  write_csv_row(out, {"recv_tsec", "recv_tnsec", "venue", "stream_kind", "shard_id", "conn_epoch",
                      "conn_seq", "symbol", "payload_json"});

  write_csv_row(out, {"1000", "0", "spot", "depth5", "0", "1", "1", "BTCUSDT",
                      R"({"lastUpdateId":100,"bids":[["100.0","1.0"]],"asks":[["101.0","2.0"]]})"});

  write_csv_row(out, {"1001", "0", "spot", "depth_diff", "0", "1", "2", "BTCUSDT",
                      R"({"e":"depthUpdate","U":101,"u":101,"b":[],"a":[["101.0","3.0"]]})"});

  write_csv_row(out, {"1002", "0", "spot", "trade", "0", "1", "3", "BTCUSDT",
                      R"({"e":"trade","p":"100.5","q":"0.1","T":1})"});

  write_csv_row(out, {"1003", "0", "spot", "depth_diff", "0", "1", "4", "BTCUSDT",
                      R"({"e":"depthUpdate","U":200,"u":200,"b":[],"a":[]})"});

  write_csv_row(out, {"1004", "0", "spot", "depth5", "0", "1", "5", "BTCUSDT",
                      R"({"lastUpdateId":200,"bids":[["100.0","1.0"]],"asks":[["101.0","2.0"]]})"});

  write_csv_row(out, {"1005", "0", "spot", "depth_diff", "0", "1", "6", "BTCUSDT",
                      R"({"e":"depthUpdate","U":201,"u":201,"b":[["99.5","4.0"]],"a":[]})"});

  write_csv_row(out, {"2000", "0", "spot", "depth5", "0", "2", "1", "BTCUSDT",
                      R"({"lastUpdateId":300,"bids":[["200.0","1.0"]],"asks":[["201.0","1.0"]]})"});
  out.close();
}

void test_replay_basic() {
  const fs::path dir = make_test_dir("e2e_basic");

  const fs::path market = dir / "market.csv";
  const fs::path ob = dir / "orderbook.csv";
  write_market_fixture(market);

  Metrics metrics{};
  expect(run_replay(ReplayConfig{market.string(), ob.string()}, metrics) == 0, "replay rc");
  expect(metrics.orderbook_rows == 5, "replay row count");
  expect(metrics.dropped_diffs >= 1, "gap diff dropped");

  const auto lines = read_lines(ob);
  expect(lines.size() == 6, "header plus 5 rows");
  expect(count_columns(lines[0]) == 26, "header columns");
  expect(count_columns(lines[1]) == 26, "data columns");
  expect(lines[1].find(",5,N,") != std::string::npos, "depth5 type");
  expect(lines.back().find(",5,N,") != std::string::npos, "last row depth5 after epoch");

  const auto last = lines.back();
  expect(lines.back().find("20000000000") != std::string::npos, "epoch2 bid price 200.0");

  fs::remove_all(dir);
}

void test_replay_epoch_reset() {
  const fs::path dir = make_test_dir("e2e_epoch");

  const fs::path market = dir / "market.csv";
  const fs::path ob = dir / "orderbook.csv";
  std::ofstream out(market, std::ios::binary);
  write_csv_row(out, {"recv_tsec", "recv_tnsec", "venue", "stream_kind", "shard_id", "conn_epoch",
                      "conn_seq", "symbol", "payload_json"});
  write_csv_row(out, {"1", "0", "spot", "depth5", "0", "1", "1", "BTCUSDT",
                      R"({"lastUpdateId":1,"bids":[["10.0","1.0"]],"asks":[["11.0","1.0"]]})"});
  write_csv_row(out, {"2", "0", "spot", "depth5", "0", "2", "1", "BTCUSDT",
                      R"({"lastUpdateId":2,"bids":[["20.0","1.0"]],"asks":[["21.0","1.0"]]})"});
  out.close();

  Metrics metrics{};
  expect(run_replay(ReplayConfig{market.string(), ob.string()}, metrics) == 0, "epoch replay");
  expect(metrics.orderbook_rows == 2, "two rows");

  const auto lines = read_lines(ob);
  expect(lines.size() >= 3, "epoch header plus rows");
  expect(lines.back().find("2000000000") != std::string::npos, "epoch2 price");

  fs::remove_all(dir);
}

void test_replay_missing_file() {
  Metrics metrics{};
  expect(run_replay(ReplayConfig{"/no/such/market.csv", "/tmp/ob.csv"}, metrics) != 0,
         "missing input fails");
}

void test_e2e_pipeline() {
  const fs::path dir = make_test_dir("e2e_full");

  const fs::path market = dir / "market.csv";
  const fs::path ob = dir / "orderbook.csv";
  write_market_fixture(market);

  Metrics m1{};
  expect(run_replay(ReplayConfig{market.string(), ob.string()}, m1) == 0, "e2e replay");

  const fs::path ob2 = dir / "orderbook2.csv";
  Metrics m2{};
  expect(run_replay(ReplayConfig{market.string(), ob2.string()}, m2) == 0, "e2e replay again");
  expect(m1.orderbook_rows == m2.orderbook_rows, "deterministic row count");

  const auto a = read_lines(ob);
  const auto b = read_lines(ob2);
  expect(a.size() == b.size(), "deterministic line count");
  for (size_t i = 1; i < a.size(); ++i) {
    expect(a[i] == b[i], "deterministic row content");
  }

  fs::remove_all(dir);
}

void test_replay_e2e() {
  RUN_SUITE(test_replay_basic);
  RUN_SUITE(test_replay_epoch_reset);
  RUN_SUITE(test_replay_missing_file);
  RUN_SUITE(test_e2e_pipeline);
}
