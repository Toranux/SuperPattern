// A stand-in for SuperPattern's control API, so the MCP server can be tested without the app.
import http from 'node:http';

export const FAKE_CATALOG = [
  { name: 'get_guide', description: 'Read first', inputSchema: { type: 'object', properties: {} }, readOnly: true },
  { name: 'add_device', description: 'Add a device', inputSchema: { type: 'object', properties: { type: { type: 'string' } }, required: ['type'] }, readOnly: false },
  { name: 'remove_device', description: 'Remove a device', inputSchema: { type: 'object', properties: { device: { type: 'string' } } }, readOnly: false },
];

export async function startFakePlugin() {
  const calls = [];
  const server = http.createServer((req, res) => {
    const send = (status, body) => res.writeHead(status, { 'content-type': 'application/json' }).end(JSON.stringify(body));
    let raw = '';
    req.on('data', (c) => { raw += c; });
    req.on('end', () => {
      if (req.url.startsWith('/health')) return send(200, { ok: true, app: 'SuperPattern', version: 'test', instances: [{ id: 1, name: 'fake' }] });
      if (req.url.startsWith('/tools')) return send(200, { ok: true, result: FAKE_CATALOG });
      const match = req.url.match(/^\/call\/([^?]+)/);
      if (match && req.method === 'POST') {
        const tool = decodeURIComponent(match[1]);
        const args = raw ? JSON.parse(raw) : {};
        calls.push({ tool, args });
        if (tool === 'get_guide') return send(200, { ok: true, result: '# guide text' });
        if (tool === 'add_device') return args.type === 'drum-pattern'
          ? send(200, { ok: true, result: { index: 0, name: 'Drums 1' } })
          : send(400, { ok: false, error: 'Unknown device type "' + args.type + '". Types: drum-pattern' });
        return send(400, { ok: false, error: 'Unknown tool' });
      }
      send(404, { ok: false, error: 'Not found' });
    });
  });
  await new Promise((r) => server.listen(0, '127.0.0.1', r));
  return { port: server.address().port, calls, close: () => new Promise((r) => server.close(r)) };
}
