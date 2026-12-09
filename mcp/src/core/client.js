// Talks to SuperPattern's local control API (HTTP on 127.0.0.1). No MCP in here: this is the
// only file that knows how to reach the plugin, so every AI adapter shares it.

export const FIRST_PORT = 7437;      // SuperPattern tries this and the next 9
const PORT_COUNT = 10;

export class SuperPatternError extends Error {}

export class PluginClient {
  /**
   * @param {object} [options]
   * @param {number} [options.port]      Use this port only (default: SUPERPATTERN_PORT, else scan 7437-7446).
   * @param {number} [options.instance]  Which SuperPattern instance of that process (default: the first).
   * @param {string} [options.host]
   */
  constructor(options = {}) {
    this.host = options.host ?? process.env.SUPERPATTERN_HOST ?? '127.0.0.1';
    const fromEnv = Number(process.env.SUPERPATTERN_PORT);
    this.fixedPort = options.port ?? (Number.isInteger(fromEnv) && fromEnv > 0 ? fromEnv : undefined);
    this.port = this.fixedPort;
    this.instance = options.instance;
  }

  get candidatePorts() {
    return this.fixedPort ? [this.fixedPort] : Array.from({ length: PORT_COUNT }, (_, i) => FIRST_PORT + i);
  }

  url(path) {
    const q = this.instance ? `?instance=${this.instance}` : '';
    return `http://${this.host}:${this.port}${path}${path.includes('?') ? '' : q}`;
  }

  async #fetch(url, init = {}, timeoutMs = 30000) {
    return fetch(url, { ...init, signal: AbortSignal.timeout(timeoutMs) });
  }

  /** Every SuperPattern that answers: [{ port, id, name, version }] */
  async discover() {
    const found = [];
    await Promise.all(this.candidatePorts.map(async (port) => {
      try {
        const res = await this.#fetch(`http://${this.host}:${port}/health`, {}, 700);
        const health = await res.json();
        if (health?.app !== 'SuperPattern') return;
        for (const i of health.instances ?? [])
          found.push({ port, id: i.id, name: i.name, version: health.version });
      } catch { /* nothing there */ }
    }));
    return found.sort((a, b) => a.port - b.port || a.id - b.id);
  }

  /** Makes sure `this.port` points at a running SuperPattern. Throws a helpful error if there is none. */
  async connect() {
    if (this.port) {
      try { await this.#fetch(`http://${this.host}:${this.port}/health`, {}, 700); return this.port; } catch { this.port = this.fixedPort; }
    }
    const found = await this.discover();
    if (!found.length) {
      throw new SuperPatternError(
        'SuperPattern is not running, or its AI control is switched off. Open the SuperPattern app (or the plugin in your DAW) '
        + 'and, if needed, turn on Settings > "Let AI assistants play and edit this".');
    }
    this.port = found[0].port;
    if (!this.instance) this.instance = found[0].id;
    return this.port;
  }

  async isUp() {
    try { await this.connect(); return true; } catch { return false; }
  }

  select({ port, id }) {
    if (port) this.port = port;
    this.instance = id;
  }

  /** The tools the running SuperPattern offers: [{ name, description, inputSchema, readOnly }] */
  async catalog() {
    await this.connect();
    const body = await this.#json(await this.#fetch(this.url('/tools')));
    return body.result;
  }

  /** Runs one tool. Returns the result; throws SuperPatternError with the plugin's message when it refuses. */
  async call(tool, args = {}) {
    await this.connect();
    let res;
    try {
      res = await this.#fetch(this.url(`/call/${encodeURIComponent(tool)}`), {
        method: 'POST',
        headers: { 'content-type': 'application/json' },
        body: JSON.stringify(args ?? {}),
      });
    } catch (e) {
      this.port = this.fixedPort;       // it may have restarted on another port
      throw new SuperPatternError(`Lost the connection to SuperPattern (${e.message}). Is it still running?`);
    }
    return (await this.#json(res)).result;
  }

  async #json(res) {
    let body;
    try { body = await res.json(); } catch { throw new SuperPatternError(`SuperPattern answered with something that is not JSON (HTTP ${res.status})`); }
    if (!body.ok) throw new SuperPatternError(body.error ?? `SuperPattern refused the request (HTTP ${res.status})`);
    return body;
  }
}
