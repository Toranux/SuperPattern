import assert from 'node:assert/strict';
import { spawn } from 'node:child_process';
import { once } from 'node:events';
import { test } from 'node:test';
import { Client } from '@modelcontextprotocol/sdk/client/index.js';
import { StdioClientTransport } from '@modelcontextprotocol/sdk/client/stdio.js';
import { startFakePlugin } from './helpers.js';

const root = new URL('..', import.meta.url).pathname;

async function stdioClient(env) {
  const transport = new StdioClientTransport({
    command: process.execPath,
    args: [`${root}src/stdio.js`],
    env: { ...process.env, ...env },
    stderr: 'ignore',
  });
  const client = new Client({ name: 'test', version: '1' });
  await client.connect(transport);
  return client;
}

test('stdio: tools come from the plugin, calls reach it, errors are explained', async () => {
  const plugin = await startFakePlugin();
  const client = await stdioClient({ SUPERPATTERN_PORT: String(plugin.port) });
  try {
    const { tools } = await client.listTools();
    const names = tools.map((t) => t.name);
    assert.deepEqual(names.slice(0, 3), ['get_guide', 'add_device', 'remove_device']);
    assert.ok(names.includes('list_instances') && names.includes('select_instance'));
    assert.equal(tools.find((t) => t.name === 'get_guide').annotations.readOnlyHint, true);
    assert.equal(tools.find((t) => t.name === 'remove_device').annotations.destructiveHint, true);

    const ok = await client.callTool({ name: 'add_device', arguments: { type: 'drum-pattern' } });
    assert.ok(!ok.isError);
    assert.match(ok.content[0].text, /Drums 1/);
    assert.deepEqual(plugin.calls.at(-1), { tool: 'add_device', args: { type: 'drum-pattern' } });

    const bad = await client.callTool({ name: 'add_device', arguments: { type: 'banjo' } });
    assert.equal(bad.isError, true);
    assert.match(bad.content[0].text, /Types: drum-pattern/);          // the plugin's message reaches the AI untouched

    const guide = await client.readResource({ uri: 'superpattern://guide' });
    assert.equal(guide.contents[0].text, '# guide text');

    const prompt = await client.getPrompt({ name: 'make-a-loop', arguments: { idea: 'slow dub' } });
    assert.match(prompt.messages[0].content.text, /slow dub/);

    const instances = await client.callTool({ name: 'list_instances', arguments: {} });
    assert.match(instances.content[0].text, /"id": 1/);
  } finally {
    await client.close();
    await plugin.close();
  }
});

test('stdio: when SuperPattern is not running the tools are still listed and calls explain what to do', async () => {
  const client = await stdioClient({ SUPERPATTERN_PORT: '1' });        // nothing listens there
  try {
    const { tools } = await client.listTools();
    assert.ok(tools.some((t) => t.name === 'set_pattern'), 'saved catalog is used');
    const res = await client.callTool({ name: 'play', arguments: {} });
    assert.equal(res.isError, true);
    assert.match(res.content[0].text, /not running/);
  } finally {
    await client.close();
  }
});

test('http: the secret path guards it, tools list and call work (ChatGPT-style)', async () => {
  const plugin = await startFakePlugin();
  const port = 39000 + Math.floor(Math.random() * 500);
  const home = `${root}test/.home-${port}`;
  const child = spawn(process.execPath, [`${root}src/http.js`, '--port', String(port)], {
    env: { ...process.env, SUPERPATTERN_PORT: String(plugin.port), HOME: home, USERPROFILE: home },
    stdio: ['ignore', 'ignore', 'pipe'],
  });
  try {
    let log = '';
    child.stderr.on('data', (d) => { log += d; });
    for (let i = 0; i < 50 && !log.includes('listening'); i++) await new Promise((r) => setTimeout(r, 100));
    const secret = log.match(/\/mcp\/([\w-]+)/)?.[1];
    assert.ok(secret, `secret in log: ${log}`);

    const url = `http://127.0.0.1:${port}/mcp/${secret}`;
    const rpc = (target, body) => fetch(target, {
      method: 'POST',
      headers: { 'content-type': 'application/json', accept: 'application/json, text/event-stream' },
      body: JSON.stringify(body),
    });

    assert.equal((await rpc(`http://127.0.0.1:${port}/mcp`, { jsonrpc: '2.0', id: 1, method: 'tools/list' })).status, 404);
    assert.equal((await rpc(`http://127.0.0.1:${port}/mcp/wrong`, { jsonrpc: '2.0', id: 1, method: 'tools/list' })).status, 404);

    const init = await rpc(url, { jsonrpc: '2.0', id: 1, method: 'initialize',
      params: { protocolVersion: '2025-03-26', capabilities: {}, clientInfo: { name: 'chatgpt-like', version: '1' } } });
    assert.equal(init.status, 200);
    assert.equal((await init.json()).result.serverInfo.name, 'superpattern');

    const list = await (await rpc(url, { jsonrpc: '2.0', id: 2, method: 'tools/list' })).json();
    assert.ok(list.result.tools.some((t) => t.name === 'add_device'));

    const call = await (await rpc(url, { jsonrpc: '2.0', id: 3, method: 'tools/call',
      params: { name: 'add_device', arguments: { type: 'drum-pattern' } } })).json();
    assert.match(call.result.content[0].text, /Drums 1/);
  } finally {
    child.kill();
    await once(child, 'exit');
    await plugin.close();
    (await import('node:fs')).rmSync(home, { recursive: true, force: true });
  }
});
