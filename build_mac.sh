#!/usr/bin/env bash
# Builds SuperPattern (AU + VST3 + Standalone) for this Mac and installs the plugins
# into ~/Library/Audio/Plug-Ins. Usage:  ./build_mac.sh [--test]
set -euo pipefail
cd "$(dirname "$0")"

if ! command -v cmake >/dev/null; then
  echo "cmake not found. Install it with:  brew install cmake"
  exit 1
fi

TESTS=OFF
[[ "${1:-}" == "--test" ]] && TESTS=ON

cmake -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_ARCHITECTURES="$(uname -m)" -DSP_BUILD_TESTS=$TESTS
cmake --build build --config Release -j "$(sysctl -n hw.ncpu)"

if [[ "$TESTS" == "ON" ]]; then
  ctest --test-dir build -C Release --output-on-failure
fi

# Let macOS and hosts notice the new Audio Unit
killall -9 AudioComponentRegistrar 2>/dev/null || true

echo
echo "Installed:"
ls -d ~/Library/Audio/Plug-Ins/VST3/SuperPattern.vst3 ~/Library/Audio/Plug-Ins/Components/SuperPattern.component 2>/dev/null || true
echo "Standalone app: build/SuperPattern_artefacts/Release/Standalone/SuperPattern.app"
echo "AI apps (MCP):  \"$PWD/build/SuperPattern_artefacts/Release/Standalone/SuperPattern.app/Contents/MacOS/superpattern-mcp\" --mcp"

# The .pkg installer puts the plugins in /Library. Hosts then see two SuperPatterns with the
# same name and may load that (older) one instead of this build.
OLD=$(ls -d /Library/Audio/Plug-Ins/Components/SuperPattern.component /Library/Audio/Plug-Ins/VST3/SuperPattern.vst3 2>/dev/null || true)
if [[ -n "$OLD" ]]; then
  echo
  echo "WARNING: an installed copy is also in /Library and hosts may load it instead of this build:"
  echo "$OLD"
  echo "Remove it with:"
  echo "  sudo rm -rf /Library/Audio/Plug-Ins/Components/SuperPattern.component /Library/Audio/Plug-Ins/VST3/SuperPattern.vst3"
fi
