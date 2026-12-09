# SuperPattern MCP

Lets an AI assistant play and edit SuperPattern: add devices, write drum, melody and bass patterns, change every setting, arrange the timeline, set the MIDI routing, export MIDI. [MCP](https://modelcontextprotocol.io) is the open standard most AI apps use for this.

```
AI app ──MCP──▶ mcp/ (this folder) ──HTTP, local──▶ SuperPattern
```

The adapter holds **no music logic**. It asks the running SuperPattern for its list of tools (`GET /tools`) and exposes them. A new feature in SuperPattern shows up for every AI after a restart of the adapter, with no change here. The tools are described in [docs/AI_CONTROL.md](../docs/AI_CONTROL.md).

| Folder | What |
|---|---|
| `src/core/` | Shared by every AI: the client for SuperPattern (`client.js`) and the MCP server (`server.js`) |
| `src/stdio.js` | Entry point for apps that start a program: Claude Desktop, Claude Code, Cursor, Codex, Gemini CLI … |
| `src/http.js` | Entry point for apps that call a URL: ChatGPT and other remote MCP clients |
| [`claude/`](claude/README.md) | Setup for Claude (Desktop and Code) |
| [`chatgpt/`](chatgpt/README.md) | Setup for ChatGPT |
| `test/` | Tests with a fake SuperPattern (`npm test`) |

## Quick start

1. Install [Node.js](https://nodejs.org) 18 or newer, then in this folder: `npm install`.
2. Start SuperPattern (the app, or the plugin in your DAW). Its AI control is on by default (**⚙ Settings → Let AI assistants play and edit this**).
3. Connect your AI: [Claude](claude/README.md) · [ChatGPT](chatgpt/README.md).
4. Ask: *"Make a dark minor techno loop at 128 bpm and play it."*

SuperPattern makes no sound. Point its MIDI output at a synth or sampler (see the [platform guide](../docs/PLATFORMS.md)); the AI can read the available ports and set the output for you.

## Another AI

Any app that supports MCP works with one of the two entry points:

- It starts a command → use `node /path/to/mcp/src/stdio.js` (stdio).
- It wants a URL → run `node src/http.js` and give it the URL (Streamable HTTP).
- It only speaks OpenAPI (for example a Custom GPT Action) → use SuperPattern's own `http://127.0.0.1:7437/openapi.json` through a tunnel.
- It speaks neither → plain HTTP: `POST http://127.0.0.1:7437/call/<tool>` with JSON.

To give a new AI its own folder (like `claude/` and `chatgpt/`), add its setup notes and config examples there and nothing else.

## Settings

| Variable | |
|---|---|
| `SUPERPATTERN_PORT` | Use only this port. Default: look on 7437–7446. |
| `SUPERPATTERN_HOST` | Where SuperPattern runs. Default `127.0.0.1`. |
| `SP_MCP_PORT`, `SP_MCP_HOST`, `SP_MCP_TOKEN` | For `http.js`; see [chatgpt/](chatgpt/README.md) |

When SuperPattern is not running, the tools are still listed (from `src/core/catalog.snapshot.json`) and each call says what to do. Refresh that file after the tools change with `SP_UPDATE_SNAPSHOT=1 ./build/SuperPatternControlTests` (the control tests fail when it is stale), or `npm run snapshot` with SuperPattern open.

## Tests

`npm test` starts the stdio and HTTP servers against a fake SuperPattern. The real control API is tested in `tests/ControlTests.cpp` (`ctest`).
