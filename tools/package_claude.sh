#!/usr/bin/env bash
# Builds the Claude Desktop extension, dist/SuperPattern.mcpb (PROPOSED). It holds only a one-line
# launcher: it tells Claude to start the installed app's `superpattern-mcp --mcp`, so everything stays on this computer.
#
#   tools/package_claude.sh
#
# A .mcpb is a zip with manifest.json at its root (github.com/modelcontextprotocol/mcpb).
set -euo pipefail
cd "$(dirname "$0")/.."

VERSION=$(sed -nE 's/^project\(SuperPattern VERSION ([0-9.]+).*/\1/p' CMakeLists.txt)
OUT=dist/claude-extension
rm -rf "$OUT"
mkdir -p "$OUT/server"
cp packaging/claude/server/superpattern-mcp.sh "$OUT/server/"
sed "s/\"version\": \"0.0.0\"/\"version\": \"$VERSION\"/" packaging/claude/manifest.json > "$OUT/manifest.json"
sips -z 512 512 packaging/icon/icon_1024.png --out "$OUT/icon.png" > /dev/null
python3 -m json.tool "$OUT/manifest.json" > /dev/null
rm -f dist/SuperPattern.mcpb
(cd "$OUT" && zip -q -X -9 ../SuperPattern.mcpb manifest.json icon.png server/superpattern-mcp.sh)
echo "built dist/SuperPattern.mcpb"
