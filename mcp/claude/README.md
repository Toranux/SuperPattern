# SuperPattern for Claude

Works with **Claude Desktop** and **Claude Code** (stdio: the app starts the adapter itself).

Before you start: `npm install` in the `mcp/` folder, and have SuperPattern running. Replace `/ABSOLUTE/PATH/TO/SuperPattern` below with where this repository is.

## Claude Desktop

1. Open **Settings → Developer → Edit Config**. This opens `claude_desktop_config.json`
   (macOS: `~/Library/Application Support/Claude/`, Windows: `%APPDATA%\Claude\`).
2. Add the server from [`claude_desktop_config.example.json`](claude_desktop_config.example.json):

   ```json
   {
     "mcpServers": {
       "superpattern": {
         "command": "node",
         "args": ["/ABSOLUTE/PATH/TO/SuperPattern/mcp/src/stdio.js"]
       }
     }
   }
   ```
3. Restart Claude Desktop. SuperPattern's tools appear under the tools icon. If `node` is not found, use its full path (`which node`).
4. Try the prompt **make-a-loop** (the `+` menu → Add from superpattern), or just ask: *"Build a 90 bpm boom-bap beat with a bass line in SuperPattern and play it."*

## Claude Code

```bash
claude mcp add superpattern -- node /ABSOLUTE/PATH/TO/SuperPattern/mcp/src/stdio.js
```

Or share it with a project: copy [`mcp.json.example`](mcp.json.example) to `.mcp.json` in that project. Check with `/mcp`.

## Tips

- Start every session with: *"Read the SuperPattern guide first."* (Claude also gets it as the resource `superpattern://guide`.)
- Tools that delete work (`remove_device`, `new_project`, `open_project`, `import_project_xml`) are marked destructive, so Claude can ask you before running them.
- Set the MIDI output first: *"List my MIDI ports and send SuperPattern to the IAC Driver."*
- Troubleshooting: if the tools list shows but calls say *SuperPattern is not running*, check **⚙ Settings → Let AI assistants play and edit this** in SuperPattern. Logs of the adapter are in Claude's MCP log (`~/Library/Logs/Claude/mcp-server-superpattern.log` on macOS).
