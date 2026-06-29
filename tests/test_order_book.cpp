#include "test_common.hpp"

#include "order_book.hpp"

#include <cstring>
#include <string>

static const char* kDepth5Spot =
    R"({"lastUpdateId":123,"bids":[["9950.0","2.0"],["9940.0","1.0"]],"asks":[["10050.0","1.5"]],"E":1})";

static const char* kDepth5Futures =
    R"({"e":"depthUpdate","E":1,"s":"BTCUSDT","U":123,"u":123,"pu":122,"b":[["9950.0","2.0"]],"a":[["10050.0","1.5"]]})";

void test_order_book_depth5_spot() {
  OrderBook book("BTCUSDT");
  std::string err;
  expect(book.apply_depth5(kDepth5Spot, std::strlen(kDepth5Spot), err), "depth5 apply");
  const auto top = book.top5();
  expect_eq(top.bids[0].price, 995000000000LL, "best bid price");
  expect_eq(top.bids[0].qty, 200000000LL, "best bid qty");
  expect_eq(top.asks[0].price, 1005000000000LL, "best ask price");
}

void test_order_book_diff_apply() {
  OrderBook book("BTCUSDT");
  std::string err;
  expect(book.apply_depth5(kDepth5Spot, std::strlen(kDepth5Spot), err), "seed depth5");

  const char* diff =
      R"({"e":"depthUpdate","E":1,"s":"BTCUSDT","U":124,"u":124,"b":[],"a":[["10050.0","2.0"]]})";
  expect(book.apply_depth_diff(diff, std::strlen(diff), err), "depth diff apply");
  const auto top = book.top5();
  expect_eq(top.asks[0].qty, 200000000LL, "ask qty updated");
}

void test_order_book_remove_level() {
  OrderBook book("BTCUSDT");
  std::string err;
  expect(book.apply_depth5(kDepth5Spot, std::strlen(kDepth5Spot), err), "seed");
  const char* diff =
      R"({"e":"depthUpdate","E":1,"s":"BTCUSDT","U":124,"u":124,"b":[["9950.0","0"]],"a":[]})";
  expect(book.apply_depth_diff(diff, std::strlen(diff), err), "remove bid");
  const auto top = book.top5();
  expect_eq(top.bids[0].price, 994000000000LL, "next bid promoted");
}

void test_order_book_sequence_gap() {
  OrderBook book("BTCUSDT");
  std::string err;
  expect(book.apply_depth5(kDepth5Spot, std::strlen(kDepth5Spot), err), "seed");
  const char* gap =
      R"({"e":"depthUpdate","E":1,"s":"BTCUSDT","U":200,"u":200,"b":[],"a":[]})";
  expect(!book.apply_depth_diff(gap, std::strlen(gap), err), "gap rejected");
  expect_streq(err, "sequence gap", "gap error");
}

void test_order_book_pu_mismatch() {
  OrderBook book("BTCUSDT");
  std::string err;
  book.set_sequence_state(100);
  const char* bad =
      R"({"e":"depthUpdate","E":1,"s":"BTCUSDT","U":101,"u":101,"pu":50,"b":[],"a":[]})";
  expect(!book.apply_depth_diff(bad, std::strlen(bad), err), "pu mismatch rejected");
  expect_streq(err, "pu mismatch", "pu error");
}

void test_order_book_stale_diff() {
  OrderBook book("BTCUSDT");
  std::string err;
  book.set_sequence_state(200);
  const char* stale =
      R"({"e":"depthUpdate","E":1,"s":"BTCUSDT","U":199,"u":199,"b":[],"a":[]})";
  expect(!book.apply_depth_diff(stale, std::strlen(stale), err), "stale rejected");
  expect_streq(err, "stale update", "stale error");
}

void test_order_book_futures_format() {
  OrderBook book("BTCUSDT");
  std::string err;
  expect(book.apply_depth5(kDepth5Futures, std::strlen(kDepth5Futures), err), "futures depth5");
  const auto top = book.top5();
  expect_eq(top.bids[0].price, 995000000000LL, "futures bid");
}

void test_order_book_instrument_id() {
  const OrderBook a("BTCUSDT");
  const OrderBook b("BTCUSDT");
  const OrderBook c("ETHUSDT");
  expect(a.instrument_id() == b.instrument_id(), "same symbol same id");
  expect(a.instrument_id() != c.instrument_id(), "different symbol different id");
}

void test_order_book_reset() {
  OrderBook book("BTCUSDT");
  std::string err;
  expect(book.apply_depth5(kDepth5Spot, std::strlen(kDepth5Spot), err), "seed");
  book.reset();
  const auto top = book.top5();
  expect_eq(top.bids[0].price, 0LL, "reset clears bids");
  expect(!book.ready(), "reset not ready");
}

void test_order_book_stress() {
  OrderBook book("BTCUSDT");
  std::string err;
  expect(book.apply_depth5(kDepth5Spot, std::strlen(kDepth5Spot), err), "stress seed");

  for (int i = 0; i < 500; ++i) {
    const std::string diff =
        R"({"e":"depthUpdate","E":1,"s":"BTCUSDT","U":)" + std::to_string(124 + i) +
        R"(,"u":)" + std::to_string(124 + i) + R"(,"b":[["9940.0","1.0"]],"a":[]})";
    expect(book.apply_depth_diff(diff.data(), diff.size(), err), "stress diff");
  }
  const auto top = book.top5();
  expect(top.bids[0].price > 0, "stress book non-empty");
}

void test_order_book() {
  RUN_SUITE(test_order_book_depth5_spot);
  RUN_SUITE(test_order_book_diff_apply);
  RUN_SUITE(test_order_book_remove_level);
  RUN_SUITE(test_order_book_sequence_gap);
  RUN_SUITE(test_order_book_pu_mismatch);
  RUN_SUITE(test_order_book_stale_diff);
  RUN_SUITE(test_order_book_futures_format);
  RUN_SUITE(test_order_book_instrument_id);
  RUN_SUITE(test_order_book_reset);
  RUN_SUITE(test_order_book_stress);
}
