#!/usr/bin/env bash
# Sets up a fresh Ubuntu 24.04 (or Debian 13) machine for work on this engine: everything the tools, the tests and a Linux game build need.
#   bash scripts/dev_machine.sh                    names what is missing and changes nothing
#   bash scripts/dev_machine.sh --install          installs it (with sudo when needed), fetches the libraries and builds the recompilers
#   ... --windows    also what builds Windows games on Linux and starts them: Wine and llvm-mingw
#   ... --measure    also what measures speed: perf and hyperfine
# No graphics card is needed: Mesa's lavapipe draws on the processor, as in CI. scripts/setup.sh is the smaller set that only builds a game.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
install=0; windows=0; measure=0
for arg in "$@"; do
  case "$arg" in
    --install) install=1 ;;
    --windows) windows=1 ;;
    --measure) measure=1 ;;
    *) sed -n '2,7s/^# \{0,1\}//p' "$0"; exit 2 ;;
  esac
done
command -v apt-get > /dev/null || { echo "This script knows apt only. Elsewhere, scripts/setup.sh --install-deps installs what a game build needs." >&2; exit 1; }

packages=(
  git curl ca-certificates unzip xz-utils zstd file    # sources and archives
  clang lld libc++-dev libc++abi-dev cmake ninja-build pkg-config ccache
  libsdl2-dev libx11-dev
  python3 python3-numpy nodejs                         # the tests; nodejs runs the browser half of test_vu_codegen.py
  mesa-vulkan-drivers vulkan-tools xvfb openbox libshaderc1    # pictures and windows without a card or a screen
)
[ "$windows" = 0 ] || packages+=(wine wine64)
[ "$measure" = 0 ] || packages+=(linux-tools-generic hyperfine)

missing=()
for p in "${packages[@]}"; do
  [ "$(dpkg-query -W -f='${db:Status-Status}' "$p" 2> /dev/null)" = installed ] || missing+=("$p")
done
if [ ${#missing[@]} -gt 0 ] && [ "$install" = 0 ]; then
  echo "Missing: ${missing[*]}"
  echo "To install them: bash scripts/dev_machine.sh --install$([ "$windows" = 0 ] || echo ' --windows')$([ "$measure" = 0 ] || echo ' --measure')"
  exit 1
fi
if [ ${#missing[@]} -gt 0 ]; then
  apt=(apt-get)
  if [ "$(id -u)" -ne 0 ]; then
    command -v sudo > /dev/null || { echo "sudo is not available; as root: apt-get install ${missing[*]}" >&2; exit 1; }
    apt=(sudo apt-get)
  fi
  echo "== installing ${missing[*]}"
  "${apt[@]}" update
  "${apt[@]}" install -y --no-install-recommends "${missing[@]}"
fi
echo "All packages are there."
[ "$install" = 1 ] || exit 0

bash "$ROOT/scripts/setup.sh" --native-only   # fetches the libraries and builds the recompilers: proof that the compiler and SDL2 work
[ "$windows" = 0 ] || sh "$ROOT/scripts/fetch_win_cross.sh"
echo "== this machine is ready. The tests: python3 tests/suite.py --group push"
