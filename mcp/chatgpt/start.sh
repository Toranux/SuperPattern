#!/usr/bin/env bash
# Starts the HTTP adapter for ChatGPT and, if cloudflared is installed, a quick tunnel to it.
# Usage: chatgpt/start.sh [port]      (Ctrl+C stops both)
set -euo pipefail

PORT="${1:-${SP_MCP_PORT:-3333}}"
ROOT="$(cd "$(dirname "$0")/.." && pwd)"

[ -d "$ROOT/node_modules" ] || (cd "$ROOT" && npm install --no-audit --no-fund)

node "$ROOT/src/http.js" --port "$PORT" &
ADAPTER=$!
trap 'kill $ADAPTER 2>/dev/null || true' EXIT

if command -v cloudflared >/dev/null 2>&1; then
  echo "Starting a Cloudflare quick tunnel. Your connector URL is the https://....trycloudflare.com address below + the /mcp/<secret> path printed above."
  cloudflared tunnel --url "http://localhost:$PORT"
else
  echo "No tunnel installed. Run one in another terminal, for example: ngrok http $PORT  (or: brew install cloudflared)"
  wait $ADAPTER
fi
