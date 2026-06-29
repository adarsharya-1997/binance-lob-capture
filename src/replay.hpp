#pragma once

#include "types.hpp"

#include <string>

struct ReplayConfig {
  std::string input_csv;
  std::string output_orderbook;
};

int run_replay(const ReplayConfig& cfg, Metrics& metrics);
