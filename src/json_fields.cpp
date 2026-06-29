#include "json_fields.hpp"

#include "types.hpp"

#include <simdjson.h>

#include <algorithm>

StreamKind classify_stream(std::string_view stream) {
  if (stream.find("@depth5") != std::string_view::npos) {
    return StreamKind::Depth5;
  }
  if (stream.find("@depth") != std::string_view::npos) {
    return StreamKind::DepthDiff;
  }
  return StreamKind::Trade;
}

bool extract_stream_and_payload(const char* json, size_t len, std::string& stream,
                                std::string& payload, std::string& err) {
  simdjson::ondemand::parser parser;
  simdjson::padded_string padded(json, len);
  simdjson::ondemand::document doc;
  if (auto error = parser.iterate(padded).get(doc); error) {
    err = simdjson::error_message(error);
    return false;
  }

  std::string_view stream_sv;
  if (auto error = doc["stream"].get_string().get(stream_sv); error) {
    err = simdjson::error_message(error);
    return false;
  }
  stream.assign(stream_sv.begin(), stream_sv.end());

  simdjson::ondemand::value data;
  if (auto error = doc["data"].get(data); error) {
    err = simdjson::error_message(error);
    return false;
  }

  std::string_view raw;
  if (auto error = simdjson::to_json_string(data).get(raw); error) {
    err = simdjson::error_message(error);
    return false;
  }
  payload.assign(raw.begin(), raw.end());
  return true;
}

bool read_depth_sequence(const char* payload, size_t len, uint64_t& U, uint64_t& u, uint64_t& pu,
                         std::string& err) {
  simdjson::ondemand::parser parser;
  simdjson::padded_string json(payload, len);
  simdjson::ondemand::document doc;
  if (auto error = parser.iterate(json).get(doc); error) {
    err = simdjson::error_message(error);
    return false;
  }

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

bool read_depth5_last_update_id(const char* payload, size_t len, uint64_t& last_update_id,
                                std::string& err) {
  simdjson::ondemand::parser parser;
  simdjson::padded_string json(payload, len);
  simdjson::ondemand::document doc;
  if (auto error = parser.iterate(json).get(doc); error) {
    err = simdjson::error_message(error);
    return false;
  }

  if (auto error = doc["lastUpdateId"].get_uint64().get(last_update_id); error) {
    err = simdjson::error_message(error);
    return false;
  }
  return true;
}

bool read_depth5_sequence(const char* payload, size_t len, uint64_t& seq, std::string& err) {
  std::string ignored;
  if (read_depth5_last_update_id(payload, len, seq, ignored)) {
    return true;
  }

  uint64_t U = 0;
  uint64_t u = 0;
  uint64_t pu = 0;
  if (read_depth_sequence(payload, len, U, u, pu, err)) {
    seq = u;
    return true;
  }
  return false;
}

std::string minify_json_object(const char* payload, size_t len, std::string& err) {
  simdjson::ondemand::parser parser;
  simdjson::padded_string json(payload, len);
  simdjson::ondemand::document doc;
  if (auto error = parser.iterate(json).get(doc); error) {
    err = simdjson::error_message(error);
    return {};
  }

  std::string_view raw;
  if (auto error = simdjson::to_json_string(doc).get(raw); error) {
    err = simdjson::error_message(error);
    return {};
  }
  return std::string(raw.begin(), raw.end());
}
