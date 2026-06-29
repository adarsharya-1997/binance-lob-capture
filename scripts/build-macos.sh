#!/usr/bin/env bash
set -euo pipefail

root="$(cd "$(dirname "$0")/.." && pwd)"
cd "$root"

# shellcheck source=macos-env.sh
source "${root}/scripts/macos-env.sh"

if ! setup_macos_build_env; then
  print_brew_install_help
  exit 1
fi

if ! xcode-select -p >/dev/null 2>&1; then
  echo "Xcode Command Line Tools are required:"
  echo "  xcode-select --install"
  exit 1
fi

for pkg in cmake ninja boost openssl@3; do
  if ! brew list "$pkg" >/dev/null 2>&1; then
    echo "Installing $pkg..."
    brew install "$pkg"
  fi
done

openssl_prefix="$(brew --prefix openssl@3)"
boost_prefix="$(brew --prefix boost)"

cmake -S . -B build -G Ninja \
  -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_CXX_COMPILER=clang++ \
  -DCMAKE_CXX_FLAGS="-Wall -Wextra -O2" \
  -DCMAKE_PREFIX_PATH="${openssl_prefix};${boost_prefix}"

cmake --build build
echo
echo "Built: ${root}/build/binance_capture"
