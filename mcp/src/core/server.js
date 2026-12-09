// The MCP server itself. It knows nothing about Claude or ChatGPT: it turns SuperPattern's tool
// catalog into MCP tools, so any MCP client (and any transport) can use it. A new SuperPattern
// feature shows up here without a change, because the catalog comes from the plugin.

import { Server } from '@modelcontextprotocol/sdk/server/index.js';
import {
  CallToolRequestSchema,
  GetPromptRequestSchema,
  ListPromptsRequestSchema,
  ListResourcesRequestSchema,
  ListToolsRequestSchema,
  ReadResourceRequestSchema,
} from '@modelcontextprotocol/sdk/types.js';
import { readFileSync } from 'node:fs';
import { PluginClient, SuperPatternError } from './client.js';

const VERSION = JSON.parse(readFileSync(new URL('../../package.json', import.meta.url), 'utf8')).version;
const SNAPSHOT = new URL('./catalog.snapshot.json', import.meta.url);

/** Tools that delete work: clients can ask the user before running them. */
const DESTRUCTIVE = new Set(['remove_device', 'new_project', 'open_project', 'import_project_xml']);

const GUIDE_URI = 'superpattern://guide';

const INTRO = 'SuperPattern is a rack of MIDI pattern sequencers (drums, melody, bass lines) with a song timeline. '
  + 'It makes no sound: it sends MIDI to a synth or sampler. Call get_guide first (or read the resource '
  + `${GUIDE_URI}), then build with add_device, set_pattern and play.`;

const PROMPTS = {
  'make-a-loop': {
    description: 'Build a loop from a short description (style, tempo, mood) and play it.',
    arguments: [{ name: 'idea', description: 'What to make, e.g. "dark minor techno loop at 128 bpm"', required: true }],
    text: (a) => `Make this in SuperPattern and start playing it: ${a.idea ?? 'a simple groove'}.\n`
      + 'Read get_guide first, check get_status and list_devices, then use batch to add the devices (drums, bass, lead on different MIDI channels), '
      + 'set their patterns, set the tempo and press play. Read each pattern back to check it, and tell me what you made.',
  },
  'arrange-a-song': {
    description: 'Turn the patterns in the rack into a full arrangement on the timeline.',
    arguments: [{ name: 'idea', description: 'Structure or mood, e.g. "intro, verse, drop, outro, about 2 minutes"', required: false }],
    text: (a) => `Arrange the patterns in the rack into a song${a.idea ? `: ${a.idea}` : ''}.\n`
      + 'Read get_guide and get_project (patterns=true). Add variation patterns where needed, then use set_track for each device, '
      + 'update_timeline to turn song mode on, and play. Leave rests for intros and breaks.',
  },
};

function text(value) {
  return typeof value === 'string' ? value : JSON.stringify(value, null, 2);
}

function toMcpTool(t) {
  return {
    name: t.name,
    title: t.name.replaceAll('_', ' '),
    description: t.description,
    inputSchema: t.inputSchema,
    annotations: {
      readOnlyHint: !!t.readOnly,
      destructiveHint: DESTRUCTIVE.has(t.name),
      openWorldHint: false,
    },
  };
}

/** Tools that live in this server, not in SuperPattern. */
const LOCAL_TOOLS = [
  {
    name: 'list_instances',
    description: 'The running SuperPattern apps / plugins this server can reach (usually one). Use select_instance to pick another.',
    inputSchema: { type: 'object', properties: {} },
    readOnly: true,
  },
  {
    name: 'select_instance',
    description: 'Talk to another running SuperPattern (from list_instances) instead of the first one.',
    inputSchema: {
      type: 'object',
      properties: { port: { type: 'integer' }, id: { type: 'integer' } },
      required: ['port', 'id'],
    },
    readOnly: false,
  },
];

function loadSnapshot() {
  try { return JSON.parse(readFileSync(SNAPSHOT, 'utf8')); } catch { return []; }
}

/**
 * @param {object} [options]
 * @param {PluginClient} [options.client]
 * @param {(msg: string) => void} [options.log]   where to write diagnostics (stderr; never stdout on stdio)
 */
export function createServer({ client = new PluginClient(), log = () => {} } = {}) {
  const server = new Server(
    { name: 'superpattern', version: VERSION },
    {
      capabilities: { tools: { listChanged: true }, resources: {}, prompts: {} },
      instructions: INTRO,
    },
  );

  let live = null;            // the catalog of the running SuperPattern, once seen
  const snapshot = loadSnapshot();

  async function tools() {
    try {
      live = await client.catalog();
    } catch (e) {
      log(`SuperPattern is not reachable: ${e.message}`);
    }
    // Offline: still list what SuperPattern can do (from the saved catalog), so the AI knows the tools exist.
    return [...(live ?? snapshot).map(toMcpTool), ...LOCAL_TOOLS.map(toMcpTool)];
  }

  server.setRequestHandler(ListToolsRequestSchema, async () => ({ tools: await tools() }));

  server.setRequestHandler(CallToolRequestSchema, async (request) => {
    const { name, arguments: args } = request.params;
    try {
      if (name === 'list_instances') return { content: [{ type: 'text', text: text(await client.discover()) }] };
      if (name === 'select_instance') {
        client.select(args ?? {});
        return { content: [{ type: 'text', text: text(await client.call('get_status')) }] };
      }
      const result = await client.call(name, args ?? {});
      return { content: [{ type: 'text', text: text(result) }] };
    } catch (e) {
      // The AI reads this: say what to fix. isError tells the client the call did not work.
      const message = e instanceof SuperPatternError ? e.message : `Unexpected error: ${e?.message ?? e}`;
      return { isError: true, content: [{ type: 'text', text: message }] };
    }
  });

  server.setRequestHandler(ListResourcesRequestSchema, async () => ({
    resources: [{
      uri: GUIDE_URI, name: 'SuperPattern guide', mimeType: 'text/markdown',
      description: 'How SuperPattern works and how to make music with it. Read this first.',
    }],
  }));

  server.setRequestHandler(ReadResourceRequestSchema, async (request) => {
    if (request.params.uri !== GUIDE_URI) throw new Error(`Unknown resource ${request.params.uri}`);
    let guide;
    try { guide = await client.call('get_guide'); } catch (e) { guide = `${INTRO}\n\n(${e.message})`; }
    return { contents: [{ uri: GUIDE_URI, mimeType: 'text/markdown', text: guide }] };
  });

  server.setRequestHandler(ListPromptsRequestSchema, async () => ({
    prompts: Object.entries(PROMPTS).map(([name, p]) => ({ name, description: p.description, arguments: p.arguments })),
  }));

  server.setRequestHandler(GetPromptRequestSchema, async (request) => {
    const prompt = PROMPTS[request.params.name];
    if (!prompt) throw new Error(`Unknown prompt ${request.params.name}`);
    return {
      description: prompt.description,
      messages: [{ role: 'user', content: { type: 'text', text: prompt.text(request.params.arguments ?? {}) } }],
    };
  });

  /** Long-lived transports (stdio): tell the client when SuperPattern appears or goes, so its tool list stays right. */
  function watch(intervalMs = 5000) {
    let up = null;
    const timer = setInterval(async () => {
      const now = await client.isUp();
      if (up !== null && now !== up) server.sendToolListChanged().catch(() => {});
      up = now;
    }, intervalMs);
    timer.unref();
    return () => clearInterval(timer);
  }

  return { server, watch };
}
