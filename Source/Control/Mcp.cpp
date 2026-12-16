#include "Mcp.h"
#include "Remote.h"

namespace sp::control::mcp
{
namespace
{
constexpr const char* instructions =
    "SuperPattern is a rack of MIDI pattern sequencers (drums, melody, bass, chords, oriental percussion "
    "and melody) with a song timeline. It makes no sound: it sends MIDI to a synth or sampler. "
    "Call get_guide first, then get_status and list_devices. Build with add_device, set_pattern and play "
    "(batch runs several tools in one go). undo / redo step back and forth; screenshot shows the window.";

juce::var answer (const juce::var& id, const juce::var& result)
{
    return Obj().add ("jsonrpc", "2.0").add ("id", id).add ("result", result);
}

juce::var error (const juce::var& id, int code, const juce::String& message)
{
    return Obj().add ("jsonrpc", "2.0").add ("id", id).add ("error", Obj().add ("code", code).add ("message", message));
}

juce::var text (const juce::String& t) { return Obj().add ("type", "text").add ("text", t); }

juce::var initialize (const juce::var& params)
{
    const auto asked = params.getProperty ("protocolVersion", {}).toString();
    return Obj().add ("protocolVersion", versions().contains (asked) ? asked : versions()[0])
                .add ("capabilities", Obj().add ("tools", Obj().add ("listChanged", false)))
                .add ("serverInfo", Obj().add ("name", "superpattern").add ("title", "SuperPattern")
                                         .add ("version", juce::String (SP_VERSION_STRING)))
                .add ("instructions", juce::String (instructions));
}

/** One message; void when it needs no answer. */
juce::var one (const juce::var& message, const ListTools& list, const CallTool& call)
{
    auto* o = message.getDynamicObject();      // null for arrays and plain values
    if (o == nullptr)
        return error ({}, -32600, "Invalid request: expected a JSON-RPC object");

    // A notification (no id), or an answer to something we never ask: nothing to say.
    if (! o->hasProperty ("id"))
        return {};
    const auto id = o->getProperty ("id");
    if (! o->hasProperty ("method"))
        return {};

    const auto method = o->getProperty ("method").toString();
    const auto params = o->getProperty ("params");

    if (method == "initialize")      return answer (id, initialize (params));
    if (method == "ping")            return answer (id, Obj());
    if (method == "resources/list")  return answer (id, Obj().add ("resources", juce::Array<juce::var>()));
    if (method == "prompts/list")    return answer (id, Obj().add ("prompts", juce::Array<juce::var>()));

    if (method == "tools/list")
    {
        const auto tools = list();
        if (! tools.ok())
            return error (id, -32000, tools.error);
        return answer (id, Obj().add ("tools", tools.result));
    }

    if (method == "tools/call")
    {
        const auto name = params.getProperty ("name", {}).toString();
        if (name.isEmpty())
            return error (id, -32602, "tools/call needs params.name");
        auto arguments = params.getProperty ("arguments", {});
        if (arguments.isVoid())
            arguments = Obj();
        return answer (id, toolResult (call (name, arguments)));
    }

    return error (id, -32601, "Unknown method " + method);
}
} // namespace

const juce::StringArray& versions()
{
    static const juce::StringArray v { "2025-06-18", "2025-03-26", "2024-11-05" };
    return v;
}

juce::var handle (const juce::var& message, const ListTools& list, const CallTool& call)
{
    if (! message.isArray())
        return one (message, list, call);

    juce::Array<juce::var> out;
    for (auto& m : *message.getArray())
        if (auto reply = one (m, list, call); ! reply.isVoid())
            out.add (reply);
    return out.isEmpty() ? juce::var() : juce::var (out);
}

juce::var toolResult (const Outcome& outcome)
{
    if (! outcome.ok())   // a tool error, not a protocol error: the AI reads what to fix
        return Obj().add ("content", juce::Array<juce::var> { text (outcome.error) }).add ("isError", true);

    const auto& r = outcome.result;
    if (isImage (r))
        return Obj().add ("content", juce::Array<juce::var> {
                              Obj().add ("type", "image").add ("data", r["png_base64"]).add ("mimeType", "image/png").var(),
                              text (r["note"].toString()) });

    const auto pretty = r.isString() ? r.toString() : juce::JSON::toString (r, false).replace ("\r\n", "\n");
    return Obj().add ("content", juce::Array<juce::var> { text (pretty) })
                .add ("structuredContent", r.getDynamicObject() != nullptr ? r : Obj().add ("result", r).var());
}

juce::var imageResult (const juce::MemoryBlock& png, const juce::String& note)
{
    return Obj().add ("png_base64", juce::Base64::toBase64 (png.getData(), png.getSize()))
                .add ("mimeType", "image/png").add ("note", note);
}

bool isImage (const juce::var& result)
{
    auto* o = result.getDynamicObject();
    return o != nullptr && o->hasProperty ("png_base64") && o->getProperty ("mimeType").toString() == "image/png";
}
} // namespace sp::control::mcp
