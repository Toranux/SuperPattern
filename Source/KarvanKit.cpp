#include "KarvanKit.h"

namespace sp::karvan
{
namespace
{
/** The words of a sample name, lower case, without numbers: "tombak_tom1" -> tombak, tom. */
juce::StringArray wordsOf (const juce::String& name)
{
    juce::StringArray words;
    juce::String word;
    auto flush = [&] { if (word.isNotEmpty()) words.add (word.toLowerCase()); word.clear(); };
    for (auto c : name)
    {
        if (juce::CharacterFunctions::isLetter (c)) word << juce::String::charToString (c);
        else flush();
    }
    flush();
    return words;
}

/** Other names for each sound, in the languages and habits of sample libraries. */
const char* kSynonyms[kArticulations] = {
    "dum doum dom tom bass low center centre ge gay dagga thom kick deep",
    "tek tik tak bak edge high na ta tilli thili rim click",
    "ka ke left soft",
    "slap sak eshare eshareh taq pa",
    "pop peleng pleng pelang plang snap tin finger open",
    "shake shaker jingle jingles ring rings zang tamb",
    "riz roll rolls trem tremolo rrr",
    "rip flam drag",
    "", "", "" };

int soundOf (int instrument, const juce::StringArray& words)
{
    // The instrument's own names first (Tom, Bak, Bak (left), Peleng ...): the one with the most
    // words, all of them in the sample name, so "bak left" is Bak (left) and not Bak.
    int best = -1, bestWords = 0;
    for (int a = 0; a < kArticulations; ++a)
    {
        auto own = wordsOf (soundName (instrument, a));
        own.removeString ("sample");
        bool all = ! own.isEmpty();
        for (auto& w : own) all = all && words.contains (w);
        if (all && own.size() > bestWords) { best = a; bestWords = own.size(); }
    }
    if (best >= 0) return best;
    for (int a = 0; a < kArticulations; ++a)
        for (auto& w : juce::StringArray::fromTokens (kSynonyms[a], " ", {}))
            if (words.contains (w) && soundName (instrument, a).isNotEmpty())
                return a;
    return -1;
}

/** True if a sample's name starts with another instrument ("Daf Tom 1" in a kit of several instruments). */
bool isOtherInstrument (int instrument, const juce::StringArray& words)
{
    const int named = words.isEmpty() ? -1 : findInstrument (words[0]);
    return named >= 0 && named != instrument;
}

int noteFrom (const juce::var& v, int fallback)
{
    return v.isInt() || v.isInt64() || v.isDouble() ? (int) v : fallback;
}

/** MPC 3 track (.xty keygroups, .xtd drum kit): data.program.drum.instruments[] with lowNote and layers
    with a sampleName; in a drum kit instrument i is pad i and padNoteMap.noteForPad gives its note. */
std::vector<KitSample> fromTrackJson (const juce::var& json)
{
    std::vector<KitSample> out;
    const auto program = json["data"]["program"];
    const auto instruments = program["drum"]["instruments"];
    if (! instruments.isArray()) return out;
    const bool drum = (int) program["type"] == 0;
    const auto padNotes = program["padNoteMap"]["noteForPad"];
    for (int i = 0; i < instruments.size(); ++i)
    {
        const auto in = instruments[i];
        juce::String sample;
        const auto layers = in["layersv"];
        for (int l = 0; layers.isArray() && l < layers.size() && sample.isEmpty(); ++l)
            sample = layers[l]["sampleName"].toString();
        if (sample.isEmpty()) continue;
        int note = noteFrom (in["lowNote"], -1);
        if (drum)
        {
            const auto byIndex = padNotes.isArray() ? padNotes[i] : padNotes.getProperty (juce::Identifier ("value" + juce::String (i)), juce::var());
            note = noteFrom (byIndex, note);
        }
        if (note >= 0 && note <= 127)
            out.push_back ({ sample, note });
    }
    return out;
}

/** MPC 2 program (.xpm): <Instrument number> with <LowNote> and <Layer><SampleName>; drum programs map pads in <PadNoteMap>. */
std::vector<KitSample> fromProgramXml (const juce::XmlElement& root)
{
    std::vector<KitSample> out;
    auto* program = root.getChildByName ("Program");
    if (program == nullptr) program = root.hasTagName ("Program") ? const_cast<juce::XmlElement*> (&root) : nullptr;
    if (program == nullptr) return out;
    const bool drum = program->getStringAttribute ("type").equalsIgnoreCase ("Drum");

    std::map<int, int> padNotes;
    if (auto* map = program->getChildByName ("PadNoteMap"))
        for (auto* pad : map->getChildWithTagNameIterator ("PadNote"))
            padNotes[pad->getIntAttribute ("number")] = pad->getChildElementAllSubText ("Note", {}).getIntValue();

    if (auto* instruments = program->getChildByName ("Instruments"))
        for (auto* in : instruments->getChildWithTagNameIterator ("Instrument"))
        {
            juce::String sample;
            if (auto* layers = in->getChildByName ("Layers"))
                for (auto* layer : layers->getChildWithTagNameIterator ("Layer"))
                    if (sample.isEmpty())
                        sample = layer->getChildElementAllSubText ("SampleName", {}).trim();
            if (sample.isEmpty()) continue;
            const int number = in->getIntAttribute ("number");
            int note = in->getChildElementAllSubText ("LowNote", "-1").getIntValue();
            if (drum)
            {
                const auto it = padNotes.find (number);
                note = it != padNotes.end() ? it->second : 35 + number;
            }
            if (note >= 0 && note <= 127)
                out.push_back ({ sample, note });
        }
    return out;
}
} // namespace

//==============================================================================
std::vector<KitSample> parseMpcProgram (const juce::String& text, juce::String& error)
{
    error.clear();
    const auto trimmed = text.trimStart();
    if (trimmed.startsWith ("<"))
    {
        if (auto xml = juce::parseXML (text))
        {
            auto samples = fromProgramXml (*xml);
            if (samples.empty()) error = "The program has no samples on its pads or keys.";
            return samples;
        }
        error = "This is not an MPC program (the XML can't be read).";
        return {};
    }
    // A track file starts with a few header lines; the JSON follows.
    const int start = text.indexOfChar ('{'), end = text.lastIndexOfChar ('}');
    if (start < 0 || end <= start)
    {
        error = "This is not an MPC program.";
        return {};
    }
    auto samples = fromTrackJson (juce::JSON::parse (text.substring (start, end + 1)));
    if (samples.empty()) error = "The program has no samples on its pads or keys.";
    return samples;
}

std::vector<KitSample> readMpcProgram (const juce::File& file, juce::String& error)
{
    juce::MemoryBlock data;
    if (! file.loadFileAsData (data) || data.getSize() < 4)
    {
        error = "Can't read " + file.getFileName();
        return {};
    }
    // An .xty is gzip-compressed (it starts with 1f 8b).
    const auto* bytes = static_cast<const juce::uint8*> (data.getData());
    if (bytes[0] == 0x1f && bytes[1] == 0x8b)
    {
        juce::MemoryInputStream raw (data, false);
        juce::GZIPDecompressorInputStream unzip (&raw, false, juce::GZIPDecompressorInputStream::gzipFormat);
        juce::MemoryOutputStream text;
        text.writeFromInputStream (unzip, 64 * 1024 * 1024);
        return parseMpcProgram (text.toString(), error);
    }
    return parseMpcProgram (data.toString(), error);
}

KitMatch matchSamples (int instrument, const std::vector<KitSample>& samples)
{
    KitMatch m;
    for (auto& s : samples)
    {
        const auto words = wordsOf (s.name);
        const int a = isOtherInstrument (instrument, words) ? -1 : soundOf (instrument, words);
        if (a < 0)
        {
            m.unmatched.push_back (s);
            continue;
        }
        auto& notes = m.notes[(size_t) a];
        if ((int) notes.size() < kAlternates && std::find (notes.begin(), notes.end(), s.note) == notes.end())
            notes.push_back (s.note);
        ++m.matched;
    }
    // A missing bak (left) plays the bak.
    if (m.notes[2].empty() && ! m.notes[1].empty() && soundName (instrument, 2).isNotEmpty())
        m.notes[2] = m.notes[1];
    return m;
}

KitNotes generalMidiKit()
{
    KitNotes k {};
    for (int i = 0; i < 64; ++i)
        for (int a = 0; a < kArticulations; ++a)
            for (int x = 0; x < kAlternates; ++x)
                k[(size_t) i][(size_t) a][(size_t) x] = (x == 0 && i < kNumInstruments) ? defaultNote (i, a) : -1;
    return k;
}

juce::var kitToJson (const KitNotes& kit, const juce::String& name)
{
    // The whole kit: every instrument with a note; the others are silent when it is loaded.
    auto* instruments = new juce::DynamicObject();
    for (int i = 0; i < kNumInstruments; ++i)
    {
        bool any = false;
        for (auto& sound : kit[(size_t) i])
            for (int x : sound) any = any || x >= 0;
        if (! any) continue;
        auto* sounds = new juce::DynamicObject();
        for (int a = 0; a < kArticulations; ++a)
        {
            if (soundName (i, a).isEmpty()) continue;
            juce::Array<juce::var> notes;
            for (int x : kit[(size_t) i][(size_t) a]) if (x >= 0) notes.add (control::noteName (x));
            sounds->setProperty (kArticulationIds[a], notes);
        }
        instruments->setProperty (kInstruments[i].id, juce::var (sounds));
    }
    auto* root = new juce::DynamicObject();
    root->setProperty ("format", "karvankit");
    root->setProperty ("version", 1);
    root->setProperty ("name", name);
    root->setProperty ("others", "silent");
    root->setProperty ("instruments", juce::var (instruments));
    return juce::var (root);
}

bool kitFromJson (const juce::var& json, KitNotes& kit, juce::String& error)
{
    if (json["format"].toString() != "karvankit" || ! json["instruments"].isObject())
    {
        error = "This is not a Karvan kit file.";
        return false;
    }
    // "others": "silent" (a whole kit, e.g. the pads of one sampler program): what it doesn't name plays nothing.
    // Without it the instruments it doesn't name keep their notes.
    if (json["others"].toString() == "silent")
        for (auto& instrument : kit)
            for (auto& sound : instrument) sound.fill (-1);
    for (auto& entry : json["instruments"].getDynamicObject()->getProperties())
    {
        const int i = findInstrument (entry.name.toString());
        if (i < 0 || ! entry.value.isObject()) continue;
        for (auto& sound : entry.value.getDynamicObject()->getProperties())
        {
            int a = -1;
            for (int x = 0; x < kArticulations; ++x)
                if (sound.name.toString().equalsIgnoreCase (kArticulationIds[x])) a = x;
            if (a < 0) continue;
            auto& slot = kit[(size_t) i][(size_t) a];
            slot.fill (-1);
            const auto list = sound.value.isArray() ? sound.value : juce::var (juce::Array<juce::var> { sound.value });
            for (int x = 0, k = 0; x < list.size() && k < kAlternates; ++x)
            {
                try { slot[(size_t) k++] = control::parseNote (list[x], "note"); }
                catch (const control::ApiError&) {}
            }
        }
    }
    return true;
}
} // namespace sp::karvan
