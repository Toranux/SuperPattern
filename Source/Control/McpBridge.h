#pragma once
#include <juce_core/juce_core.h>
#include <functional>
#include <iosfwd>

namespace sp::control
{
/**
    `superpattern-mcp --mcp`: MCP over stdio, for AI apps that start a program (Claude Desktop,
    Claude Code, Codex, Cursor, Gemini CLI ...). Each line on stdin is a JSON-RPC message; it is
    POSTed to the running SuperPattern's /mcp and the answer is written as one line on stdout.
    When no SuperPattern answers, the app is started (its window opens) and waited for.

    stdout carries only JSON-RPC lines; anything else goes to stderr.
*/
class McpBridge
{
public:
    /** Starts the SuperPattern app; false when it could not (the message says why). */
    using StartApp = std::function<bool (juce::String& whyNot)>;

    explicit McpBridge (StartApp startApp);

    /** Runs until stdin closes. Returns the exit code. */
    int run (std::istream& in, std::ostream& out, std::ostream& log);

    /** One message in; the line to write, or "" when there is nothing to answer. */
    juce::String forward (const juce::String& line, std::ostream& log);

    /** Starts the app installed with this bridge (next to it, or the .app bundle it is in). */
    static bool startInstalledApp (juce::String& whyNot);

    static constexpr int startTimeoutMs = 40000;

private:
    struct Sent
    {
        bool ok = false;
        int status = 0;
        juce::String body, error;
    };

    Sent send (const juce::String& message);
    int findOrStart (juce::String& error);
    static int find();
    static bool isSuperPattern (int port);
    static juce::String mcpPath();

    StartApp startApp;
    int port = 0;
};
} // namespace sp::control
