#!/usr/bin/env node
// Saves the tool catalog of the running SuperPattern as src/core/catalog.snapshot.json.
// The MCP server lists these tools when SuperPattern is not running, so the AI always sees them.
// Run it after the plugin's tools change:  npm run snapshot   (SuperPattern must be running)

import { writeFileSync } from 'node:fs';
import { PluginClient } from '../src/core/client.js';

const client = new PluginClient();
const catalog = await client.catalog().catch((e) => { console.error(e.message); process.exit(1); });
const target = new URL('../src/core/catalog.snapshot.json', import.meta.url);
writeFileSync(target, `${JSON.stringify(catalog, null, 1)}\n`);
console.log(`Saved ${catalog.length} tools to ${target.pathname}`);
