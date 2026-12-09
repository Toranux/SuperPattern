#!/usr/bin/env node
// MCP over Streamable HTTP: ChatGPT (custom connectors / developer mode) and any other client that
// talks to a URL instead of starting a program.
//
//   node src/http.js [--port 3333] [--host 127.0.0.1] [--no-secret] [--token <bearer>]
//
// ChatGPT needs a public https address, so run a tunnel to this port (see chatgpt/README.md).
// Anyone who has the URL can play and edit your SuperPattern, so the URL contains a secret that is
// made once and kept in ~/.superpattern-mcp/secret. The server listens on this computer only.

import { StreamableHTTPServerTransport } from '@modelcontextprotocol/sdk/server/streamableHttp.js';
import { randomBytes, timingSafeEqual } from 'node:crypto';
import { mkdirSync, readFileSync, writeFileSync } from 'node:fs';
import http from 'node:http';
import { homedir } from 'node:os';
import { join } from 'node:path';
import { createServer } from './core/server.js';

function option(name, fallback) {
  const i = process.argv.indexOf(`--${name}`);
  return i >= 0 ? (process.argv[i + 1] ?? true) : fallback;
}

const port = Number(option('port', process.env.SP_MCP_PORT ?? 3333));
const host = String(option('host', process.env.SP_MCP_HOST ?? '127.0.0.1'));
const bearer = option('token', process.env.SP_MCP_TOKEN);
const useSecret = !process.argv.includes('--no-secret') && !bearer;

const log = (msg) => process.stderr.write(`[superpattern-mcp] ${msg}\n`);

function loadSecret() {
  const dir = join(homedir(), '.superpattern-mcp');
  const file = join(dir, 'secret');
  try { return readFileSync(file, 'utf8').trim(); } catch { /* first run */ }
  const made = randomBytes(18).toString('base64url');
  mkdirSync(dir, { recursive: true, mode: 0o700 });
  writeFileSync(file, `${made}\n`, { mode: 0o600 });
  return made;
}

const secret = useSecret ? loadSecret() : null;
const basePath = secret ? `/mcp/${secret}` : '/mcp';

function same(a, b) {
  const x = Buffer.from(a), y = Buffer.from(b);
  return x.length === y.length && timingSafeEqual(x, y);
}

function authorised(req, path) {
  if (secret) return same(path, basePath);
  if (bearer) return same(req.headers.authorization ?? '', `Bearer ${bearer}`) && path === basePath;
  return path === basePath;
}

function readBody(req) {
  return new Promise((resolve, reject) => {
    const chunks = [];
    let size = 0;
    req.on('data', (c) => {
      size += c.length;
      if (size > 4 * 1024 * 1024) { reject(new Error('Request too large')); req.destroy(); return; }
      chunks.push(c);
    });
    req.on('end', () => resolve(Buffer.concat(chunks).toString('utf8')));
    req.on('error', reject);
  });
}

function reply(res, status, body) {
  res.writeHead(status, { 'content-type': 'application/json' }).end(JSON.stringify(body));
}

const httpServer = http.createServer(async (req, res) => {
  try {
    const path = new URL(req.url ?? '/', 'http://localhost').pathname.replace(/\/+$/, '');

    if (req.method === 'GET' && path === '/health') return reply(res, 200, { ok: true, app: 'superpattern-mcp' });
    if (!authorised(req, path)) return reply(res, 404, { error: 'Not found' });

    // Stateless: each request gets its own server and transport. Nothing to keep between calls.
    if (req.method !== 'POST')
      return reply(res, 405, { jsonrpc: '2.0', error: { code: -32000, message: 'Method not allowed' }, id: null });

    const raw = await readBody(req);
    let body;
    try { body = JSON.parse(raw); } catch { return reply(res, 400, { jsonrpc: '2.0', error: { code: -32700, message: 'Parse error' }, id: null }); }

    const { server } = createServer({ log });
    const transport = new StreamableHTTPServerTransport({ sessionIdGenerator: undefined, enableJsonResponse: true });
    res.on('close', () => { transport.close(); server.close(); });
    await server.connect(transport);
    await transport.handleRequest(req, res, body);
  } catch (e) {
    log(`error: ${e.stack ?? e}`);
    if (!res.headersSent) reply(res, 500, { jsonrpc: '2.0', error: { code: -32603, message: 'Internal error' }, id: null });
  }
});

httpServer.listen(port, host, () => {
  log(`listening on http://${host}:${port}${basePath}`);
  if (secret) log('The secret in that URL is what protects your SuperPattern: do not share it.');
  else if (bearer) log('Requests need the header "Authorization: Bearer <token>".');
  else log('WARNING: no secret and no token: anyone who can reach this port can control SuperPattern.');
  if (host !== '127.0.0.1' && host !== 'localhost') log(`WARNING: listening on ${host}, not only on this computer.`);
});
