#pragma once
#include <juce_core/juce_core.h>
#include <functional>

/**
    MCP (Model Context Protocol) messages: JSON-RPC 2.0 with the methods initialize, ping,
    tools/list and tools/call. Used by the server's POST /mcp (Streamable HTTP, JSON answers).
    No networking and no engine in here: the caller lists and runs the tools.
*/
namespace sp::control::mcp
{
/** The outcome of running one tool. `error` set = the tool refused (the AI reads it). */
struct Outcome
{
    juce::var result;
    juce::String error;
    bool ok() const { return error.isEmpty(); }
};

using ListTools = std::function<Outcome()>;                                         // result: the tool list
using CallTool  = std::function<Outcome (const juce::String& tool, const juce::var& arguments)>;

/** The protocol versions understood, newest first. */
const juce::StringArray& versions();

/** Answers one JSON-RPC message or a batch (an array). Returns void when there is nothing to
    answer (only notifications): the server then replies HTTP 202. */
juce::var handle (const juce::var& message, const ListTools&, const CallTool&);

/** A tool's outcome as MCP content: text and structuredContent, an image, or isError. */
juce::var toolResult (const Outcome&);

/** A tool result that is a picture: {"png_base64", "mimeType", "note"}. Shown as an MCP image. */
juce::var imageResult (const juce::MemoryBlock& png, const juce::String& note);
bool isImage (const juce::var& result);
} // namespace sp::control::mcp
