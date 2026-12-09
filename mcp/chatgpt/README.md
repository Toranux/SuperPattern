# SuperPattern for ChatGPT

ChatGPT connects to MCP servers by **URL** (not by starting a program), and its servers are on the internet, not on your computer. So you run the HTTP adapter and open a tunnel to it. Nothing else changes: it is the same tools as in Claude.

```
ChatGPT ──https──▶ tunnel ──▶ mcp/src/http.js (your computer) ──▶ SuperPattern (your computer)
```

Before you start: `npm install` in the `mcp/` folder, and have SuperPattern running.

## 1. Start the adapter

```bash
./chatgpt/start.sh          # or: node src/http.js
```

It prints a URL like `http://127.0.0.1:3333/mcp/<secret>`. The secret is made once and kept in `~/.superpattern-mcp/secret`, so the URL stays the same.

**Anyone who has the full URL can play and edit your SuperPattern.** Do not post it. To change it, delete `~/.superpattern-mcp/secret` and start again. You can use a bearer token instead: `node src/http.js --token <long random text>` (then the URL is just `/mcp`, and the client must send `Authorization: Bearer <token>`).

## 2. Open a tunnel

Any tunnel that gives you an `https://` address for `localhost:3333` works:

```bash
cloudflared tunnel --url http://localhost:3333     # Cloudflare, no account needed for a quick tunnel
ngrok http 3333                                    # ngrok
```

`start.sh` starts `cloudflared` for you when it is installed. Your connector URL is the tunnel address plus the path the adapter printed:

`https://<your-tunnel-address>/mcp/<secret>`

## 3. Add it in ChatGPT

1. **Settings → Connectors → Advanced → Developer mode** (turn it on; the menus and the plans that have it change from time to time).
2. **Create** a connector: name **SuperPattern**, paste the URL from step 2, authentication **None** (the secret in the URL protects it).
3. In a chat, add the connector, and ask: *"Read the SuperPattern guide, then make a dark minor techno loop at 128 bpm and play it."*

Quick tunnels change address each time they start. Use a named tunnel (Cloudflare) or a reserved domain (ngrok) if you do not want to update the connector every day.

## Custom GPT (Actions) instead of MCP

SuperPattern also serves its API as OpenAPI 3: `http://127.0.0.1:7437/openapi.json`. Through a tunnel to port 7437 you can import it as a GPT Action. That route has no secret, so prefer the MCP route above.

## Troubleshooting

- *Connector cannot connect:* open the tunnel URL + `/health` in a browser: `{"ok":true}` means the tunnel reaches the adapter (the connector URL needs the secret path, `/health` does not).
- *Tools list but calls fail with "SuperPattern is not running":* SuperPattern is closed, or **⚙ Settings → Let AI assistants play and edit this** is off.
- ChatGPT may ask you to confirm actions. Tools that only read are marked read-only, and the ones that delete work are marked destructive.
