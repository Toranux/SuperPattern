#pragma once
#include <juce_core/juce_core.h>
#include <functional>

class SuperPatternProcessor;

namespace sp::control
{
/**
    A tiny HTTP server on 127.0.0.1 (this computer only) that exposes the control API:

        GET  /health          who is there (app, version, instances)
        GET  /tools           every tool with its JSON schema
        GET  /openapi.json    the same as an OpenAPI 3 document
        POST /call/<tool>     JSON arguments in, {"ok":true,"result":...} or {"ok":false,"error":"..."} out

    Add ?instance=<id> (or the X-SuperPattern-Instance header) to pick one of several SuperPattern
    instances in this process. The MCP servers in mcp/ are thin adapters over these routes.
    One server per process; every SuperPatternProcessor registers with it.
*/
class Server
{
public:
    static constexpr int firstPort = 7437;        // tries this and the next 9 (SUPERPATTERN_PORT changes the first)

    /** Called by the processor's constructor and destructor. */
    static void attach (SuperPatternProcessor&);
    static void detach (SuperPatternProcessor&);

    /** The server can be turned off by the user (Settings menu) or by SUPERPATTERN_CONTROL=0. */
    static bool isEnabled();
    static void setEnabled (bool);

    /** The port it listens on, or 0 when it is off. */
    static int getPort();

    /** Processors in this process, for tools that need to say which one. */
    static int numInstances();

    /** How a call reaches the message thread. The default is MessageManager::callAsync;
        tests replace it with a queue they drain themselves. */
    using Runner = std::function<void (std::function<void()>)>;
    static void setRunner (Runner);

private:
    Server() = delete;
};
} // namespace sp::control
