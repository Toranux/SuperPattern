#!/usr/bin/env node
// MCP over stdio: Claude Desktop, Claude Code, Cursor, Codex CLI, Gemini CLI and most other desktop AI apps.
// stdout belongs to the protocol, so every message goes to stderr.

import { StdioServerTransport } from '@modelcontextprotocol/sdk/server/stdio.js';
import { createServer } from './core/server.js';

const log = (msg) => process.stderr.write(`[superpattern-mcp] ${msg}\n`);

const { server, watch } = createServer({ log });
await server.connect(new StdioServerTransport());
watch();
log('ready');
