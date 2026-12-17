#pragma once
#include <juce_core/juce_core.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include "../Timeline.h"
#include <atomic>
#include <functional>
#include <stdexcept>
#include <vector>

/**
    Building blocks of the remote-control API (AI / scripts): JSON in, JSON out.

    A device describes its settings once, as a FieldList. The same list reads them, writes them
    (with range checks and clear error messages) and produces the JSON schema the AI sees, so a
    new setting is a single line and can never get out of step with its description.
*/
namespace sp::control
{
/** An error the caller can fix (bad value, unknown name ...). The message goes back to the AI. */
struct ApiError : std::runtime_error
{
    explicit ApiError (const juce::String& m) : std::runtime_error (m.toStdString()), message (m) {}
    juce::String message;
};

[[noreturn]] inline void fail (const juce::String& message) { throw ApiError (message); }

//==============================================================================
// JSON helpers
/** `Obj().add ("a", 1).add ("b", "x")` -> {"a":1,"b":"x"} */
class Obj
{
public:
    Obj() : o (new juce::DynamicObject()) {}
    Obj& add (const juce::String& key, const juce::var& v) { o->setProperty (key, v); return *this; }
    operator juce::var() const { return juce::var (o.get()); }   // NOLINT: implicit on purpose
    juce::var var() const { return juce::var (o.get()); }
private:
    juce::DynamicObject::Ptr o;
};

inline juce::var arrayOf (const juce::StringArray& s)
{
    juce::Array<juce::var> a;
    for (auto& x : s) a.add (x);
    return a;
}

// Note: in JUCE an array is also isObject(), but has no DynamicObject.
inline bool hasKey (const juce::var& v, const juce::String& key) { auto* o = v.getDynamicObject(); return o != nullptr && o->hasProperty (key); }
inline juce::var getKey (const juce::var& v, const juce::String& key) { return v.isObject() ? v.getProperty (key, juce::var()) : juce::var(); }

/** Visits every property of a JSON object. */
inline void forEachKey (const juce::var& v, const std::function<void (const juce::String&, const juce::var&)>& fn)
{
    if (auto* o = v.getDynamicObject())
        for (auto& p : o->getProperties())
            fn (p.name.toString(), p.value);
}

//==============================================================================
// Values
/** Middle C = C3 = 60 (the same everywhere in SuperPattern). */
inline juce::String noteName (int note) { return juce::MidiMessage::getMidiNoteName (note, true, true, 3); }

/** 0-127 or a name such as "C3", "F#1", "Bb2". */
inline int parseNote (const juce::var& v, const juce::String& what)
{
    if (v.isInt() || v.isInt64() || v.isDouble())
    {
        const int n = juce::roundToInt ((double) v);
        if (n < 0 || n > 127)
            fail (what + ": the MIDI note must be 0-127 (got " + juce::String (n) + ")");
        return n;
    }
    if (v.isString())
    {
        const auto s = v.toString().trim();
        if (s.isNotEmpty() && (juce::CharacterFunctions::isDigit (s[0]) || s[0] == '-') && s.containsOnly ("0123456789-"))
            return parseNote (juce::var (s.getIntValue()), what);

        static const int semitone[] = { 9, 11, 0, 2, 4, 5, 7 };   // A B C D E F G
        const auto letter = juce::CharacterFunctions::toUpperCase (s[0]);
        if (letter >= 'A' && letter <= 'G')
        {
            int pc = semitone[letter - 'A'], i = 1;
            while (i < s.length() && (s[i] == '#' || s[i] == 'b' || s[i] == 'B'))
                pc += s[i++] == '#' ? 1 : -1;
            const auto octave = s.substring (i);
            if (octave.isNotEmpty() && octave.containsOnly ("-0123456789"))
            {
                const int n = (octave.getIntValue() + 2) * 12 + pc;
                if (n >= 0 && n <= 127)
                    return n;
            }
        }
    }
    fail (what + ": not a MIDI note: " + v.toString() + " (use 0-127 or a name like C3; middle C is C3 = 60)");
}

inline double asNumber (const juce::var& v, const juce::String& what)
{
    if (v.isInt() || v.isInt64() || v.isDouble() || v.isBool())
        return (double) v;
    if (v.isString())
    {
        const auto s = v.toString().trim();
        if (s.isNotEmpty() && s.containsOnly ("0123456789.-+eE"))
            return s.getDoubleValue();
    }
    fail (what + ": expected a number");
}

inline int asInt (const juce::var& v, const juce::String& what) { return juce::roundToInt (asNumber (v, what)); }

inline bool asBool (const juce::var& v, const juce::String& what)
{
    if (v.isBool()) return (bool) v;
    if (v.isInt() || v.isInt64() || v.isDouble()) return (double) v != 0.0;
    if (v.isString())
    {
        const auto s = v.toString().trim().toLowerCase();
        if (s == "true" || s == "on" || s == "yes" || s == "1")  return true;
        if (s == "false" || s == "off" || s == "no" || s == "0") return false;
    }
    fail (what + ": expected true or false");
}

/** An index into `names`, given as the name (any case) or as the number. */
inline int asChoice (const juce::var& v, const juce::StringArray& names, const juce::String& what)
{
    if (v.isString())
    {
        const auto s = v.toString().trim();
        for (int i = 0; i < names.size(); ++i)
            if (names[i].equalsIgnoreCase (s))
                return i;
        if (! s.containsOnly ("0123456789"))
            fail (what + ": unknown value \"" + s + "\". Use one of: " + names.joinIntoString (", "));
    }
    const int i = asInt (v, what);
    if (i < 0 || i >= names.size())
        fail (what + ": " + juce::String (i) + " is out of range. Use one of: " + names.joinIntoString (", ") + " (or 0-" + juce::String (names.size() - 1) + ")");
    return i;
}

/** A pattern: its number 0-31, or its name "A1" .. "D8" (bank A-D, slot 1-8). */
inline int parsePattern (const juce::var& v, int count, const juce::String& what)
{
    int index = -1;
    if (v.isString())
    {
        const auto s = v.toString().trim().toUpperCase();
        if (s.length() >= 2 && s[0] >= 'A' && s[0] <= 'D' && s.substring (1).containsOnly ("0123456789"))
            index = (s[0] - 'A') * 8 + s.substring (1).getIntValue() - 1;
        else if (s.containsOnly ("0123456789"))
            index = s.getIntValue();
    }
    else if (v.isInt() || v.isInt64() || v.isDouble())
    {
        index = juce::roundToInt ((double) v);
    }
    if (index < 0 || index >= count)
        fail (what + ": no such pattern. Use 0-" + juce::String (count - 1) + " or a name from A1 to D8");
    return index;
}

/** A JSON schema for a single value. */
inline juce::var prop (const juce::String& type, const juce::String& description)
{
    return Obj().add ("type", type).add ("description", description);
}

//==============================================================================
/** A value that can live in a plain variable or in a std::atomic. */
template <typename T>
struct Ref
{
    Ref (T& v)              : get ([&v] { return v; }),             set ([&v] (T x) { v = x; }) {}
    Ref (std::atomic<T>& v) : get ([&v] { return v.load(); }),      set ([&v] (T x) { v.store (x); }) {}
    Ref (std::function<T()> g, std::function<void (T)> s) : get (std::move (g)), set (std::move (s)) {}
    std::function<T()> get;
    std::function<void (T)> set;
};

/** One named setting. */
struct Field
{
    juce::String key, help;
    juce::var schema;                                   // JSON schema of the value
    std::function<juce::var()> get;
    std::function<void (const juce::var&)> set;         // throws ApiError
    bool readOnly = false;
};

class FieldList
{
public:
    FieldList& addInt (const juce::String& key, Ref<int> r, int lo, int hi, const juce::String& help)
    {
        return addNumber (key, "integer", lo, hi, help, [r] { return juce::var (r.get()); },
                          [=] (const juce::var& v) { r.set (checkedInt (v, key, lo, hi)); });
    }

    /** An integer that can only be one of `allowed`. */
    FieldList& addOneOf (const juce::String& key, Ref<int> r, std::vector<int> allowed, const juce::String& help)
    {
        juce::Array<juce::var> values;
        juce::StringArray text;
        for (int a : allowed) { values.add (a); text.add (juce::String (a)); }
        auto schema = Obj().add ("type", "integer").add ("enum", values).add ("description", help);
        return add ({ key, help, schema, [r] { return juce::var (r.get()); },
                      [=] (const juce::var& v)
                      {
                          const int x = asInt (v, key);
                          if (std::find (allowed.begin(), allowed.end(), x) == allowed.end())
                              fail (key + ": must be one of " + text.joinIntoString (", ") + " (got " + juce::String (x) + ")");
                          r.set (x);
                      } });
    }

    FieldList& addFloat (const juce::String& key, Ref<float> r, double lo, double hi, const juce::String& help)
    {
        return addNumber (key, "number", lo, hi, help, [r] { return juce::var (std::round ((double) r.get() * 10000.0) / 10000.0); },
                          [=] (const juce::var& v)
                          {
                              const double x = asNumber (v, key);
                              if (x < lo - 1.0e-9 || x > hi + 1.0e-9)
                                  fail (key + ": must be between " + juce::String (lo) + " and " + juce::String (hi) + " (got " + juce::String (x) + ")");
                              r.set ((float) x);
                          });
    }

    FieldList& addDouble (const juce::String& key, Ref<double> r, double lo, double hi, const juce::String& help)
    {
        return addNumber (key, "number", lo, hi, help, [r] { return juce::var (r.get()); },
                          [=] (const juce::var& v)
                          {
                              const double x = asNumber (v, key);
                              if (x < lo - 1.0e-9 || x > hi + 1.0e-9)
                                  fail (key + ": must be between " + juce::String (lo) + " and " + juce::String (hi) + " (got " + juce::String (x) + ")");
                              r.set (x);
                          });
    }

    FieldList& addBool (const juce::String& key, Ref<bool> r, const juce::String& help)
    {
        return add ({ key, help, Obj().add ("type", "boolean").add ("description", help),
                      [r] { return juce::var (r.get()); }, [=] (const juce::var& v) { r.set (asBool (v, key)); } });
    }

    /** One of a list of names. Read as the name, written as the name or its number. */
    FieldList& addChoice (const juce::String& key, Ref<int> r, const juce::StringArray& names, const juce::String& help)
    {
        auto schema = Obj().add ("type", "string").add ("enum", arrayOf (names))
                           .add ("description", help + " (a name, or its number 0-" + juce::String (names.size() - 1) + ")");
        return add ({ key, help, schema,
                      [r, names] { return juce::var (names[juce::jlimit (0, names.size() - 1, r.get())]); },
                      [=] (const juce::var& v) { r.set (asChoice (v, names, key)); } });
    }

    /** A MIDI note: 0-127 or a name such as "C3". Read as a number. */
    FieldList& addNote (const juce::String& key, Ref<int> r, const juce::String& help)
    {
        auto schema = Obj().add ("type", juce::Array<juce::var> { "integer", "string" })
                           .add ("description", help + " (0-127 or a name like C3; middle C = C3 = 60)");
        return add ({ key, help, schema, [r] { return juce::var (r.get()); },
                      [=] (const juce::var& v) { r.set (parseNote (v, key)); } });
    }

    FieldList& addText (const juce::String& key, Ref<juce::String> r, const juce::String& help)
    {
        return add ({ key, help, Obj().add ("type", "string").add ("description", help),
                      [r] { return juce::var (r.get()); }, [=] (const juce::var& v) { r.set (v.toString()); } });
    }

    /** A value shown but not changeable (live status). */
    FieldList& addReadOnly (const juce::String& key, std::function<juce::var()> get, const juce::String& type, const juce::String& help)
    {
        Field f { key, help, Obj().add ("type", type).add ("description", help + " (read only)"), std::move (get), {}, true };
        return add (std::move (f));
    }

    /** Anything else: you give the schema, the reader and the writer. */
    FieldList& addCustom (const juce::String& key, const juce::var& schema, std::function<juce::var()> get,
                          std::function<void (const juce::var&)> set, const juce::String& help = {})
    {
        return add ({ key, help, schema, std::move (get), std::move (set) });
    }

    FieldList& add (Field f) { fields.push_back (std::move (f)); return *this; }

    /** Every field's current value. */
    juce::var toVar() const
    {
        Obj o;
        for (auto& f : fields)
            o.add (f.key, f.get());
        return o;
    }

    /** Sets the fields named in `patch`. Unknown names are an error (the message lists the valid ones).
        Names in `handledElsewhere` are skipped: the caller deals with them. */
    void apply (const juce::var& patch, const juce::StringArray& handledElsewhere = {}) const
    {
        if (! patch.isObject())
            fail ("Expected an object of settings, e.g. {\"name\": value}");

        forEachKey (patch, [&] (const juce::String& key, const juce::var& value)
        {
            if (handledElsewhere.contains (key))
                return;
            for (auto& f : fields)
            {
                if (f.key != key) continue;
                if (f.readOnly)
                {
                    // Writing back what was just read is fine; trying to change it is not.
                    if (juce::JSON::toString (f.get(), true) != juce::JSON::toString (value, true))
                        fail (key + " is read only (it shows the current state and cannot be set)");
                    return;
                }
                f.set (value);
                return;
            }
            fail ("Unknown setting \"" + key + "\". Valid settings: " + keys().joinIntoString (", "));
        });
    }

    juce::StringArray keys() const
    {
        juce::StringArray k;
        for (auto& f : fields) k.add (f.key);
        return k;
    }

    /** JSON schema "properties" for these fields. */
    juce::var schema() const
    {
        Obj o;
        for (auto& f : fields)
            o.add (f.key, f.schema);
        return o;
    }

    std::vector<Field> fields;

private:
    static int checkedInt (const juce::var& v, const juce::String& key, int lo, int hi)
    {
        const int x = asInt (v, key);
        if (x < lo || x > hi)
            fail (key + ": must be between " + juce::String (lo) + " and " + juce::String (hi) + " (got " + juce::String (x) + ")");
        return x;
    }

    FieldList& addNumber (const juce::String& key, const char* type, double lo, double hi, const juce::String& help,
                          std::function<juce::var()> get, std::function<void (const juce::var&)> set)
    {
        auto schema = Obj().add ("type", type).add ("minimum", lo).add ("maximum", hi).add ("description", help);
        return add ({ key, help, schema, std::move (get), std::move (set) });
    }
};

/** Something a device can do to a pattern (clear, shift, randomize ...). */
struct Action
{
    juce::String name, help;
    juce::var args;                                       // JSON schema "properties" of its arguments (may be empty)
    std::function<void (int pattern, const juce::var& args)> run;
};

/** A JSON-schema "object" from a "properties" object. */
inline juce::var objectSchema (const juce::var& properties, const juce::StringArray& required = {})
{
    Obj o;
    o.add ("type", "object").add ("properties", properties.isObject() ? properties : Obj().var());
    if (! required.isEmpty())
        o.add ("required", arrayOf (required));
    return o;
}
} // namespace sp::control
