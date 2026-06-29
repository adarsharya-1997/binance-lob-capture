#include "test_common.hpp"

#include "json_fields.hpp"
#include "types.hpp"

#include <cstring>
#include <string>

void test_classify_stream() {
  expect(classify_stream("btcusdt@depth@100ms") == StreamKind::DepthDiff, "depth diff kind");
  expect(classify_stream("btcusdt@depth5@100ms") == StreamKind::Depth5, "depth5 kind");
  expect(classify_stream("btcusdt@trade") == StreamKind::Trade, "trade kind");
}

void test_extract_envelope() {
  const char* combined =
      R"({"stream":"btcusdt@depth@100ms","data":{"e":"depthUpdate","U":1,"u":1,"b":[],"a":[]}})";
  std::string stream;
  std::string payload;
  std::string err;
  expect(extract_stream_and_payload(combined, std::strlen(combined), stream, payload, err),
         "extract ok");
  expect_streq(stream, "btcusdt@depth@100ms", "stream name");
  expect(payload.find("\"U\"") != std::string::npos, "payload has U");
}

void test_read_depth_sequence() {
  const char* payload = R"({"e":"depthUpdate","U":10,"u":12,"pu":9,"b":[],"a":[]})";
  uint64_t U = 0;
  uint64_t u = 0;
  uint64_t pu = 0;
  std::string err;
  expect(read_depth_sequence(payload, std::strlen(payload), U, u, pu, err), "read seq");
  expect_eq(U, 10ULL, "U");
  expect_eq(u, 12ULL, "u");
  expect_eq(pu, 9ULL, "pu");
}

void test_read_depth5_sequence() {
  const char* spot = R"({"lastUpdateId":42,"bids":[],"asks":[]})";
  uint64_t seq = 0;
  std::string err;
  expect(read_depth5_sequence(spot, std::strlen(spot), seq, err), "depth5 spot seq");
  expect_eq(seq, 42ULL, "lastUpdateId");

  const char* futures = R"({"e":"depthUpdate","U":1,"u":55,"pu":54,"b":[],"a":[]})";
  expect(read_depth5_sequence(futures, std::strlen(futures), seq, err), "depth5 futures seq");
  expect_eq(seq, 55ULL, "futures u");
}

void test_json_stress() {
  for (int i = 0; i < 1000; ++i) {
    const std::string json =
        R"({"stream":"btcusdt@trade","data":{"e":"trade","p":"100.","q":"1","t":)" +
        std::to_string(i) + "}}";
    std::string stream;
    std::string payload;
    std::string err;
    expect(extract_stream_and_payload(json.data(), json.size(), stream, payload, err),
           "stress extract");
    expect(classify_stream(stream) == StreamKind::Trade, "stress kind");
  }
}

void test_json() {
  RUN_SUITE(test_classify_stream);
  RUN_SUITE(test_extract_envelope);
  RUN_SUITE(test_read_depth_sequence);
  RUN_SUITE(test_read_depth5_sequence);
  RUN_SUITE(test_json_stress);
}
