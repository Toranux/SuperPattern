#include "ControlServer.h"
#include "ControlApi.h"
#include "LocalHttp.h"
#include "Mcp.h"
#include "../PluginProcessor.h"
#include <juce_events/juce_events.h>
#include <mutex>

#ifndef SP_CONTROL_SERVER
 #define SP_CONTROL_SERVER 1   // CMake turns it off for the Mac App Store build (no network entitlement)
#endif

namespace sp::control
{
namespace
{
constexpr int maxRequestBytes = 16 * 1024 * 1024;
constexpr int callTimeoutMs = 20000;
const char* flagKey = "controlEnabled";

struct Instance
{
    int id = 0;
    SuperPatternProcessor* proc = nullptr;
    std::unique_ptr<Api> api;     // made on first use, on the message thread
};

struct Reply
{
    int status = 200;
    juce::String body;      // empty: no body (202)
};

/** What running a tool (or listing them) gave: the result, or a status and what to fix. */
struct Outcome
{
    int status = 200;
    juce::var result;
    juce::String error;
};

/** The processors of this process. Shared with queued jobs, so a job that runs late is still safe. */
struct State
{
    std::mutex mutex;
    std::vector<Instance> instances;
    int lastId = 0;
};

Reply jsonReply (int status, const juce::var& v)
{
    return { status, juce::JSON::toString (v, true) };
}

Reply errorReply (int status, const juce::String& message)
{
    return jsonReply (status, Obj().add ("ok", false).add ("error", message));
}

Reply callReply (const Outcome& o)
{
    if (o.status == 200)
        return jsonReply (200, Obj().add ("ok", true).add ("result", o.result));
    return errorReply (o.status, o.error);
}

mcp::Outcome toMcp (const Outcome& o)
{
    return { o.result, o.status == 200 ? juce::String() : o.error };
}

juce::String statusText (int code)
{
    switch (code)
    {
        case 200: return "OK";
        case 202: return "Accepted";
        case 400: return "Bad Request";
        case 403: return "Forbidden";
        case 404: return "Not Found";
        case 405: return "Method Not Allowed";
        case 413: return "Payload Too Large";
        case 503: return "Service Unavailable";
        case 504: return "Gateway Timeout";
        default:  return "Error";
    }
}

/** The catalog as an OpenAPI 3 document (for tools that speak OpenAPI instead of MCP). */
juce::var openApi (const juce::var& catalog, int port)
{
    Obj paths;
    for (auto& t : *catalog.getArray())
    {
        const auto name = t.getProperty ("name", {}).toString();
        const auto body = Obj().add ("required", true)
                               .add ("content", Obj().add ("application/json", Obj().add ("schema", t.getProperty ("inputSchema", {}))));
        const auto responses = Obj().add ("200", Obj().add ("description", "{\"ok\": true, \"result\": ...}"))
                                    .add ("400", Obj().add ("description", "{\"ok\": false, \"error\": \"what to fix\"}"));
        paths.add ("/call/" + name, Obj().add ("post", Obj().add ("operationId", name)
                                                              .add ("summary", t.getProperty ("description", {}))
                                                              .add ("requestBody", body).add ("responses", responses)));
    }
    return Obj().add ("openapi", "3.0.3")
                .add ("info", Obj().add ("title", "SuperPattern control API").add ("version", juce::String (SP_VERSION_STRING)))
                .add ("servers", juce::Array<juce::var> { Obj().add ("url", "http://127.0.0.1:" + juce::String (port)).var() })
                .add ("paths", paths);
}

//==============================================================================
Server::Runner currentRunner();

class Impl : private juce::Thread
{
public:
    Impl() : juce::Thread ("SuperPattern control server"), state (std::make_shared<State>()) {}
    ~Impl() override { stop(); }

    bool start()
    {
        if (isThreadRunning())
            return true;
        for (int p : net::candidatePorts())
        {
            if (listener.createListener (p, "127.0.0.1"))
            {
                port = p;
                startThread();
                return true;
            }
        }
        return false;
    }

    void stop()
    {
        signalThreadShouldExit();
        listener.close();            // wakes waitForNextConnection()
        stopThread (3000);
        port = 0;
    }

    int getPort() const { return port.load(); }

    //==========================================================================
    void add (SuperPatternProcessor& p)
    {
        const std::lock_guard<std::mutex> lock (state->mutex);
        auto& i = state->instances.emplace_back();
        i.id = ++state->lastId;
        i.proc = &p;
    }

    /** Returns true when no instance is left. */
    bool remove (SuperPatternProcessor& p)
    {
        const std::lock_guard<std::mutex> lock (state->mutex);
        auto& list = state->instances;
        list.erase (std::remove_if (list.begin(), list.end(), [&] (const Instance& i) { return i.proc == &p; }), list.end());
        return list.empty();
    }

    int size() const
    {
        const std::lock_guard<std::mutex> lock (state->mutex);
        return (int) state->instances.size();
    }

private:
    void run() override
    {
        while (! threadShouldExit())
        {
            std::unique_ptr<juce::StreamingSocket> client (listener.waitForNextConnection());
            if (client == nullptr)
            {
                if (threadShouldExit()) break;
                wait (50);
                continue;
            }
            handle (*client);
        }
    }

    //==========================================================================
    struct Request
    {
        juce::String method, path, query, host, origin, instanceHeader;
        juce::MemoryBlock body;
    };

    /** Reads one HTTP request. Returns an error reply when it is not acceptable. */
    bool read (juce::StreamingSocket& s, Request& r, Reply& error)
    {
        juce::MemoryBlock data;
        int headerEnd = -1;
        char buffer[8192];
        const auto deadline = juce::Time::getMillisecondCounter() + 5000;

        auto fill = [&]
        {
            if (juce::Time::getMillisecondCounter() > deadline || s.waitUntilReady (true, 1000) != 1)
                return false;
            const int n = s.read (buffer, (int) sizeof (buffer), false);
            if (n <= 0) return false;
            data.append (buffer, (size_t) n);
            return true;
        };

        while (headerEnd < 0)
        {
            if (data.getSize() > 65536 || ! fill()) { error = errorReply (400, "Bad request"); return false; }
            const auto* p = static_cast<const char*> (data.getData());
            for (size_t i = 3; i < data.getSize() && headerEnd < 0; ++i)
                if (p[i - 3] == '\r' && p[i - 2] == '\n' && p[i - 1] == '\r' && p[i] == '\n')
                    headerEnd = (int) i + 1;
        }

        juce::StringArray lines;
        lines.addLines (juce::String::fromUTF8 (static_cast<const char*> (data.getData()), headerEnd));
        juce::StringArray first;
        first.addTokens (lines[0], " ", {});
        if (first.size() < 2) { error = errorReply (400, "Bad request"); return false; }
        r.method = first[0].toUpperCase();
        r.path = first[1];
        if (const int q = r.path.indexOfChar ('?'); q >= 0)
        {
            r.query = r.path.substring (q + 1);
            r.path = r.path.substring (0, q);
        }

        int length = 0;
        for (int i = 1; i < lines.size(); ++i)
        {
            const auto colon = lines[i].indexOfChar (':');
            if (colon < 0) continue;
            const auto name = lines[i].substring (0, colon).trim().toLowerCase();
            const auto value = lines[i].substring (colon + 1).trim();
            if (name == "content-length") length = value.getIntValue();
            else if (name == "host") r.host = value;
            else if (name == "origin") r.origin = value;
            else if (name == juce::String (net::instanceHeader).toLowerCase()) r.instanceHeader = value;
        }

        if (length < 0 || length > maxRequestBytes) { error = errorReply (413, "Request too large"); return false; }
        r.body.append (static_cast<const char*> (data.getData()) + headerEnd, data.getSize() - (size_t) headerEnd);
        while ((int) r.body.getSize() < length)
        {
            if (! fill()) { error = errorReply (400, "Incomplete request"); return false; }
            r.body.reset();
            r.body.append (static_cast<const char*> (data.getData()) + headerEnd, data.getSize() - (size_t) headerEnd);
        }
        return true;
    }

    void handle (juce::StreamingSocket& s)
    {
        Request request;
        Reply reply;
        if (read (s, request, reply))
            reply = route (request);

        const auto body = reply.body.toUTF8();
        juce::String head;
        head << "HTTP/1.1 " << reply.status << " " << statusText (reply.status) << "\r\n";
        if (reply.body.isNotEmpty())
            head << "Content-Type: application/json; charset=utf-8\r\n";
        head
             << "Content-Length: " << (int) body.sizeInBytes() - 1 << "\r\n"
             << "Cache-Control: no-store\r\n"
             << "Connection: close\r\n\r\n";
        const auto headBytes = head.toUTF8();
        s.write (headBytes.getAddress(), (int) headBytes.sizeInBytes() - 1);
        s.write (body.getAddress(), (int) body.sizeInBytes() - 1);
    }

    Reply route (const Request& r)
    {
        // Only programs on this computer may talk to it: no web page (Origin) and no DNS-rebinding (Host).
        const auto hostName = r.host.upToLastOccurrenceOf (":", false, false);
        if (r.origin.isNotEmpty() || ! (hostName == "127.0.0.1" || hostName == "localhost" || r.host == "127.0.0.1" || r.host == "localhost"))
            return errorReply (403, "Only local programs may use this API");

        if (r.method == "GET" && r.path == "/health")
            return jsonReply (200, health());

        return serve (r);
    }

    /** The routes behind the safety checks. */
    Reply serve (const Request& r)
    {
        const auto& path = r.path;
        int instanceId = r.instanceHeader.getIntValue();
        for (auto& part : juce::StringArray::fromTokens (r.query, "&", {}))
            if (part.startsWith ("instance="))
                instanceId = part.fromFirstOccurrenceOf ("=", false, false).getIntValue();

        if (r.method == "GET" && (path == "/tools" || path == "/openapi.json"))
        {
            const auto tools = listTools (instanceId);
            if (tools.status != 200)
                return callReply (tools);
            return jsonReply (200, path == "/tools" ? tools.result : openApi (tools.result, port.load()));
        }

        if (r.method == "POST" && path.startsWith ("/call/"))
        {
            const auto tool = juce::URL::removeEscapeChars (path.fromFirstOccurrenceOf ("/call/", false, false));
            juce::var args;
            const auto text = r.body.toString().trim();
            if (text.isNotEmpty() && juce::JSON::parse (text, args).failed())
                return errorReply (400, "The request body is not valid JSON");
            return callReply (callTool (tool, args, instanceId));
        }

        if (path == "/mcp")
        {
            if (r.method != "POST")
                return errorReply (405, "POST JSON-RPC messages to /mcp (there is no event stream)");
            juce::var message;
            if (juce::JSON::parse (r.body.toString(), message).failed() || message.isVoid())
                return jsonReply (400, Obj().add ("jsonrpc", "2.0").add ("id", juce::var())
                                            .add ("error", Obj().add ("code", -32700).add ("message", "Parse error: the body is not JSON")));
            const auto answer = mcp::handle (message,
                [this, instanceId] { return toMcp (listTools (instanceId)); },
                [this, instanceId] (const juce::String& tool, const juce::var& args) { return toMcp (callTool (tool, args, instanceId)); });
            return answer.isVoid() ? Reply { 202, {} } : jsonReply (200, answer);
        }

        return errorReply (404, "Not found. Routes: GET /health, GET /tools, GET /openapi.json, POST /call/<tool>, POST /mcp");
    }

    Outcome listTools (int instanceId)
    {
        return onMessageThread ([] (Api& api) { return api.catalog(); }, instanceId);
    }

    Outcome callTool (const juce::String& tool, const juce::var& args, int instanceId)
    {
        return onMessageThread ([tool, args] (Api& api) { return api.call (tool, args); }, instanceId);
    }

    juce::var health() const
    {
        juce::Array<juce::var> list;
        {
            const std::lock_guard<std::mutex> lock (state->mutex);
            for (auto& i : state->instances)
                list.add (Obj().add ("id", i.id).add ("name", i.proc->getVirtualPortName()));
        }
        return Obj().add ("ok", true).add ("app", net::appName).add ("version", juce::String (SP_VERSION_STRING))
                    .add ("port", port.load()).add ("instances", list);
    }

    /** Runs `fn` on the message thread (the UI thread), where the engine may be edited, and waits for it.
        `fn` must own everything it uses: it may run after this call has given up. */
    template <typename Fn>
    Outcome onMessageThread (Fn fn, int instanceId)
    {
        struct Job
        {
            juce::WaitableEvent done;
            Outcome reply;
        };
        auto job = std::make_shared<Job>();

        auto work = [shared = state, job, fn, instanceId]
        {
            job->reply = execute (*shared, fn, instanceId);
            job->done.signal();
        };

        if (auto custom = currentRunner())
        {
            custom (work);
        }
        else
        {
            if (juce::MessageManager::getInstanceWithoutCreating() == nullptr)
                return { 503, {}, "SuperPattern's window is not running" };
            juce::MessageManager::callAsync (work);
        }

        for (int waited = 0; ! job->done.wait (100); waited += 100)
        {
            if (threadShouldExit())
                return { 503, {}, "SuperPattern is shutting down" };
            if (waited >= callTimeoutMs)
                return { 504, {}, "SuperPattern did not answer in time. Is a dialog open in its window? Close it and try again" };
        }
        return job->reply;
    }

    template <typename Fn>
    static Outcome execute (State& state, Fn& fn, int instanceId)
    {
        const std::lock_guard<std::mutex> lock (state.mutex);
        Instance* chosen = nullptr;
        for (auto& i : state.instances)
            if (instanceId <= 0 || i.id == instanceId) { chosen = &i; break; }
        if (chosen == nullptr)
            return { 404, {}, "No such SuperPattern instance. See GET /health" };

        try
        {
            if (chosen->api == nullptr)
                chosen->api = std::make_unique<Api> (*chosen->proc);
            return { 200, fn (*chosen->api), {} };
        }
        catch (const ApiError& e)
        {
            return { 400, {}, e.message };
        }
        catch (const std::exception& e)
        {
            return { 500, {}, juce::String ("Internal error: ") + e.what() };
        }
    }

    juce::StreamingSocket listener;
    std::atomic<int> port { 0 };
    std::shared_ptr<State> state;
};

std::mutex lifeLock;
std::unique_ptr<Impl> impl;
Server::Runner customRunner;      // guarded by lifeLock
bool running() { return impl != nullptr && impl->getPort() > 0; }

Server::Runner currentRunner()
{
    const std::lock_guard<std::mutex> lock (lifeLock);
    return customRunner;
}
} // namespace

//==============================================================================
bool Server::isEnabled()
{
   #if ! SP_CONTROL_SERVER
    return false;
   #else
    const auto env = juce::SystemStats::getEnvironmentVariable ("SUPERPATTERN_CONTROL", {}).trim();
    if (env == "0" || env.equalsIgnoreCase ("off") || env.equalsIgnoreCase ("false")) return false;
    if (env == "1" || env.equalsIgnoreCase ("on")  || env.equalsIgnoreCase ("true"))  return true;
    return SuperPatternProcessor::getAppFlag (flagKey, true);
   #endif
}

void Server::attach (SuperPatternProcessor& p)
{
    const std::lock_guard<std::mutex> lock (lifeLock);
    if (impl == nullptr)
        impl = std::make_unique<Impl>();
    impl->add (p);
    if (isEnabled())
        impl->start();
}

void Server::detach (SuperPatternProcessor& p)
{
    const std::lock_guard<std::mutex> lock (lifeLock);
    if (impl != nullptr && impl->remove (p))
        impl.reset();
}

void Server::setEnabled (bool on)
{
   #if SP_CONTROL_SERVER
    SuperPatternProcessor::setAppFlag (flagKey, on);
    const std::lock_guard<std::mutex> lock (lifeLock);
    if (impl == nullptr)
        return;
    if (on) impl->start();
    else    impl->stop();
   #else
    juce::ignoreUnused (on);
   #endif
}

juce::File Server::bridgeFile()
{
    // The standalone app has it next to its own program; a plugin points at the installed app.
    const auto exe = juce::File::getSpecialLocation (juce::File::currentExecutableFile);
   #if JUCE_WINDOWS
    return exe.getSiblingFile ("superpattern-mcp.exe");
   #elif JUCE_MAC
    const auto inThisApp = exe.getSiblingFile ("superpattern-mcp");
    return inThisApp.existsAsFile() ? inThisApp : juce::File ("/Applications/SuperPattern.app/Contents/MacOS/superpattern-mcp");
   #else
    return exe.getSiblingFile ("superpattern-mcp");
   #endif
}

int Server::getPort()
{
    const std::lock_guard<std::mutex> lock (lifeLock);
    return running() ? impl->getPort() : 0;
}

void Server::setRunner (Runner r)
{
    const std::lock_guard<std::mutex> lock (lifeLock);
    customRunner = std::move (r);
}

int Server::numInstances()
{
    const std::lock_guard<std::mutex> lock (lifeLock);
    return impl != nullptr ? impl->size() : 0;
}
} // namespace sp::control
