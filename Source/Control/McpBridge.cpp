#include "McpBridge.h"
#include "LocalHttp.h"
#include <iostream>
#include <string>

namespace sp::control
{
namespace
{
constexpr const char* notRunning =
    "SuperPattern did not start. Open SuperPattern, and check Settings > AI assistants > "
    "\"Let AI assistants play and edit this\".";

juce::String rpcError (const juce::var& id, const juce::String& message)
{
    auto error = new juce::DynamicObject();
    error->setProperty ("code", -32000);
    error->setProperty ("message", message);
    auto reply = new juce::DynamicObject();
    reply->setProperty ("jsonrpc", "2.0");
    reply->setProperty ("id", id);
    reply->setProperty ("error", juce::var (error));
    return juce::JSON::toString (juce::var (reply), true);
}

/** The ids a reply must carry: one message, or every message of a batch that has one. */
juce::Array<juce::var> idsOf (const juce::var& message)
{
    juce::Array<juce::var> ids;
    auto add = [&ids] (const juce::var& m)
    {
        if (auto* o = m.getDynamicObject(); o != nullptr && o->hasProperty ("id"))
            ids.add (o->getProperty ("id"));
    };
    if (auto* list = message.getArray())
        for (auto& m : *list) add (m);
    else
        add (message);
    return ids;
}
} // namespace

McpBridge::McpBridge (StartApp start) : startApp (std::move (start)) {}

int McpBridge::run (std::istream& in, std::ostream& out, std::ostream& log)
{
    std::string line;
    while (std::getline (in, line))
    {
        const auto message = juce::String::fromUTF8 (line.data(), (int) line.size()).trim();
        if (message.isEmpty())
            continue;
        const auto reply = forward (message, log);
        if (reply.isEmpty())
            continue;
        out << reply.toStdString() << '\n';
        out.flush();
        if (! out.good())
            return 1;
    }
    return 0;
}

juce::String McpBridge::forward (const juce::String& line, std::ostream& log)
{
    const auto sent = send (line);
    if (sent.ok && sent.status == 202)
        return {};                                   // a notification: nothing to answer

    if (sent.ok && sent.status == 200)
    {
        if (! sent.body.containsAnyOf ("\r\n"))
            return sent.body.trim();
        return juce::JSON::toString (juce::JSON::parse (sent.body), true);   // one line
    }

    // Say what went wrong, as a JSON-RPC error for each message that waits for an answer.
    auto why = sent.error;
    if (why.isEmpty())
    {
        const auto body = juce::JSON::parse (sent.body);
        why = body["error"].isObject() ? body["error"]["message"].toString() : body["error"].toString();
        if (why.isEmpty())
            why = "SuperPattern answered HTTP " + juce::String (sent.status);
    }
    log << "superpattern-mcp: " << why.toStdString() << std::endl;

    const auto ids = idsOf (juce::JSON::parse (line));
    juce::StringArray replies;
    for (auto& id : ids)
        replies.add (rpcError (id, why));
    if (replies.size() <= 1)
        return replies.joinIntoString ({});
    return "[" + replies.joinIntoString (",") + "]";
}

McpBridge::Sent McpBridge::send (const juce::String& message)
{
    Sent last;
    for (int attempt = 0; attempt < 2; ++attempt)   // twice: the app may have closed since the last message
    {
        if (port == 0 || ! isSuperPattern (port))
        {
            port = findOrStart (last.error);
            if (port == 0)
                return last;
        }

        const auto r = net::request (port, "POST", mcpPath(), message, {}, 500, 15 * 60 * 1000);
        if (r.status != 0)
            return { true, r.status, r.body, {} };

        port = 0;
        last.error = "Lost the connection to SuperPattern. Is it still open?";
    }
    return last;
}

int McpBridge::findOrStart (juce::String& error)
{
    if (const int p = find(); p != 0)
        return p;

    juce::String whyNot;
    if (startApp == nullptr || ! startApp (whyNot))
    {
        error = whyNot.isNotEmpty() ? whyNot : juce::String (notRunning);
        return 0;
    }

    const auto deadline = juce::Time::getMillisecondCounter() + (juce::uint32) startTimeoutMs;
    while (juce::Time::getMillisecondCounter() < deadline)
    {
        juce::Thread::sleep (300);
        if (const int p = find(); p != 0)
            return p;
    }
    error = notRunning;
    return 0;
}

int McpBridge::find()
{
    for (int p : net::candidatePorts())
        if (isSuperPattern (p))
            return p;
    return 0;
}

bool McpBridge::isSuperPattern (int p)
{
    const auto r = net::request (p, "GET", "/health", {}, {}, 500, 3000);
    return r.status == 200 && juce::JSON::parse (r.body)["app"].toString() == net::appName;
}

juce::String McpBridge::mcpPath()
{
    // SUPERPATTERN_INSTANCE picks one of several plugin instances in a DAW (see GET /health).
    const auto instance = juce::SystemStats::getEnvironmentVariable ("SUPERPATTERN_INSTANCE", {}).trim();
    return instance.containsOnly ("0123456789") && instance.isNotEmpty() ? "/mcp?instance=" + instance : juce::String ("/mcp");
}

bool McpBridge::startInstalledApp (juce::String& whyNot)
{
    // SUPERPATTERN_APP points at another app (tests, unusual installs).
    const auto exe = juce::File::getSpecialLocation (juce::File::currentExecutableFile);
    const auto fromEnv = juce::SystemStats::getEnvironmentVariable ("SUPERPATTERN_APP", {});
    juce::File app;
    if (fromEnv.isNotEmpty())
        app = juce::File (fromEnv);
    else
    {
       #if JUCE_MAC
        const auto bundle = exe.getParentDirectory().getParentDirectory().getParentDirectory();   // X.app/Contents/MacOS/bridge
        app = bundle.hasFileExtension ("app") ? bundle : exe.getSiblingFile ("SuperPattern.app");
        if (! app.exists())
            app = juce::File ("/Applications/SuperPattern.app");
       #elif JUCE_WINDOWS
        app = exe.getSiblingFile ("SuperPattern.exe");
       #else
        app = exe.getSiblingFile ("SuperPattern");
       #endif
    }

    if (! app.exists())
    {
        whyNot = "SuperPattern is not running and the app was not found at " + app.getFullPathName()
               + ". Open SuperPattern (or the plugin in your DAW) and try again.";
        return false;
    }

   #if JUCE_LINUX || JUCE_BSD
    // A child whose output goes to /dev/null: stdout belongs to the MCP messages.
    static juce::ChildProcess child;
    const bool started = child.start (app.getFullPathName(), 0);
   #else
    const bool started = app.startAsProcess();   // detached (LaunchServices / ShellExecute)
   #endif
    if (! started)
        whyNot = "Could not start " + app.getFullPathName();
    return started;
}
} // namespace sp::control
