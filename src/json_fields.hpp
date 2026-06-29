#pragma once

#include "types.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

bool extract_stream_and_payload(const char* json, size_t len, std::string& stream,
                                std::string& payload, std::string& err);

bool read_depth_sequence(const char* payload, size_t len, uint64_t& U, uint64_t& u, uint64_t& pu,
                         std::string& err);

bool read_depth5_last_update_id(const char* payload, size_t len, uint64_t& last_update_id,
                                std::string& err);

bool read_depth5_sequence(const char* payload, size_t len, uint64_t& seq, std::string& err);

StreamKind classify_stream(std::string_view stream);

std::string minify_json_object(const char* payload, size_t len, std::string& err);
