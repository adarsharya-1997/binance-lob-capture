# binance_capture

Low-latency C++20 capture of Binance combined WebSocket depth and trade streams with local order-book maintenance and CSV output.

## Build

### macOS (local development)

Prerequisites:

1. [Xcode Command Line Tools](https://developer.apple.com/xcode/resources/) — `xcode-select --install`
2. [Homebrew](https://brew.sh) — if `brew` is missing:

```bash
/bin/bash -c "$(curl -fsSL https://raw.githubusercontent.com/Homebrew/install/HEAD/install.sh)"
```

After install, add Homebrew to your shell (use the command the installer prints). Common case on Apple Silicon:

```bash
echo 'eval "$(/opt/homebrew/bin/brew shellenv)"' >> ~/.zprofile
eval "$(/opt/homebrew/bin/brew shellenv)"
```

Verify: `brew --version`

One-shot build:

```bash
./scripts/build-macos.sh
```

Manual build (same flags as the script):

```bash
brew install cmake ninja boost openssl@3

openssl_prefix="$(brew --prefix openssl@3)"
boost_prefix="$(brew --prefix boost)"

cmake -S . -B build -G Ninja \
  -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_CXX_COMPILER=clang++ \
  -DCMAKE_CXX_FLAGS="-Wall -Wextra -O2" \
  -DCMAKE_PREFIX_PATH="${openssl_prefix};${boost_prefix}"

cmake --build build
```

Run unit tests:

```bash
./scripts/test-macos.sh
# or: ctest --test-dir build --output-on-failure
```

The suite covers decimal parsing, CSV, JSON envelope parsing, order book semantics (gaps, `pu`, qty-zero removal), latency stats, offline pipeline benchmarks, replay, and end-to-end market-CSV → orderbook-CSV pipelines with stress loops.


Quick live capture + replay smoke test (default: 120s, spot, BTCUSDT):

```bash
./scripts/run-sample-macos.sh
# optional args: <duration_sec> <venue> <symbols>
# ./scripts/run-sample-macos.sh 60 spot BTCUSDT
```

Compiler: Apple `clang++`, standard C++20. CMake auto-detects Homebrew OpenSSL and Boost when `brew` is on `PATH`.

### Linux (submission / CI)

Ubuntu 22.04 (assignment reference):

```bash
sudo apt-get update
sudo apt-get install -y build-essential cmake ninja-build g++-12 libboost-all-dev libssl-dev git
cmake -S . -B build -G Ninja -DCMAKE_CXX_COMPILER=g++-12 -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_CXX_FLAGS="-Wall -Wextra -O2"
cmake --build build
ctest --test-dir build
```

## Run

Live capture (spot, single symbol):

```bash
./build/binance_capture --venue spot --symbols BTCUSDT --output-dir ./output --duration 120
```

Multiple symbols:

```bash
./build/binance_capture --venue spot --symbols BTCUSDT,ETHUSDT --output-dir ./output --duration 120
```

USD-M futures:

```bash
./build/binance_capture --venue usdm --symbols BTCUSDT --output-dir ./output --duration 120
```

Replay order book from captured market data:

```bash
./build/binance_capture --replay ./output/market_data_spot_BTCUSDT_2025-01-15.csv \
  --output-orderbook ./output/replay_orderbook.csv
```

## Output files

Per symbol, per UTC calendar day:

- `market_data_<venue>_<SYMBOL>_<YYYY-MM-DD>.csv`
- `market_data_<venue>_<SYMBOL>_<YYYY-MM-DD>_orderbook.csv`

### Market data columns

`recv_tsec,recv_tnsec,venue,stream_kind,shard_id,conn_epoch,conn_seq,symbol,payload_json`

- `recv_tsec` / `recv_tnsec`: wall-clock receive time (UTC) in seconds and nanoseconds
- `stream_kind`: `depth_diff`, `depth5`, or `trade`
- `conn_epoch`: starts at 1; incremented when the WebSocket session ends
- `conn_seq`: monotonic per-symbol counter within a connection epoch
- `payload_json`: inner event JSON from the combined-stream `data` field

### Order book columns (26 fields)

`tsec,tnsec,seqNo,id,type,side,bid0,bid1,bid2,bid3,bid4,bid_size0,bid_size1,bid_size2,bid_size3,bid_size4,ask0,ask1,ask2,ask3,ask4,ask_size0,ask_size1,ask_size2,ask_size3,ask_size4`

- `seqNo`: monotonic per-symbol order book row counter (resets on reconnect)
- `id`: stable FNV-1a hash of the symbol (session-local instrument id)
- `type`: `D` = depth diff, `5` = depth5 snapshot
- `side`: `N` for book-wide updates (trades are not written to the order book file)
- Prices and sizes are fixed-point integers (scale `10^8`); missing levels are `0`

## Policies

### Integer scaling

All prices and quantities are parsed from JSON strings into `int64` with scale `100000000` (`kPriceScale` / `kQtyScale`). No floating point is used on the hot path.

### Order book maintenance

- `depth5` replaces the visible top of book from the partial snapshot (`bids`/`asks` arrays).
- `depth_diff` applies incremental `b`/`a` updates; quantity `0` removes a level.
- Sequence checks use `U`, `u`, and optional `pu`. On `pu` mismatch or a gap (`U > last_u + 1`), the book is cleared and diffs are dropped until the next `depth5` re-seeds levels and `lastUpdateId`.
- Trades are recorded in the market-data CSV only.

### Reconnect / `conn_epoch`

On WebSocket close, `conn_epoch` increments. The next session resets per-symbol books and `conn_seq`. There is no automatic reconnect in this build; restart the process to continue capture under a new epoch.

### Threading and I/O

Single-threaded pipeline: synchronous WebSocket read → parse → LOB update → CSV write on the same thread. No writer thread and no lock contention; simplicity over maximum throughput.

- **Socket**: `beast::flat_buffer` is reused across reads in `ws_client.cpp`.
- **Files**: per-symbol `std::ofstream` with an explicit 64 KiB `pubsetbuf` buffer; CSV row `std::vector<std::string>` scratch buffers are reserved once per symbol and cleared each row.
- **Back-pressure**: if disk I/O is slow, the read loop blocks on `ofstream` and naturally applies back-pressure to the socket (no unbounded in-memory queue).

### Performance and design (review focus)

#### JSON parsing

- **Parser**: [simdjson](https://github.com/simdjson/simdjson) on-demand API (`simdjson::ondemand::parser`).
- **Envelope**: one parse in `extract_stream_and_payload` to pull `stream` and minified inner `data` JSON (via `to_json_string`).
- **LOB**: one parse per `depth_diff` / `depth5` in `OrderBook` (sequence fields + `b`/`a` or `bids`/`asks` in the same pass). A single `parser_` instance is reused per book.
- **No fallback parser**; parse failures increment `parse_errors` / `dropped_diffs`.

#### Allocations

- Decimal parsing uses `string_view` from simdjson — no `double`, no interim string per price/qty.
- `payload_json` stored once from the envelope parse (no second minify pass).
- Remaining hot-path allocations: `simdjson::padded_string` copy per LOB message (required for SIMD padding), `std::to_string` per CSV field, and `csv_escape` only when a field needs quoting.

#### Order book structure

- Full depth stored in two `std::map<int64_t,int64_t>` sides (bids descending, asks ascending): **O(log N)** per touched level, correct for arbitrary diff updates beyond top-5.
- **Top-5 export**: iterate from `begin()` — **O(1)** per side for fixed 5 levels.
- **Trade-off**: a top-5-only structure (fixed arrays / heap) would be faster but cannot apply deep-book diffs correctly; full map is the conservative choice for correctness.

#### I/O model

See **Threading and I/O** above. Chosen for a capture/audit tool at assignment scale (1–2 symbols, 100ms depth); a dedicated writer thread would decouple network from disk if profiling showed CSV as the bottleneck.

### TLS

Certificate verification is enabled (`ssl::verify_peer`).

## Verify column count

```bash
awk -F',' 'NR==2{print NF}' output/market_data_spot_BTCUSDT_*_orderbook.csv
```

Expected: `26`

## Dependencies

- C++20 compiler (`clang++` on macOS, `g++-12` on Linux)
- CMake 3.16+, Ninja
- Boost.System + Boost.Beast (header-only, via Boost)
- OpenSSL
- simdjson (fetched by CMake on first configure)

## How to submit on GitHub

```bash
git init
git add .
git commit -m "Initial submission: Binance WebSocket capture + LOB"
git remote add origin https://github.com/<your-username>/binance-lob-capture.git
git branch -M main
git push -u origin main
git tag -a v1.0.0 -m "Submission v1.0.0"
git push origin v1.0.0
```

Generate a short sample locally (1–2 minutes) before submitting:

```bash
./scripts/run-sample-macos.sh 120
head -2 ./output/market_data_spot_BTCUSDT_*_orderbook.csv
awk -F',' 'NR==2{print NF}' ./output/market_data_spot_BTCUSDT_*_orderbook.csv
```

Replay without network makes grading deterministic; live capture is only needed once to produce `market_data_*.csv`.

## Sample metrics

At shutdown the process prints counters and end-to-end latency to stderr:

```
metrics messages=... parse_errors=... reconnects=... market_rows=... orderbook_rows=... dropped_diffs=...
latency_e2e count=... min_ns=... mean_ns=... p50_ns=... p95_ns=... p99_ns=... max_ns=...
```

**End-to-end latency** (`latency_e2e`) is measured per WebSocket message on the hot path: from entry to `on_message` through JSON parse, market CSV write, order book update, and order book CSV write (nanoseconds, `steady_clock`).

Example after a 2-minute capture:

```bash
./build/binance_capture --venue spot --symbols BTCUSDT --output-dir ./output --duration 120
# look for latency_e2e line on stderr
```
