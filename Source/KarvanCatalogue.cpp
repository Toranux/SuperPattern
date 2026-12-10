// The Karvan catalogue: the percussion instruments of Karvan Drum, and the regions (with the rules
// of each tradition) and styles (rhythmic cycles) both Karvan devices share. Ids are stored in projects: never change them.
//
// Cycles are written one letter per step: D dum (low / centre), T tek (high / edge), K ka (other hand),
// S slap, P pop / open tone (peleng, tin), J shake, B dum + tek (dha), H dum + pop (dhin), R roll,
// - roll goes on, . rest. A small letter is a ghost note. Where sources disagree, the common teaching
// version is used.
#include "KarvanDrum.h"

namespace sp::karvan
{
namespace
{
enum { Drum = 0, Bass, Frame, Metal, Hands };
enum { Persian = 0, Arabic, Khaliji, Maghreb, Turkish, Balkan, Greek, Caucasus, Central, Indian, Modern };

// General MIDI percussion notes a part uses when its instrument doesn't name its own.
const int kRoleNotes[kParts][kArticulations] = {
    // The recorded roll, flam and extra sounds (-1) only play when a kit gives them a note.
    { 64, 63, 62, 60, 61, 54, -1, -1, -1, -1, -1 },    // drum: low conga, open / muted high conga, high / low bongo, tambourine
    { 36, 37, 37, 38, 40, 54, -1, -1, -1, -1, -1 },    // bass drum: kick, side stick, snare
    { 45, 50, 48, 47, 43, 54, -1, -1, -1, -1, -1 },    // frame drum: toms, tambourine
    { 55, 81, 80, 52, 53, 82, -1, -1, -1, -1, -1 },    // metal: splash, open / muted triangle, china, ride bell, shaker
    { 39, 39, 39, 75, 76, 70, -1, -1, -1, -1, -1 },    // hands: clap, claves, wood block, maracas
};
} // namespace

//==============================================================================
const Instrument kInstruments[] = {
    // Hand drums (goblet drums, tabla, small double drums)
    { "tombak",      "Tombak (Zarb)",   Drum, "Persia",              { "Tom", "Bak", "Bak (left)", "Eshare", "Peleng", "", "Riz", "Rip", "Taragh", "Rat", "Khert" }, 0, {} },
    { "darbuka",     "Darbuka",         Drum, "Egypt, Arab world",   { "Dum", "Tek", "Ka", "Slap", "Pop", "" }, 0, {} },
    { "darbuka-tr",  "Turkish darbuka", Drum, "Turkey, Balkans",     { "Dum", "Tek", "Ka", "Slap", "Split", "" }, 0, {} },
    { "zerbaghali",  "Zerbaghali",      Drum, "Afghanistan",         { "Dum", "Tek", "Ka", "Slap", "Snap", "" }, 0, {} },
    { "doholak",     "Doholak",         Drum, "South Persia (Hormozgan)", { "Dum", "Tek", "Ka", "Slap", "Rim", "" }, 0, {} },
    { "naqqareh",    "Naqqareh",        Drum, "Persia, Afghanistan, North India", { "Low kettle", "High kettle", "High (left)", "Rim", "", "" }, 0, {} },
    { "mirwas",      "Mirwas",          Drum, "Persian Gulf",        { "Dum", "Tek", "Ka", "Slap", "", "" }, 0, {} },
    { "kudum",       "Kudum",           Drum, "Ottoman classical",   { "Dum", "Tek", "Ka", "", "", "" }, 0, {} },
    { "tabla",       "Tabla",           Drum, "North India, Pakistan", { "Ge", "Na", "Ke", "Te", "Tin", "" }, 0, {} },
    { "dholak",      "Dholak",          Drum, "India, Pakistan",     { "Ge", "Na", "Ka", "Te", "Tin", "" }, 0, {} },
    { "mridangam",   "Mridangam",       Drum, "South India",         { "Thom", "Nam", "Tha", "Chapu", "Dhin", "" }, 0, {} },

    // Bass drums (two heads, mallet and stick)
    { "dohol",       "Dohol",           Bass, "Persia, Kurdistan, Lorestan, Afghanistan", { "Dum (mallet)", "Tek (stick)", "Ka (stick)", "Rim", "", "" }, 0, {} },
    { "dammam",      "Dammam",          Bass, "Bushehr",             { "Dum", "Tek", "Ka", "Rim", "", "" }, 0, {} },
    { "davul",       "Davul",           Bass, "Turkey",              { "Dum (tokmak)", "Tek (cubuk)", "Ka", "Rim", "", "" }, 0, {} },
    { "tapan",       "Tapan (Tupan)",   Bass, "Bulgaria, Macedonia, Serbia, Albania", { "Dum (mallet)", "Tek (switch)", "Ka", "Rim", "", "" }, 0, {} },
    { "daouli",      "Daouli",          Bass, "Greece",              { "Dum", "Tek", "Ka", "Rim", "", "" }, 0, {} },
    { "tabl",        "Tabl",            Bass, "Levant, Gulf",        { "Dum", "Tek", "Ka", "Rim", "", "" }, 0, {} },
    { "tabl-baladi", "Tabl baladi",     Bass, "Egypt",               { "Dum", "Tek", "Ka", "Rim", "", "" }, 0, {} },
    { "tbal",        "Tbal",            Bass, "Morocco",             { "Dum", "Tek", "Ka", "Rim", "", "" }, 0, {} },
    { "nagara",      "Nagara (Doli)",   Bass, "Caucasus",            { "Dum", "Tek", "Ka", "Rim", "", "" }, 0, {} },
    { "dhol",        "Dhol",            Bass, "Punjab",              { "Dagga", "Tilli", "Tilli (soft)", "Rim", "", "" }, 0, {} },

    // Frame drums
    { "daf",         "Daf",             Frame, "Kurdistan, Persia",  { "Tom", "Bak", "Bak (left)", "Slap", "Snap", "Rings" }, 1, {} },
    { "dayereh",     "Dayereh",         Frame, "Persia",             { "Dum", "Tek", "Ka", "Slap", "Snap", "Jingles" }, 1, {} },
    { "riq",         "Riq",             Frame, "Egypt, Levant",      { "Dum", "Tek", "Ka", "Slap", "Pop", "Jingles" }, 1, {} },
    { "mazhar",      "Mazhar",          Frame, "Egypt",              { "Dum", "Tek", "Ka", "", "", "Jingles" }, 1, {} },
    { "def",         "Def",             Frame, "Turkey",             { "Dum", "Tek", "Ka", "Slap", "", "Jingles" }, 1, {} },
    { "bendir",      "Bendir",          Frame, "Maghreb, Turkey",    { "Dum", "Tek", "Ka", "Slap", "", "Snare buzz" }, 0, {} },
    { "tar",         "Tar (frame drum)", Frame, "Gulf, Arab world",  { "Dum", "Tek", "Ka", "Slap", "", "" }, 0, {} },
    { "ghaval",      "Ghaval",          Frame, "Azerbaijan",         { "Dum", "Tek", "Ka", "Slap", "", "Rings" }, 1, {} },
    { "doira",       "Doira",           Frame, "Uzbekistan, Tajikistan", { "Dum", "Tek", "Ka", "Slap", "Snap", "Rings" }, 1, {} },
    { "dap",         "Dap",             Frame, "Uyghur",             { "Dum", "Tek", "Ka", "Slap", "", "Rings" }, 1, {} },
    { "kanjira",     "Kanjira",         Frame, "South India",        { "Dum", "Tek", "Ka", "Slap", "", "Jingle" }, 0, {} },
    { "ghatam",      "Ghatam",          Frame, "South India",        { "Gumki", "Ta", "Ka", "Slap", "Pop", "" }, 0, {} },

    // Metal
    { "senj",        "Senj (cymbals)",  Metal, "Persia, Bushehr",    { "Open", "Closed", "Ghost", "Crash", "", "" }, 2, {} },
    { "zang",        "Zang (bells)",    Metal, "Persia",             { "Ring", "Tap", "Ghost", "Clash", "", "Shake" }, 0, {} },
    { "zil",         "Zil",             Metal, "Turkey",             { "Ring", "Tap", "Ghost", "Clash", "", "" }, 1, {} },
    { "sagat",       "Sagat",           Metal, "Egypt",              { "Ring", "Tap", "Ghost", "Clash", "", "" }, 1, {} },
    { "qraqeb",      "Qraqeb",          Metal, "Morocco (Gnawa)",    { "Open", "Closed", "Ghost", "", "", "" }, 1, {} },
    { "manjira",     "Manjira",         Metal, "India",              { "Chhing", "Chik", "Ghost", "", "", "" }, 2, {} },
    { "chimta",      "Chimta",          Metal, "Punjab",             { "Clash", "Tap", "Ghost", "", "", "Jingles" }, 3, {} },

    // Hands
    { "claps",       "Claps",           Hands, "Everywhere",         { "Clap", "Clap (2nd group)", "Soft clap", "", "", "" }, 0, {} },
    { "beshkan",     "Beshkan (snaps)", Hands, "Persia",             { "Snap", "Snap", "Soft snap", "", "", "" }, 1, { 75, 75, 75, 0, 0, 0 } },
    { "ghashoghak",  "Ghashoghak (spoons)", Hands, "Persia",         { "Click", "Click", "Soft", "", "", "Rattle" }, 2, { 76, 77, 77, 0, 0, 70 } },
    { "kasik",       "Kasik (spoons)",  Hands, "Turkey, Greece",     { "Click", "Click", "Soft", "", "", "Rattle" }, 2, { 76, 77, 77, 0, 0, 70 } },
    { "khartal",     "Khartal",         Hands, "Rajasthan, Gujarat", { "Clack", "Clack", "Soft", "", "", "Rattle" }, 2, { 75, 76, 76, 0, 0, 70 } },
    { "dandiya",     "Dandiya sticks",  Hands, "Gujarat",            { "Clack", "Clack", "Soft", "", "", "" }, 2, { 75, 76, 76, 0, 0, 0 } },
};
const int kNumInstruments = (int) (sizeof (kInstruments) / sizeof (kInstruments[0]));

int findInstrument (const juce::String& id)
{
    for (int i = 0; i < kNumInstruments; ++i)
        if (id.equalsIgnoreCase (kInstruments[i].id) || id.equalsIgnoreCase (kInstruments[i].name))
            return i;
    return -1;
}

int defaultNote (int instrument, int articulation)
{
    if (instrument < 0 || instrument >= kNumInstruments) return -1;
    articulation = juce::jlimit (0, kArticulations - 1, articulation);
    const auto& in = kInstruments[instrument];
    if (soundName (instrument, articulation).isEmpty()) return -1;
    return in.gm[articulation] > 0 ? in.gm[articulation] : kRoleNotes[in.role][articulation];
}

juce::String soundName (int instrument, int articulation)
{
    if (instrument < 0 || instrument >= kNumInstruments || articulation < 0 || articulation >= kArticulations) return {};
    const char* name = kInstruments[instrument].sounds[articulation];
    if (name != nullptr && name[0] != 0) return name;
    if (articulation == kRoll) return "Roll (sample)";
    if (articulation == kFlam) return "Flam (sample)";
    return {};
}

//==============================================================================
const Region kRegions[] = {
    { "persian", "Persian",
      { "Classical", "Tehrani & Pop", "Bandari & South", "Kurdish", "Lori & Bakhtiari", "Khorasan & East", "North", "Sufi & Zurkhaneh" },
      { 1, 0.55f, 0.15f, 0.5f, 0.1f, 1, 0.35f, false },
      "Tombak (zarb) leads with tom, bak and the snapped peleng; the daf and dayereh follow the cycle with their rings. "
      "Ornaments are light finger strokes and pelengs; phrases end in a riz (a fast roll). Regional music adds dohol, "
      "doholak, senj, claps and snaps (beshkan)." },
    { "arabic", "Arabic",
      { "Egyptian", "Classical (Tarab)", "Levant & Iraq" },
      { 0, 0.7f, 0.5f, 0.2f, 0.3f, 0, 0.2f, false },
      "Each iqa is a fixed pattern of dum and tek that never moves. The darbuka fills the space between with tek-ka "
      "(right and left hand in turn) and a ka just before a dum; the riq shimmers, sagat gallop. Fills are tek-ka streams." },
    { "khaliji", "Khaliji (Gulf)",
      { "Gulf" },
      { 0, 0.45f, 0.35f, 0.15f, 0.2f, 0, 0.25f, true },
      "The 3-3-2 swing of the Persian Gulf: tabl and frame drums with two groups of claps that interlock. Laid back, swung." },
    { "maghreb", "Maghreb",
      { "Morocco", "Algeria, Tunisia, Libya" },
      { 0, 0.55f, 0.35f, 0.2f, 0.25f, 0, 0.3f, false },
      "North Africa: bendir and darbuka, the tbal of trance music, and the iron qraqeb in long-short triplets." },
    { "turkish", "Turkish",
      { "Classical usul", "Folk (Halk)", "Roman" },
      { 0, 0.65f, 0.4f, 0.25f, 0.3f, 0, 0.6f, false },
      "Usul: a cycle of dum and tek, often aksak (limping, with a long beat of 3). Ornamented with tek-ka (velveleli); "
      "the davul's thin stick fills the off-beats, zils gallop." },
    { "balkan", "Balkan",
      { "Bulgarian & Macedonian", "Roma & Serbian", "Romanian & Albanian" },
      { 0, 0.6f, 0.3f, 0.3f, 0.2f, 3, 0.85f, false },
      "Odd meters built from beats of 2 and 3 (7/16, 11/16, 15/16). The tapan's mallet marks each beat, the switch "
      "runs on every off-beat; the darbuka plays tek-ka on top. Fills hammer the beats and roll." },
    { "greek", "Greek",
      { "Mainland & Islands", "Rebetiko", "Crete & Pontus" },
      { 0, 0.5f, 0.3f, 0.2f, 0.2f, 3, 0.6f, false },
      "Daouli, toumbeleki and spoons: 7/8 kalamatianos, 9/8 karsilamas and the slow zeibekiko." },
    { "caucasus", "Caucasus",
      { "Azerbaijan", "Armenia & Georgia", "North Caucasus" },
      { 0, 0.6f, 0.25f, 0.35f, 0.15f, 3, 0.7f, false },
      "Nagara (doli) and ghaval: fast 6/8 dances with rolls and hammered fills." },
    { "central", "Central Asia",
      { "Afghanistan", "Uzbek & Tajik", "Uyghur" },
      { 1, 0.5f, 0.2f, 0.4f, 0.15f, 1, 0.4f, false },
      "Afghanistan, Uzbekistan, Tajikistan and the Uyghurs: zerbaghali, dohol, doira and dap. Close to the Persian way of playing: finger ornaments and rolls." },
    { "indian", "Indian",
      { "Hindustani tala", "Folk & Bhangra", "Devotional", "Carnatic" },
      { 2, 0.6f, 0.0f, 0.1f, 0.0f, 2, 0.3f, false },
      "A tala is a cycle of bols (dha, dhin, na, tin ...) that stays as it is: the theka. Variations add te-ka between "
      "the bols; a fill is a tihai, a phrase played three times that lands on sam, the first beat." },
    { "modern", "Modern",
      { "Fusion" },
      { 0, 0.8f, 0.5f, 0.3f, 0.35f, 0, 0.3f, false },
      "Oriental percussion for pop and electronic music: busy, tight, half-time trap feels." },
};
const int kNumRegions = (int) (sizeof (kRegions) / sizeof (kRegions[0]));

//==============================================================================
const Style kStyles[] = {
    // ---- Persian: Classical
    { "fa-chaharmezrab", "Chaharmezrab", Persian, 0, "6/8", R16, "6+6", "D.T.T.D.T.T.", { "tombak", "", "daf", "", "" }, {}, 110, 170, 0.0f,
      "The fast virtuoso piece of the radif: tom on the beats, bak running in between" },
    { "fa-reng", "Reng", Persian, 0, "6/8", R16, "6+6", "D...T.D...T.", { "tombak", "", "daf", "zang", "" }, {}, 100, 140, 0.0f,
      "The dance piece that closes a classical suite" },
    { "fa-zarbi-24", "Zarbi 2/4", Persian, 0, "2/4", R16, "4+4", "D.TTD.T.", { "tombak", "", "daf", "", "" }, {}, 90, 130, 0.0f,
      "A plain classical 2/4 for tasnif and zarbi" },
    { "fa-pishdaramad", "Pish-daramad", Persian, 0, "4/4", R16, "4+4+4+4", "D...T.T.D...T...", { "tombak", "", "daf", "", "" }, {}, 60, 90, 0.0f,
      "The slow, stately overture of a dastgah" },
    { "fa-zarbi-78", "Zarbi 7/8", Persian, 0, "7/8 (3+2+2)", R16, "6+4+4", "D...T.D...T...", { "tombak", "", "daf", "", "" }, {}, 90, 140, 0.0f,
      "Classical 7/8, long beat first" },
    { "fa-zarbi-58", "Zarbi 5/8", Persian, 0, "5/8 (2+3)", R16, "4+6", "D.T.D...T.", { "tombak", "", "daf", "", "" }, {}, 90, 140, 0.0f,
      "Classical 5/8" },
    { "fa-tasnif-68", "Tasnif 6/8 (slow)", Persian, 0, "6/8", R16, "6+6", "D.....T...T.", { "tombak", "", "daf", "", "" }, {}, 60, 90, 0.0f,
      "A slow, singing 6/8 under a tasnif" },

    // ---- Persian: Tehrani & Pop
    { "fa-shesh-hasht", "Shesh-o-Hasht", Persian, 1, "6/8", R16, "6+6", "D...T.D...T.", { "tombak", "", "dayereh", "", "beshkan" }, {}, 100, 140, 0.0f,
      "The Tehrani 6/8 of parties and weddings: the 'six-eight' itself, with finger snaps" },
    { "fa-babakaram", "Baba Karam", Persian, 1, "6/8 (2 bars)", R16, "6+6+6+6", "D.....T...T.D...T...T...", { "tombak", "", "dayereh", "", "beshkan" }, {}, 80, 105, 0.05f,
      "The swaggering dance of the Tehran luti: slow, heavy, with a lilt" },
    { "fa-motrebi", "Motrebi 2/4", Persian, 1, "2/4", R16, "4+4", "D.TkD.T.", { "tombak", "", "dayereh", "zang", "claps" }, {}, 110, 150, 0.0f,
      "The happy 2/4 of the motreb street and theatre musicians (ruhozi)" },
    { "fa-pop-68", "Persian Pop 6/8", Persian, 1, "6/8", R16, "6+6", "D..kT.D..kT.", { "tombak", "", "dayereh", "", "claps" }, {}, 110, 140, 0.0f,
      "Los Angeles and Tehran pop in six-eight" },
    { "fa-pop-44", "Persian Pop 4/4", Persian, 1, "4/4", R16, "4+4+4+4", "D..T..T.D...T...", { "tombak", "", "dayereh", "", "claps" }, {}, 100, 128, 0.0f,
      "A 3-3-2 dance pop beat" },

    // ---- Persian: Bandari & South
    { "fa-bandari", "Bandari", Persian, 2, "6/8", R16, "6+6", "D.T.T.D.T.T.", { "doholak", "dohol", "", "senj", "claps" },
      { nullptr, "D.....D.....", nullptr, nullptr, "....D.....D." }, 120, 160, 0.0f,
      "The port music of Bandar Abbas: dohol on every dotted beat, doholak running, claps and senj" },
    { "fa-bandari-24", "Bandari 2/4", Persian, 2, "2/4", R16, "4+4", "D.TkD.Tk", { "doholak", "dohol", "", "senj", "claps" },
      { nullptr, "D...D...", nullptr, nullptr, "..D...D." }, 120, 150, 0.0f,
      "The fast, straight Bandari dance" },
    { "fa-leva", "Leva", Persian, 2, "12/8", R8T, "3+3+3+3", "D.tD.TD.tD.T", { "doholak", "dohol", "", "senj", "claps" },
      { nullptr, "D..D..D..D..", nullptr, nullptr, "..D..D..D..D" }, 90, 130, 0.0f,
      "The trance dance of the south coast, African roots, in triplets" },
    { "fa-bushehri", "Bushehri Dammam", Persian, 2, "4/4", R16, "4+4+4+4", "D...T.D.D...T.T.", { "", "dammam", "", "senj", "" }, {}, 70, 100, 0.0f,
      "The dammam and senj ensemble of Bushehr" },

    // ---- Persian: Kurdish
    { "ku-halparke", "Halparke (Garyan)", Persian, 3, "2/4", R16, "4+4", "D.TTD.T.", { "", "dohol", "daf", "", "" }, {}, 120, 160, 0.0f,
      "The Kurdish line dance with dohol and zurna" },
    { "ku-sepey", "Se Pey", Persian, 3, "3/4", R16, "4+4+4", "D...T...T...", { "", "dohol", "daf", "", "" }, {}, 90, 120, 0.0f,
      "The three-step Kurdish dance" },
    { "ku-chapi", "Chapi", Persian, 3, "2/4", R16, "4+4", "D..TD.T.", { "", "dohol", "daf", "", "claps" }, {}, 130, 170, 0.0f,
      "A fast Kurdish dance, clapping along" },
    { "ku-78", "Kurdish 7/8", Persian, 3, "7/8 (2+2+3)", R16, "4+4+6", "D...T...D...T.", { "", "dohol", "daf", "", "" }, {}, 110, 150, 0.0f,
      "The limping 7/8 of Kurdish songs" },
    { "ku-daf-zikr", "Daf Zikr", Persian, 3, "4/4", R16, "4+4+4+4", "D...T...D.D.T...", { "", "", "daf", "", "" }, {}, 90, 140, 0.0f,
      "Many dafs of the Qaderi dervishes, building up the zikr" },
    { "ku-daf-68", "Daf 6/8", Persian, 3, "6/8", R16, "6+6", "D...T.D.T.T.", { "", "", "daf", "", "" }, {}, 100, 140, 0.0f,
      "Kurdish daf in six-eight" },

    // ---- Persian: Lori & Bakhtiari
    { "lo-dastmal", "Dastmal-bazi", Persian, 4, "6/8", R16, "6+6", "D.T...D.T.T.", { "", "dohol", "dayereh", "", "" }, {}, 110, 150, 0.0f,
      "The handkerchief dance of Lorestan and the Bakhtiari" },
    { "lo-chub-bazi", "Chub-bazi", Persian, 4, "2/4", R16, "4+4", "D.TTD.TT", { "", "dohol", "", "", "" }, {}, 120, 160, 0.0f,
      "The Bakhtiari stick fight dance, dohol and sorna" },
    { "lo-sangin", "Sangin Sama", Persian, 4, "6/8", R16, "6+6", "D.....D...T.", { "", "dohol", "dayereh", "", "" }, {}, 70, 100, 0.0f,
      "The slow, heavy Lori dance" },
    { "lo-sehpa", "Se-pa", Persian, 4, "3/4", R16, "4+4+4", "D...T.T.T...", { "", "dohol", "dayereh", "", "" }, {}, 100, 130, 0.0f,
      "The Bakhtiari three-step" },

    // ---- Persian: Khorasan & East
    { "kh-kormanji", "Kormanji", Persian, 5, "6/8", R16, "6+6", "D..T.TD..T..", { "", "dohol", "dayereh", "", "" }, {}, 110, 150, 0.0f,
      "The dance music of the Kurds of North Khorasan" },
    { "kh-torbat", "Khorasani 7/8", Persian, 5, "7/8 (3+2+2)", R16, "6+4+4", "D.....T...D.T.", { "", "", "dayereh", "", "" }, {}, 100, 140, 0.0f,
      "The dotar music of Torbat-e Jam with a dayereh" },
    { "kh-baluchi", "Baluchi", Persian, 5, "6/8", R16, "6+6", "D..TD.D..TD.", { "doholak", "dohol", "", "", "claps" }, {}, 110, 150, 0.0f,
      "Baluchi dance with dohol and sorud" },

    // ---- Persian: North
    { "no-gilaki", "Gilaki", Persian, 6, "6/8", R16, "6+6", "D...T.D.T...", { "naqqareh", "", "dayereh", "", "" }, {}, 110, 150, 0.0f,
      "The dance of Gilan with naqqareh and sorna" },
    { "no-mazani", "Mazandarani", Persian, 6, "2/4", R16, "4+4", "D.T.DDT.", { "naqqareh", "", "dayereh", "", "" }, {}, 110, 150, 0.0f,
      "Tabari dance music of Mazandaran" },
    { "no-shomali", "Shomali Pop", Persian, 6, "6/8", R16, "6+6", "D..TT.D..TT.", { "tombak", "", "dayereh", "", "claps" }, {}, 110, 140, 0.0f,
      "Northern pop in six-eight" },
    { "no-turkmen", "Turkmen", Persian, 6, "2/4", R16, "4+4", "D.T.D.TT", { "", "", "dayereh", "", "" }, {}, 120, 160, 0.0f,
      "Turkmen dance of Golestan" },

    // ---- Persian: Sufi & Zurkhaneh
    { "su-zurkhaneh", "Zurkhaneh: Mil", Persian, 7, "6/8", R16, "6+6", "D.....T.T.T.", { "tombak", "", "", "zang", "" }, {}, 70, 100, 0.0f,
      "The morshed's big zarb and bell for the club swinging (mil-gardani) of the zurkhaneh" },
    { "su-charkh", "Zurkhaneh: Charkh", Persian, 7, "2/4", R16, "4+4", "D.TTD.TT", { "tombak", "", "", "zang", "" }, {}, 120, 170, 0.0f,
      "Fast, accelerating: the athletes spin (charkh)" },
    { "su-sama", "Sama' 6/8", Persian, 7, "6/8", R16, "6+6", "D..T.TD..T.T", { "", "", "daf", "", "" }, {}, 90, 130, 0.0f,
      "Sufi daf in six-eight" },

    // ---- Arabic: Egyptian
    { "ar-maqsum", "Maqsum", Arabic, 0, "4/4", R16, "4+4+4+4", "D.T...T.D...T...", { "darbuka", "", "riq", "sagat", "" }, {}, 90, 130, 0.0f,
      "The most common Arabic rhythm: dum tek - tek dum - tek -" },
    { "ar-baladi", "Baladi", Arabic, 0, "4/4", R16, "4+4+4+4", "D.D...T.D...T...", { "darbuka", "", "riq", "sagat", "" }, {}, 90, 130, 0.0f,
      "Masmoudi saghir: maqsum with two dums, the earthy one" },
    { "ar-saidi", "Saidi", Arabic, 0, "4/4", R16, "4+4+4+4", "D.T...D.D...T...", { "darbuka", "tabl-baladi", "riq", "", "" }, {}, 100, 140, 0.0f,
      "Upper Egypt, the stick dance (tahtib): dum tek - dum dum - tek -" },
    { "ar-malfuf", "Malfuf", Arabic, 0, "2/4", R16, "3+3+2", "D..T..T.", { "darbuka", "", "riq", "sagat", "" }, {}, 110, 160, 0.0f,
      "Fast 3-3-2 for entrances and exits" },
    { "ar-ayyub", "Ayyub", Arabic, 0, "2/4", R16, "4+4", "D..KD.T.", { "darbuka", "", "riq", "", "" }, {}, 90, 140, 0.0f,
      "The trance (zar) rhythm: dum-ka dum tek" },
    { "ar-fallahi", "Fallahi", Arabic, 0, "2/4", R16, "4+4", "D.tkD.T.", { "darbuka", "", "riq", "sagat", "" }, {}, 120, 160, 0.0f,
      "The fast peasant rhythm: maqsum folded into 2/4" },
    { "ar-zaffa", "Zaffa", Arabic, 0, "4/4", R16, "4+4+4+4", "D.tkT.T.D.T.T...", { "darbuka", "tabl", "mazhar", "sagat", "" }, {}, 80, 110, 0.0f,
      "The wedding procession" },
    { "ar-karachi", "Karachi", Arabic, 0, "2/4", R16, "3+3+2", "T..D..T.", { "darbuka", "", "riq", "", "" }, {}, 100, 140, 0.0f,
      "Starts with a tek: a light rhythm for songs" },
    { "ar-wahda", "Wahda", Arabic, 0, "4/4", R16, "4+4+4+4", "D.....T.....T...", { "darbuka", "", "riq", "", "" }, {}, 70, 100, 0.0f,
      "Sparse 4/4 for slow, sung pieces" },

    // ---- Arabic: Classical
    { "ar-masmoudi-kabir", "Masmoudi Kabir", Arabic, 1, "8/4", R8, "2+2+2+2+2+2+2+2", "D.D...T.D...T...", { "darbuka", "", "riq", "", "" }, {}, 80, 120, 0.0f,
      "The great masmoudi of the tarab repertoire, eight slow beats" },
    { "ar-samai-thaqil", "Sama'i Thaqil", Arabic, 1, "10/8", R16, "6+4+4+6", "D.......T...D.D.T...", { "darbuka", "", "riq", "", "" }, {}, 70, 110, 0.0f,
      "The rhythm of the instrumental sama'i (3+2+2+3)" },
    { "ar-samai-darij", "Sama'i Darij", Arabic, 1, "3/4", R16, "4+4+4", "D...T.k.T...", { "darbuka", "", "riq", "", "" }, {}, 90, 130, 0.0f,
      "A flowing 3/4" },
    { "ar-dawr-hindi", "Dawr Hindi", Arabic, 1, "7/8 (3+2+2)", R16, "6+4+4", "D...T.D...T...", { "darbuka", "", "riq", "", "" }, {}, 90, 130, 0.0f,
      "The 'Indian cycle', used in muwashshahat" },
    { "ar-jurjina", "Jurjina", Arabic, 1, "10/16 (3+2+2+3)", R16, "3+2+2+3", "D..T.D.T..", { "darbuka", "", "riq", "", "" }, {}, 70, 100, 0.0f,
      "Iraqi and Syrian 10/16" },
    { "ar-nawakht", "Nawakht", Arabic, 1, "7/8 (2+2+3)", R16, "4+4+6", "D...T.T.D...T.", { "darbuka", "", "riq", "", "" }, {}, 90, 130, 0.0f,
      "A classical 7/8 with the long beat last" },

    // ---- Arabic: Levant & Iraq
    { "ar-dabke", "Dabke", Arabic, 2, "4/4", R16, "4+4+4+4", "D...D.T.D...T...", { "darbuka", "tabl", "", "", "claps" }, {}, 110, 140, 0.0f,
      "The Levantine line dance: heavy tabl, stamping feet" },
    { "ar-chobi", "Chobi", Arabic, 2, "2/4", R16, "4+4", "D.DkT.T.", { "darbuka", "tabl", "", "", "claps" }, {}, 120, 160, 0.0f,
      "The fast Iraqi dance" },
    { "ar-hacha", "Hecha", Arabic, 2, "2/4", R16, "4+4", "D.T.D.TT", { "darbuka", "", "riq", "", "claps" }, {}, 110, 150, 0.0f,
      "Iraqi hecha, bouncing" },

    // ---- Khaliji
    { "kh-khaliji", "Khaliji", Khaliji, 0, "2/4 (3+3+2)", R16, "3+3+2", "D..D..T.", { "darbuka", "tabl", "tar", "", "claps" }, {}, 90, 120, 0.35f,
      "The Gulf rhythm: 3-3-2, swung, with interlocking claps" },
    { "kh-samri", "Samri", Khaliji, 0, "2/4", R16, "4+4", "D..T.TT.", { "", "tabl", "tar", "", "claps" }, {}, 80, 110, 0.3f,
      "Kuwaiti and Saudi samri: kneeling dancers, big claps" },
    { "kh-adani", "Adani", Khaliji, 0, "2/4", R16, "4+4", "D.TD..T.", { "darbuka", "", "tar", "", "claps" }, {}, 100, 130, 0.3f,
      "From Aden: light and quick" },
    { "kh-sawt", "Sawt", Khaliji, 0, "4/4", R16, "4+4+4+4", "D.....T...D.T...", { "mirwas", "", "", "", "claps" }, {}, 70, 100, 0.25f,
      "The urban song of Kuwait and Bahrain, small mirwas drums" },
    { "kh-ardah", "Ardah", Khaliji, 0, "4/4", R16, "4+4+4+4", "D...T...D...T...", { "", "tabl", "tar", "", "" }, {}, 70, 100, 0.1f,
      "The sword dance: big drums, slow and proud" },
    { "kh-liwa", "Liwa", Khaliji, 0, "12/8", R8T, "3+3+3+3", "D.tD.TD.tD.T", { "", "tabl", "", "", "claps" }, {}, 90, 120, 0.0f,
      "African-rooted trance dance of the Gulf coast" },

    // ---- Maghreb
    { "ma-chaabi", "Chaabi", Maghreb, 0, "6/8", R16, "6+6", "D...T.D.T.T.", { "darbuka", "", "bendir", "", "claps" }, {}, 110, 150, 0.0f,
      "Moroccan popular music" },
    { "ma-gnawa", "Gnawa", Maghreb, 0, "12/8", R8T, "3+3+3+3", "D..D..D.TD..", { "", "tbal", "", "qraqeb", "claps" },
      { nullptr, nullptr, nullptr, "T.kT.kT.kT.k", nullptr }, 90, 130, 0.0f,
      "The iron castanets in long-short triplets under the guembri" },
    { "ma-aissawa", "Aissawa", Maghreb, 0, "6/8", R16, "6+6", "D.TD.TD.TD.T", { "darbuka", "tbal", "bendir", "", "" }, {}, 120, 160, 0.0f,
      "Sufi brotherhood of Meknes, building to trance" },
    { "ma-ahidous", "Ahidous", Maghreb, 0, "6/8", R16, "6+6", "D..T..D.T...", { "", "", "bendir", "", "claps" }, {}, 90, 130, 0.0f,
      "Amazigh (Berber) circle dance with many bendirs" },
    { "al-rai", "Rai", Maghreb, 1, "4/4", R16, "4+4+4+4", "D..T..T.D...T...", { "darbuka", "", "bendir", "", "claps" }, {}, 95, 120, 0.0f,
      "Algerian rai" },
    { "tn-fazzani", "Fazzani", Maghreb, 1, "6/8", R16, "6+6", "D...TTD.T...", { "darbuka", "", "bendir", "", "claps" }, {}, 110, 140, 0.0f,
      "Libyan and Tunisian wedding rhythm" },

    // ---- Turkish: Classical usul
    { "tr-sofyan", "Sofyan", Turkish, 0, "4/4", R16, "8+4+4", "D.......T...K...", { "kudum", "", "def", "", "" }, {}, 70, 100, 0.0f,
      "Dum (two beats), te, ke: the simplest usul" },
    { "tr-duyek", "Duyek", Turkish, 0, "8/8", R16, "4+4+4+4", "D.T...T.D...T...", { "darbuka-tr", "", "def", "zil", "" }, {}, 90, 120, 0.0f,
      "The classical 8/8 (close to the Arabic maqsum)" },
    { "tr-semai", "Semai", Turkish, 0, "3/4", R16, "4+4+4", "D...T...T...", { "kudum", "", "def", "", "" }, {}, 90, 130, 0.0f,
      "The 3/4 of the semai pieces" },
    { "tr-turk-aksagi", "Turk Aksagi", Turkish, 0, "5/8 (2+3)", R16, "4+6", "D...T...T.", { "darbuka-tr", "", "def", "", "" }, {}, 100, 140, 0.0f,
      "The 'Turkish limp' in five" },
    { "tr-devr-i-hindi", "Devr-i Hindi", Turkish, 0, "7/8 (3+2+2)", R16, "6+4+4", "D...T.D.T.T...", { "kudum", "", "def", "", "" }, {}, 90, 130, 0.0f,
      "Classical 7/8" },
    { "tr-aksak", "Aksak", Turkish, 0, "9/8 (2+2+2+3)", R16, "4+4+4+6", "D...T...D.D.T.....", { "darbuka-tr", "", "def", "zil", "" }, {}, 100, 140, 0.0f,
      "The classical 9/8 (Arabic aqsaq)" },
    { "tr-aksak-semai", "Aksak Semai", Turkish, 0, "10/8 (3+2+2+3)", R16, "6+4+4+6", "D.....T...D.T.T.....", { "kudum", "", "def", "", "" }, {}, 90, 130, 0.0f,
      "10/8 of the instrumental semai" },
    { "tr-curcuna", "Curcuna", Turkish, 0, "10/8 (3+2+2+3)", R16, "6+4+4+6", "D...T.D...T...T.....", { "darbuka-tr", "", "def", "zil", "" }, {}, 100, 140, 0.0f,
      "The lively 10/8" },

    // ---- Turkish: Folk
    { "tr-halay", "Halay", Turkish, 1, "4/4", R16, "4+4+4+4", "D...D.T.D...T.T.", { "", "davul", "", "", "" }, {}, 100, 150, 0.0f,
      "Line dance of eastern Anatolia: davul and zurna" },
    { "tr-karsilama", "Karsilama", Turkish, 1, "9/8 (2+2+2+3)", R16, "4+4+4+6", "D...T...D...T...T.", { "darbuka-tr", "davul", "def", "zil", "kasik" }, {}, 110, 150, 0.0f,
      "The face-to-face dance of Thrace in nine" },
    { "tr-zeybek", "Zeybek", Turkish, 1, "9/4 (2+2+2+3)", R8, "4+4+4+6", "D...T...D...T.T...", { "darbuka-tr", "davul", "def", "", "" }, {}, 60, 90, 0.0f,
      "The slow, heroic dance of the Aegean" },
    { "tr-horon", "Horon", Turkish, 1, "7/16 (2+2+3)", R16, "2+2+3", "D.T.T..", { "", "davul", "", "", "" }, {}, 120, 170, 0.0f,
      "The shivering Black Sea dance" },
    { "tr-bar", "Bar", Turkish, 1, "2/4", R16, "4+4", "D.T.D..T", { "", "davul", "", "", "" }, {}, 100, 140, 0.0f,
      "Erzurum's group dance" },
    { "tr-teke", "Teke Zortlatmasi", Turkish, 1, "9/8 (2+2+2+3)", R16, "4+4+4+6", "D...D...T...T.T...", { "darbuka-tr", "davul", "", "", "kasik" }, {}, 100, 140, 0.0f,
      "The goat dance of the Taurus mountains" },

    // ---- Turkish: Roman
    { "tr-roman-havasi", "Roman Havasi", Turkish, 2, "9/8 (2+2+2+3)", R16, "4+4+4+6", "D...T.k.D...T.k.T.", { "darbuka-tr", "", "def", "zil", "kasik" }, {}, 110, 150, 0.0f,
      "The Roma 9/8 of Thrace and Istanbul" },
    { "tr-ciftetelli", "Ciftetelli", Turkish, 2, "8/8", R16, "4+4+4+4", "D..T..T.D.T.T...", { "darbuka-tr", "", "def", "zil", "" }, {}, 90, 120, 0.0f,
      "The belly dance rhythm of the Turkish taverns" },

    // ---- Balkan: Bulgarian & Macedonian
    { "ba-ruchenitsa", "Ruchenitsa", Balkan, 0, "7/16 (2+2+3)", R16, "2+2+3", "D.T.T..", { "darbuka", "tapan", "", "", "" }, {}, 110, 160, 0.0f,
      "The Bulgarian national dance, long beat last" },
    { "ba-paidushko", "Paidushko", Balkan, 0, "5/16 (2+3)", R16, "2+3", "D.T..", { "darbuka", "tapan", "", "", "" }, {}, 110, 160, 0.0f,
      "The 'limping' dance in five" },
    { "ba-daychovo", "Daychovo", Balkan, 0, "9/16 (2+2+2+3)", R16, "2+2+2+3", "D.T.T.T..", { "darbuka", "tapan", "", "", "" }, {}, 110, 160, 0.0f,
      "Bulgarian nine" },
    { "ba-kopanitsa", "Kopanitsa (Gankino)", Balkan, 0, "11/16 (2+2+3+2+2)", R16, "2+2+3+2+2", "D.T.D..T.T.", { "darbuka", "tapan", "", "", "" }, {}, 110, 160, 0.0f,
      "Eleven, with the long beat in the middle" },
    { "ba-buchimish", "Buchimish", Balkan, 0, "15/16 (2+2+2+2+3+2+2)", R16, "2+2+2+2+3+2+2", "D.T.T.T.D..T.T.", { "darbuka", "tapan", "", "", "" }, {}, 110, 160, 0.0f,
      "Fifteen: a test for dancers" },
    { "ba-eleno", "Eleno Mome", Balkan, 0, "13/16 (2+2+2+3+2+2)", R16, "2+2+2+3+2+2", "D.T.T.D..T.T.", { "darbuka", "tapan", "", "", "" }, {}, 110, 160, 0.0f,
      "Thirteen" },
    { "ba-lesnoto", "Lesnoto", Balkan, 0, "7/8 (3+2+2)", R16, "6+4+4", "D.....T...T...", { "darbuka", "tapan", "", "", "" }, {}, 90, 130, 0.0f,
      "The 'easy' Macedonian dance, long beat first" },

    // ---- Balkan: Roma & Serbian
    { "ba-cocek", "Cocek", Balkan, 1, "4/4", R16, "4+4+4+4", "D..TD.T.D..TD.T.", { "darbuka", "tapan", "", "", "" }, {}, 100, 130, 0.0f,
      "Roma brass band dance" },
    { "ba-cocek-98", "Cocek 9/8", Balkan, 1, "9/8 (2+2+2+3)", R16, "4+4+4+6", "D...T...D...T.T.T.", { "darbuka", "tapan", "", "", "" }, {}, 110, 150, 0.0f,
      "The Roma nine" },
    { "ba-kolo", "Kolo", Balkan, 1, "2/4", R16, "4+4", "D.TTD.T.", { "", "tapan", "", "", "" }, {}, 130, 170, 0.0f,
      "Serbian circle dance" },

    // ---- Balkan: Romanian & Albanian
    { "ba-sarba", "Sarba", Balkan, 2, "2/4", R16, "4+4", "D.T.D.T.", { "", "tapan", "", "", "" }, {}, 140, 180, 0.0f,
      "The very fast Romanian dance" },
    { "ba-hora", "Hora", Balkan, 2, "6/8", R16, "6+6", "D...T.T...T.", { "", "tapan", "", "", "" }, {}, 100, 140, 0.0f,
      "Romanian round dance" },
    { "ba-valle", "Valle", Balkan, 2, "7/8 (3+2+2)", R16, "6+4+4", "D.....T.D.T...", { "darbuka", "tapan", "", "", "" }, {}, 100, 140, 0.0f,
      "Albanian dance with the lodra (tupan)" },

    // ---- Greek
    { "gr-kalamatianos", "Kalamatianos", Greek, 0, "7/8 (3+2+2)", R16, "6+4+4", "D...T.D...T...", { "darbuka", "daouli", "", "", "" }, {}, 100, 140, 0.0f,
      "The national circle dance" },
    { "gr-syrtos", "Syrtos", Greek, 0, "4/4", R16, "4+4+4+4", "D..D..T.D...T...", { "darbuka", "daouli", "", "", "" }, {}, 90, 130, 0.0f,
      "The 'dragged' dance of the islands" },
    { "gr-tsamiko", "Tsamiko", Greek, 0, "3/4", R16, "4+4+4", "D.....T.T...", { "", "daouli", "", "", "" }, {}, 70, 100, 0.0f,
      "The slow, proud leader's dance" },
    { "gr-karsilamas", "Karsilamas", Greek, 0, "9/8 (2+2+2+3)", R16, "4+4+4+6", "D...T...D...T...T.", { "darbuka", "daouli", "", "", "kasik" }, {}, 110, 150, 0.0f,
      "Greek nine, face to face" },
    { "gr-ballos", "Ballos", Greek, 0, "2/4", R16, "4+4", "D.TkD.T.", { "darbuka", "daouli", "", "", "" }, {}, 110, 140, 0.0f,
      "The island couple dance" },
    { "gr-zeibekiko", "Zeibekiko", Greek, 1, "9/4 (2+2+2+3)", R8, "4+4+4+6", "D...T...D...T.T...", { "darbuka", "", "", "", "" }, {}, 50, 80, 0.0f,
      "The solo dance of rebetiko: slow, heavy, inward" },
    { "gr-hasapiko", "Hasapiko", Greek, 1, "4/4", R16, "4+4+4+4", "D...T...D.T.T...", { "darbuka", "", "", "", "kasik" }, {}, 70, 100, 0.0f,
      "The butchers' dance" },
    { "gr-hasaposerviko", "Hasaposerviko", Greek, 1, "2/4", R16, "4+4", "D.T.D.TT", { "darbuka", "", "", "", "kasik" }, {}, 130, 170, 0.0f,
      "The fast hasapiko" },
    { "gr-tsifteteli", "Tsifteteli", Greek, 1, "4/4", R16, "4+4+4+4", "D..T..T.D...TkT.", { "darbuka", "", "", "zil", "" }, {}, 90, 120, 0.0f,
      "Greek belly dance" },
    { "gr-pentozali", "Pentozali", Greek, 2, "2/4", R16, "4+4", "D.T.D.T.", { "", "daouli", "", "", "" }, {}, 130, 170, 0.0f,
      "The fiery Cretan war dance" },
    { "gr-tik", "Tik", Greek, 2, "5/8 (2+3)", R16, "4+6", "D...T...T.", { "", "daouli", "", "", "" }, {}, 110, 150, 0.0f,
      "Pontic dance, shoulders shaking" },

    // ---- Caucasus
    { "ca-yalli", "Yalli", Caucasus, 0, "6/8", R16, "6+6", "D..T.TD..T.T", { "", "nagara", "ghaval", "", "" }, {}, 100, 150, 0.0f,
      "The ancient chain dance of Nakhchivan" },
    { "ca-uzundara", "Uzundara", Caucasus, 0, "6/8", R16, "6+6", "D.....T.T...", { "", "nagara", "ghaval", "", "" }, {}, 70, 100, 0.0f,
      "The slow Azerbaijani bridal dance" },
    { "ca-kochari", "Kochari", Caucasus, 1, "2/4", R16, "4+4", "D.TTD.T.", { "", "nagara", "", "", "" }, {}, 110, 150, 0.0f,
      "Armenian shoulder-to-shoulder dance" },
    { "ca-shalakho", "Shalakho", Caucasus, 1, "6/8", R16, "6+6", "D...TTD...TT", { "", "nagara", "ghaval", "", "" }, {}, 130, 170, 0.0f,
      "Fast Armenian and Georgian dance" },
    { "ca-tamzara", "Tamzara", Caucasus, 1, "9/8 (2+2+2+3)", R16, "4+4+4+6", "D...T...D...T.T...", { "", "nagara", "", "", "" }, {}, 110, 150, 0.0f,
      "The Armenian nine" },
    { "ca-lezginka", "Lezginka", Caucasus, 2, "6/8", R16, "6+6", "D.T.TTD.T.TT", { "", "nagara", "", "", "" }, {}, 140, 190, 0.0f,
      "The fiery dance of the North Caucasus, nagara rolls" },

    // ---- Central Asia & Afghan
    { "af-attan", "Attan", Central, 0, "6/8", R16, "6+6", "D...T.D.T.T.", { "", "dohol", "", "", "" }, {}, 90, 160, 0.0f,
      "The Afghan national dance, speeding up in circles" },
    { "af-logari", "Logari", Central, 0, "2/4", R16, "4+4", "D.TkD.T.", { "zerbaghali", "", "", "", "claps" }, {}, 120, 160, 0.0f,
      "Fast Pashtun dance" },
    { "af-mogholi", "Mogholi", Central, 0, "6/8", R16, "6+6", "D..T.TD..T..", { "zerbaghali", "", "", "", "" }, {}, 90, 130, 0.0f,
      "Kabul's light classical six" },
    { "af-qataghani", "Qataghani", Central, 0, "7/8 (3+2+2)", R16, "6+4+4", "D...T.D...T.T.", { "zerbaghali", "", "", "", "" }, {}, 110, 150, 0.0f,
      "Northern Afghan seven" },
    { "uz-lazgi", "Lazgi", Central, 1, "6/8", R16, "6+6", "D.T.TTD.T.TT", { "", "", "doira", "", "" }, {}, 120, 180, 0.0f,
      "The Khorezm dance that speeds up to a frenzy" },
    { "uz-usul", "Doira Usul", Central, 1, "4/4", R16, "4+4+4+4", "D...T.T.D.T.T...", { "", "", "doira", "", "" }, {}, 90, 130, 0.0f,
      "Uzbek doira: bum-bak, with ring shakes" },
    { "ug-sanam", "Sanam", Central, 2, "2/4", R16, "4+4", "D.TTD.T.", { "", "", "dap", "", "" }, {}, 110, 150, 0.0f,
      "Uyghur dance song" },

    // ---- Indian: Hindustani tala (one stroke per matra, the second step for ornaments)
    { "in-teentaal", "Teentaal", Indian, 0, "16 beats (4+4+4+4)", R8, "8+8+8+8", "B.H.H.B.B.H.H.B.B.P.P.T.T.H.H.B.", { "tabla", "", "", "", "" }, {}, 60, 200, 0.0f,
      "Dha dhin dhin dha | dha dhin dhin dha | dha tin tin ta | ta dhin dhin dha; the third part is khali (open)" },
    { "in-keherwa", "Keherwa", Indian, 0, "8 beats (4+4)", R8, "8+8", "B.D.T.S.T.K.H.T.", { "tabla", "", "", "manjira", "" }, {}, 80, 160, 0.0f,
      "Dha ge na ti | na ka dhi na: light music and film songs" },
    { "in-dadra", "Dadra", Indian, 0, "6 beats (3+3)", R8, "6+6", "B.H.T.B.P.T.", { "tabla", "", "", "manjira", "" }, {}, 80, 160, 0.0f,
      "Dha dhin na | dha tin na" },
    { "in-rupak", "Rupak", Indian, 0, "7 beats (3+2+2)", R8, "6+4+4", "P.P.T.H.T.H.T.", { "tabla", "", "", "", "" }, {}, 70, 140, 0.0f,
      "Tin tin na | dhi na | dhi na: sam is khali" },
    { "in-jhaptaal", "Jhaptaal", Indian, 0, "10 beats (2+3+2+3)", R8, "4+6+4+6", "H.T.H.H.T.P.T.H.H.T.", { "tabla", "", "", "", "" }, {}, 60, 140, 0.0f,
      "Dhi na | dhi dhi na | ti na | dhi dhi na" },
    { "in-ektaal", "Ektaal", Indian, 0, "12 beats (2+2+2+2+2+2)", R16, "8+8+8+8+8+8", "H...H...B.D.SKSKP...T...K...T...B.D.SKSKH...T...", { "tabla", "", "", "", "" }, {}, 40, 120, 0.0f,
      "Dhin dhin | dhage tirakita | tu na | kat ta | dhage tirakita | dhi na" },
    { "in-deepchandi", "Deepchandi", Indian, 0, "14 beats (3+4+3+4)", R8, "6+8+6+8", "B.H...B.B.P...T.P...B.B.H...", { "tabla", "", "", "", "" }, {}, 60, 120, 0.0f,
      "Dha dhin - | dha dha tin - | ta tin - | dha dha dhin -: thumri and folk" },

    // ---- Indian: Folk & Bhangra
    { "in-bhangra", "Bhangra (Chaal)", Indian, 1, "4/4 (shuffle)", R8T, "3+3+3+3", "B.tD.TD.tD.T", { "", "dhol", "", "chimta", "claps" }, {}, 90, 120, 0.0f,
      "The Punjabi harvest dance: the dhol's chaal" },
    { "in-dhamal", "Dhamal", Indian, 1, "4/4", R16, "4+4+4+4", "D.TTD.TTD.TTD.TT", { "", "dhol", "", "", "" }, {}, 110, 160, 0.0f,
      "The Sufi trance dance of Punjab and Sindh" },
    { "in-garba", "Garba", Indian, 1, "6/8", R16, "6+6", "D..T.TD..T..", { "dholak", "dhol", "", "manjira", "claps" }, {}, 110, 150, 0.0f,
      "Gujarat's circle dance for Navratri" },
    { "in-dandiya", "Dandiya Raas", Indian, 1, "6/8", R16, "6+6", "D..TT.D..TT.", { "dholak", "dhol", "", "", "dandiya" }, {}, 120, 160, 0.0f,
      "Stick dance: the sticks clack on the off-beats" },
    { "in-lavani", "Lavani", Indian, 1, "8 beats", R16, "4+4+4+4", "D.TKT.D.T.TKD.T.", { "dholak", "", "", "", "" }, {}, 110, 150, 0.0f,
      "Maharashtra's fiery dholki" },

    // ---- Indian: Devotional
    { "in-bhajani", "Bhajani", Indian, 2, "8 beats (4+4)", R8, "8+8", "H..TH.T.B..TB.T.", { "dholak", "", "", "manjira", "" }, {}, 80, 140, 0.0f,
      "The devotional theka of bhajans" },
    { "in-qawwali", "Qawwali", Indian, 2, "8 beats (4+4)", R8, "8+8", "B.D.T.S.T.K.H.T.", { "dholak", "", "", "", "claps" },
      { nullptr, nullptr, nullptr, nullptr, "D.D.D.D.D.D.D.D." }, 80, 140, 0.0f,
      "Sufi song of Pakistan and India: dholak and the singers' claps" },

    // ---- Indian: Carnatic
    { "in-adi", "Adi Tala", Indian, 3, "8 beats (4+2+2)", R16, "16+8+8", "D...T.K.P...T.K.D...T.K.P...T.K.", { "mridangam", "", "ghatam", "", "" }, {}, 70, 120, 0.0f,
      "The most common Carnatic tala" },
    { "in-misra-chapu", "Misra Chapu", Indian, 3, "7 beats (3+2+2)", R16, "6+4+4", "D.K.T.D.K.T.K.", { "mridangam", "", "kanjira", "", "" }, {}, 80, 130, 0.0f,
      "Ta ki ta | ta ka | di mi" },
    { "in-khanda-chapu", "Khanda Chapu", Indian, 3, "5 beats (2+3)", R16, "4+6", "T.K.D.K.T.", { "mridangam", "", "kanjira", "", "" }, {}, 80, 130, 0.0f,
      "Ta ka | ta ki ta" },

    // ---- Modern
    { "mo-arabic-pop", "Arabic Pop", Modern, 0, "4/4", R16, "4+4+4+4", "D.T...T.D...T...", { "darbuka", "", "riq", "", "claps" }, {}, 95, 115, 0.0f,
      "Busy maqsum for pop songs" },
    { "mo-trap", "Oriental Trap", Modern, 0, "4/4 (half time)", R16, "4+4+4+4", "D.......T.......", { "darbuka", "", "", "", "claps" }, {}, 130, 150, 0.0f,
      "Half-time darbuka with fast tek-ka rolls" },
    { "mo-mahraganat", "Mahraganat", Modern, 0, "4/4", R16, "4+4+4+4", "D.T...T.D.D.T...", { "darbuka", "tabl-baladi", "riq", "", "claps" }, {}, 120, 140, 0.0f,
      "Cairo street electro-shaabi" },
    { "mo-turkish-pop", "Turkish Pop", Modern, 0, "4/4", R16, "4+4+4+4", "D..T..T.D.T.T...", { "darbuka-tr", "", "", "zil", "claps" }, {}, 95, 120, 0.0f,
      "Ciftetelli pop" },
    { "mo-bhangra-pop", "Bhangra Pop", Modern, 0, "4/4", R16, "4+4+4+4", "D..TD.T.D..TD.T.", { "", "dhol", "", "", "claps" }, {}, 95, 110, 0.0f,
      "Dhol for club music" },
};
const int kNumStyles = (int) (sizeof (kStyles) / sizeof (kStyles[0]));

const char* const kStartStyles[kPatterns] = {
    "fa-shesh-hasht", "fa-babakaram", "fa-bandari", "fa-chaharmezrab", "ku-daf-zikr", "ku-halparke", "fa-motrebi", "fa-reng",
    "ar-maqsum", "ar-baladi", "ar-saidi", "ar-malfuf", "ar-samai-thaqil", "kh-khaliji", "ar-ayyub", "ma-gnawa",
    "tr-karsilama", "tr-ciftetelli", "tr-aksak", "ba-ruchenitsa", "ba-kopanitsa", "ba-cocek", "gr-kalamatianos", "gr-zeibekiko",
    "in-teentaal", "in-keherwa", "in-dadra", "in-rupak", "in-bhangra", "af-attan", "uz-lazgi", "mo-trap" };

} // namespace sp::karvan
