#pragma once
#include <juce_core/juce_core.h>
#include <deque>
#include <optional>

namespace sp
{
/**
    Undo / redo of the whole project, as snapshots of its project text.

    The owner records the project after each edit (a click in the window, an AI call); a
    snapshot that does not differ from the last one is ignored. Two snapshots are compared by
    their `key`: the project without view state (selected pattern, collapsed, zoom), so playing
    the song or scrolling is never an undo step. The same keys tell whether there are unsaved
    changes. Message thread only; no JUCE objects other than strings, so it is easy to test.
*/
class UndoHistory
{
public:
    /** A new start (new project, opened file, host session): no steps, nothing unsaved. */
    void reset (const juce::String& text, juce::int64 key)
    {
        undoSteps.clear();
        redoSteps.clear();
        current = { text, key };
        savedKey = key;
    }

    /** Records the project. Returns true when it changed (a new undo step). */
    bool record (const juce::String& text, juce::int64 key)
    {
        if (key == current.key)
        {
            current.text = text;              // same content, newer view state
            return false;
        }
        undoSteps.push_back (std::move (current));
        current = { text, key };
        redoSteps.clear();
        trim();
        return true;
    }

    /** The project to restore, or nothing when there is no step. */
    std::optional<juce::String> undo() { return step (undoSteps, redoSteps); }
    std::optional<juce::String> redo() { return step (redoSteps, undoSteps); }

    bool canUndo() const { return ! undoSteps.empty(); }
    bool canRedo() const { return ! redoSteps.empty(); }
    int numUndoSteps() const { return (int) undoSteps.size(); }

    void markSaved()               { savedKey = current.key; }
    bool isModified() const        { return current.key != savedKey; }

    static constexpr int maxSteps = 100;
    static constexpr size_t maxBytes = 64u << 20;     // all snapshots together

private:
    struct Snapshot
    {
        juce::String text;
        juce::int64 key = 0;
    };

    std::optional<juce::String> step (std::deque<Snapshot>& from, std::deque<Snapshot>& to)
    {
        if (from.empty())
            return std::nullopt;
        to.push_back (std::move (current));
        current = std::move (from.back());
        from.pop_back();
        return current.text;
    }

    void trim()
    {
        auto bytes = [this]
        {
            size_t n = current.text.getNumBytesAsUTF8();
            for (auto* list : { &undoSteps, &redoSteps })
                for (auto& s : *list)
                    n += s.text.getNumBytesAsUTF8();
            return n;
        };
        while (undoSteps.size() > (size_t) maxSteps || (undoSteps.size() > 1 && bytes() > maxBytes))
            undoSteps.pop_front();
    }

    std::deque<Snapshot> undoSteps, redoSteps;
    Snapshot current;
    juce::int64 savedKey = 0;
};
} // namespace sp
