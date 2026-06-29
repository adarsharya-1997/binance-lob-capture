#!/usr/bin/env bash
set -euo pipefail

root="$(cd "$(dirname "$0")/.." && pwd)"
cd "$root"

if [[ ! -x "${root}/build/unit_tests" ]]; then
  echo "Tests binary not found. Run scripts/build-macos.sh first."
  exit 1
fi

ctest --test-dir "${root}/build" --output-on-failure
