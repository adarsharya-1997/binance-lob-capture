#!/usr/bin/env bash

setup_macos_build_env() {
  if command -v brew >/dev/null 2>&1; then
    return 0
  fi

  for candidate in /opt/homebrew/bin/brew /usr/local/bin/brew; do
    if [[ -x "${candidate}" ]]; then
      eval "$("${candidate}" shellenv)"
      return 0
    fi
  done

  return 1
}

print_brew_install_help() {
  cat <<'EOF'
Homebrew was not found on your PATH.

If you have not installed it yet:
  /bin/bash -c "$(curl -fsSL https://raw.githubusercontent.com/Homebrew/install/HEAD/install.sh)"

After install, add Homebrew to your shell (pick the block Homebrew prints; common cases):

Apple Silicon:
  echo 'eval "$(/opt/homebrew/bin/brew shellenv)"' >> ~/.zprofile
  eval "$(/opt/homebrew/bin/brew shellenv)"

Intel Mac:
  echo 'eval "$(/usr/local/bin/brew shellenv)"' >> ~/.zprofile
  eval "$(/usr/local/bin/brew shellenv)"

Then open a new terminal and rerun:
  ./scripts/build-macos.sh
EOF
}
