#!/usr/bin/env bash
set -euo pipefail

root="$(cd "$(dirname "$0")/.." && pwd)"
cd "$root"

if [[ ! -x "${root}/build/binance_capture" ]]; then
  echo "Binary not found. Run scripts/build-macos.sh first."
  exit 1
fi

duration="${1:-120}"
venue="${2:-spot}"
symbols="${3:-BTCUSDT}"

mkdir -p "${root}/output"

echo "Capturing ${symbols} on ${venue} for ${duration}s..."
"${root}/build/binance_capture" \
  --venue "${venue}" \
  --symbols "${symbols}" \
  --output-dir "${root}/output" \
  --duration "${duration}"

market_file="$(ls -t "${root}"/output/market_data_"${venue}"_"${symbols}"_*.csv 2>/dev/null | head -1 || true)"
orderbook_file="$(ls -t "${root}"/output/market_data_"${venue}"_"${symbols}"_*_orderbook.csv 2>/dev/null | head -1 || true)"

if [[ -n "${orderbook_file}" ]]; then
  echo
  echo "Order book header + first row:"
  head -2 "${orderbook_file}"
  echo
  echo "Column count (expect 26):"
  awk -F',' 'NR==2{print NF}' "${orderbook_file}"
fi

if [[ -n "${market_file}" && -n "${orderbook_file}" ]]; then
  replay_out="${root}/output/replay_orderbook.csv"
  echo
  echo "Replay check -> ${replay_out}"
  "${root}/build/binance_capture" \
    --replay "${market_file}" \
    --output-orderbook "${replay_out}"
fi
