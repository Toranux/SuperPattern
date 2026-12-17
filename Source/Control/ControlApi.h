#pragma once
#include "Remote.h"

class SuperPatternProcessor;
namespace sp { class Device; struct DeviceType; }

namespace sp::control
{
/** One thing a remote client can do. The list of tools is the whole API: the HTTP server,
    the MCP server and the OpenAPI file are all generated from it. */
struct Tool
{
    juce::String name, description;
    juce::var inputSchema;          // JSON schema of the arguments
    bool readOnly = false;          // changes nothing
    std::function<juce::var (const juce::var&)> run;
};

/**
    The control API of one SuperPattern instance: everything the user can do in the window,
    as named tools with JSON arguments and JSON results. No networking in here, so it can be
    tested headless. Call everything on the message thread.
*/
class Api
{
public:
    explicit Api (SuperPatternProcessor&);

    const std::vector<Tool>& tools() const { return toolList; }

    /** Runs a tool. Throws ApiError with a message the caller can act on. A tool that changes
        something is one undo step. */
    juce::var call (const juce::String& tool, const juce::var& params);

    /** [{name, description, inputSchema, annotations: {readOnlyHint}}], as MCP lists tools. */
    juce::var catalog() const;

    /** The "how to make music with this" guide (markdown). */
    static juce::String guide();

private:
    void add (const juce::String& name, const juce::String& description, const juce::var& properties,
              const juce::StringArray& required, bool readOnly, std::function<juce::var (const juce::var&)> run);

    void registerGeneralTools();
    void registerRackTools();
    void registerPatternTools();
    void registerSongTools();

    const Tool& find (const juce::String& tool) const;
    juce::var run (const Tool&, const juce::var& params);

    // Lookups (throw ApiError when nothing matches)
    sp::Device& device (const juce::var& params, const juce::String& key = "device") const;
    int patternOf (sp::Device&, const juce::var& params, const juce::String& key = "pattern") const;
    int indexOf (const sp::Device&) const;
    juce::var deviceInfo (sp::Device&) const;
    juce::var describeType (const sp::DeviceType&) const;
    juce::var trackToVar (sp::Device&) const;

    FieldList settingsFields();
    FieldList timelineFields();
    juce::var status() const;
    juce::var project (bool withPatterns);
    juce::var batch (const juce::var& params);
    juce::var screenshot (const juce::var& params);
    void requireNoUnsavedChanges (const juce::var& params);
    static juce::var discardSchema();

    static juce::File checkedPath (const juce::var& path, const juce::String& extension, const juce::String& what);
    static juce::var devicePropertySchema (const juce::String& description);
    static juce::var patternPropertySchema (const juce::String& description);

    SuperPatternProcessor& proc;
    std::vector<Tool> toolList;
};
} // namespace sp::control
