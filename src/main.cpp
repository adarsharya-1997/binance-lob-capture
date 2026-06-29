#include "capture_engine.hpp"
#include "metrics.hpp"
#include "replay.hpp"
#include "types.hpp"

#include <cstring>
#include <iostream>
#include <string>
#include <vector>

namespace {

void print_usage() {
  std::cerr
      << "Usage:\n"
      << "  binance_capture --venue spot|usdm --symbols SYM[,SYM...] --output-dir DIR "
         "[--duration SEC] [--shard-id N]\n"
      << "  binance_capture --replay INPUT.csv --output-orderbook OUTPUT.csv\n";
}

bool parse_venue(const char* text, Venue& out) {
  if (std::strcmp(text, "spot") == 0) {
    out = Venue::Spot;
    return true;
  }
  if (std::strcmp(text, "usdm") == 0) {
    out = Venue::Usdm;
    return true;
  }
  return false;
}

std::vector<std::string> split_symbols(const std::string& text) {
  std::vector<std::string> out;
  std::string cur;
  for (char c : text) {
    if (c == ',') {
      if (!cur.empty()) {
        out.push_back(cur);
        cur.clear();
      }
    } else {
      cur.push_back(c);
    }
  }
  if (!cur.empty()) {
    out.push_back(cur);
  }
  return out;
}

} // namespace

int main(int argc, char** argv) {
  ReplayConfig replay_cfg;
  bool replay_mode = false;
  CaptureConfig capture_cfg;

  for (int i = 1; i < argc; ++i) {
    const char* arg = argv[i];
    if (std::strcmp(arg, "--replay") == 0 && i + 1 < argc) {
      replay_cfg.input_csv = argv[++i];
      replay_mode = true;
    } else if (std::strcmp(arg, "--output-orderbook") == 0 && i + 1 < argc) {
      replay_cfg.output_orderbook = argv[++i];
    } else if (std::strcmp(arg, "--venue") == 0 && i + 1 < argc) {
      if (!parse_venue(argv[++i], capture_cfg.venue)) {
        print_usage();
        return 1;
      }
    } else if (std::strcmp(arg, "--symbols") == 0 && i + 1 < argc) {
      capture_cfg.symbols = split_symbols(argv[++i]);
    } else if (std::strcmp(arg, "--output-dir") == 0 && i + 1 < argc) {
      capture_cfg.output_dir = argv[++i];
    } else if (std::strcmp(arg, "--duration") == 0 && i + 1 < argc) {
      capture_cfg.duration_sec = std::stoi(argv[++i]);
    } else if (std::strcmp(arg, "--shard-id") == 0 && i + 1 < argc) {
      capture_cfg.shard_id = std::stoi(argv[++i]);
    } else {
      print_usage();
      return 1;
    }
  }

  Metrics metrics;
  if (replay_mode) {
    if (replay_cfg.input_csv.empty() || replay_cfg.output_orderbook.empty()) {
      print_usage();
      return 1;
    }
    const int rc = run_replay(replay_cfg, metrics);
    print_metrics(metrics);
    return rc;
  }

  if (capture_cfg.symbols.empty()) {
    print_usage();
    return 1;
  }

  CaptureEngine engine(capture_cfg);
  return engine.run();
}
