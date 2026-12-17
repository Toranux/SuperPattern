#pragma once
#include <juce_core/juce_core.h>
#include <functional>

class SuperPatternProcessor;

namespace sp::control
{
/**
    A tiny HTTP server on 127.0.0.1 (this computer only) that exposes the control API:

        GET  /health          who is there (app, version, instances)
        GET  /tools           every tool: name, description, inputSchema, annotations
        GET  /openapi.json    the same as an OpenAPI 3 document
        POST /call/<tool>     JSON arguments in, {"ok":true,"result":...} or {"ok":false,"error":"..."} (400) out
        POST /mcp             MCP over Streamable HTTP (JSON-RPC, JSON answers, 202 for notifications)

    Add ?instance=<id> (or the X-SuperPattern-Instance header) to pick one of several SuperPattern
    instances in this process. "superpattern-mcp --mcp" (Source/Control/McpBridge.cpp) passes
    MCP over stdio to POST /mcp. Everything stays on this computer.
    One server per process; every SuperPatternProcessor registers with it.
*/
class Server
{
public:
    /** Called by the processor's constructor and destructor. */
    static void attach (SuperPatternProcessor&);
    static void detach (SuperPatternProcessor&);

    /** The server can be turned off by the user (Settings) or by SUPERPATTERN_CONTROL=0. */
    static bool isEnabled();
    static void setEnabled (bool);

    /** The port it listens on, or 0 when it is off. */
    static int getPort();

    /** Processors in this process, for tools that need to say which one. */
    static int numInstances();

    /** The MCP bridge program AI apps start with --mcp (it may not exist in a plugin-only install). */
    static juce::File bridgeFile();

    /** How a call reaches the message thread. The default is MessageManager::callAsync;
        tests replace it with a queue they drain themselves. */
    using Runner = std::function<void (std::function<void()>)>;
    static void setRunner (Runner);

private:
    Server() = delete;
};
} // namespace sp::control
