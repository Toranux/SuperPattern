#pragma once
#include <juce_core/juce_core.h>

/**
    What the app's control server and the programs that call it (the MCP bridge, the tests)
    must agree on, and a tiny HTTP/1.1 client for 127.0.0.1. juce_core only: the bridge links
    nothing else, so it starts at once.
*/
namespace sp::control::net
{
constexpr int firstPort = 7437;                       // the server tries this and the next ones
constexpr int numPorts = 10;
constexpr const char* appName = "SuperPattern";       // GET /health -> "app"
constexpr const char* portVariable = "SUPERPATTERN_PORT";
constexpr const char* instanceHeader = "X-SuperPattern-Instance";

/** The ports to try: SUPERPATTERN_PORT and the ones after it, else 7437-7446. */
juce::Array<int> candidatePorts();

struct Response
{
    int status = 0;            // 0: no connection or no valid answer
    juce::String body;
};

/** One request to 127.0.0.1:port. `connectMs` keeps a closed port from hanging. */
Response request (int port, const juce::String& method, const juce::String& path,
                  const juce::String& body = {}, const juce::String& extraHeaders = {},
                  int connectMs = 500, int answerMs = 30000);
} // namespace sp::control::net
