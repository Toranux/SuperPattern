// The catalogue of Karvan Melody: modes, melodic instruments, the melodic rules of each tradition
// and the mode and instruments each style starts with. Ids are stored in projects: never change them.
//
// Modes are in cents above the tonic. Persian koron, Arabic half-flats and Turkish commas are given
// as the usual approximations (koron / half-flat = 50 cents; Turkish values after Arel-Ezgi-Uzdilek).
#include "KarvanMelody.h"
#include "KarvanPhrases.h"

namespace sp::karvan::mel
{
namespace
{
enum { Persian = 0, Arabic, Khaliji, Maghreb, Turkish, Balkan, Greek, Caucasus, Central, Indian, Modern };
enum { Up = 0, Down, Middle };
constexpr unsigned L = 1, S = 2, A = 4, B = 8;
}

//==============================================================================
const Mode kModes[] = {
    // ---- Persian dastgah and avaz (tonic G on the tar: Shur G, Homayun G, Segah E-koron, Chahargah C, Mahur C ...)
    { "shur",         "Shur",            Persian, "Dastgah",          { 0, 150, 300, 500, 700, 800, 1000 }, 7, 0, 0, Middle, 0, 0,
      "The mother of Persian modes: a koron second, intimate, around the tonic" },
    { "abuata",       "Abu-Ata",         Persian, "Avaz of Shur",     { 0, 150, 300, 500, 700, 800, 1000 }, 7, 2, 1, Middle, 0, 0,
      "Folk-like, leaning on the third and stopping on the koron second" },
    { "bayat-tork",   "Bayat-e Tork",    Persian, "Avaz of Shur",     { 0, 150, 300, 500, 700, 800, 1000 }, 7, 2, 2, Up, 0, 0,
      "Bright, centred on the third" },
    { "afshari",      "Afshari",         Persian, "Avaz of Shur",     { 0, 150, 300, 500, 700, 800, 1000 }, 7, 3, 3, Middle, 0, 0,
      "Sorrowful, leaning on and resting on the fourth" },
    { "dashti",       "Dashti",          Persian, "Avaz of Shur",     { 0, 150, 300, 500, 700, 800, 1000 }, 7, 4, 4, Down, 0, 0,
      "The pastoral song of the plains: high on the fifth, its phrases rest there; the end falls to the koron second" },
    { "homayun",      "Homayun",         Persian, "Dastgah",          { 0, 150, 400, 500, 700, 800, 1000 }, 7, 3, 0, Middle, 0, 0,
      "Majestic, with an augmented second" },
    { "esfahan",      "Bayat-e Esfahan", Persian, "Avaz of Homayun",  { 0, 200, 300, 500, 700, 850, 1100 }, 7, 2, 0, Middle, 0, 0,
      "Tender minor with a koron sixth and a raised seventh" },
    { "segah",        "Segah",           Persian, "Dastgah",          { 0, 150, 350, 500, 700, 850, 1050 }, 7, 0, 0, Middle, 0, 0,
      "Tonic on a koron note: meditative" },
    { "chahargah",    "Chahargah",       Persian, "Dastgah",          { 0, 150, 400, 500, 700, 850, 1100 }, 7, 4, 0, Up, 0, 0,
      "Grand and heroic, two augmented seconds" },
    { "mahur",        "Mahur",           Persian, "Dastgah",          { 0, 200, 400, 500, 700, 900, 1100 }, 7, 0, 0, Up, 0, 0,
      "The major mode of joy and celebration" },
    { "rast-panjgah", "Rast-Panjgah",    Persian, "Dastgah",          { 0, 200, 400, 500, 700, 900, 1100 }, 7, 4, 0, Up, 0, 0,
      "Major, leaning on the fifth" },
    { "nava",         "Nava",            Persian, "Dastgah",          { 0, 200, 300, 500, 700, 800, 1000 }, 7, 3, 0, Middle, 0, 0,
      "Calm and mystic, around the fourth" },

    // ---- Arabic maqamat
    { "rast",         "Rast",            Arabic, "Maqam",   { 0, 200, 350, 500, 700, 900, 1050 }, 7, 4, 0, Up, 0, 0, "The 'straight' maqam, with half-flat third and seventh" },
    { "bayati",       "Bayati",          Arabic, "Maqam",   { 0, 150, 300, 500, 700, 800, 1000 }, 7, 3, 0, Middle, 0, 0, "The most sung maqam: a half-flat second" },
    { "sikah",        "Sikah",           Arabic, "Maqam",   { 0, 150, 350, 550, 700, 850, 1050 }, 7, 2, 0, Middle, 0, 0, "Tonic on a half-flat note" },
    { "hijaz",        "Hijaz",           Arabic, "Maqam",   { 0, 100, 400, 500, 700, 800, 1000 }, 7, 3, 0, Middle, 0, 0, "The augmented second of the call to prayer", 5, 850, 800 },
    { "saba",         "Saba",            Arabic, "Maqam",   { 0, 150, 300, 400, 700, 800, 1000 }, 7, 2, 0, Middle, 0, 0, "Sad and yearning, a diminished fourth" },
    { "nahawand",     "Nahawand",        Arabic, "Maqam",   { 0, 200, 300, 500, 700, 800, 1100 }, 7, 4, 0, Up, 0, 0, "Minor with a raised seventh" },
    { "ajam",         "Ajam",            Arabic, "Maqam",   { 0, 200, 400, 500, 700, 900, 1100 }, 7, 4, 0, Up, 0, 0, "Major" },
    { "kurd",         "Kurd",            Arabic, "Maqam",   { 0, 100, 300, 500, 700, 800, 1000 }, 7, 3, 0, Middle, 0, 0, "Minor with a flat second" },
    { "huzam",        "Huzam",           Arabic, "Maqam",   { 0, 150, 350, 450, 750, 850, 1050 }, 7, 2, 0, Middle, 0, 0, "Sikah with a hijaz above" },
    { "nikriz",       "Nikriz",          Arabic, "Maqam",   { 0, 200, 300, 600, 700, 900, 1000 }, 7, 4, 0, Middle, 0, 0, "A raised fourth" },
    { "hijazkar",     "Hijazkar",        Arabic, "Maqam",   { 0, 100, 400, 500, 700, 800, 1100 }, 7, 4, 0, Middle, 0, 0, "Two augmented seconds" },
    { "suznak",       "Suznak",          Arabic, "Maqam",   { 0, 200, 350, 500, 700, 800, 1100 }, 7, 4, 0, Up, 0, 0, "Rast below, hijaz above" },

    // ---- Maghreb
    { "ma-hijaz",     "Hijaz (Maghreb)", Maghreb, "Tab'",   { 0, 100, 400, 500, 700, 800, 1000 }, 7, 3, 0, Middle, 0, 0, "Hijaz as played in North Africa" },
    { "gnawa",        "Gnawa pentatonic", Maghreb, "Scale", { 0, 300, 500, 700, 1000 }, 5, 2, 0, Down, 0, 0, "The five notes of the guembri" },
    { "raml-maya",    "Raml al-Maya",    Maghreb, "Tab'",   { 0, 200, 300, 500, 700, 900, 1000 }, 7, 4, 0, Middle, 0, 0, "Andalusian nuba, minor with a major sixth" },
    { "rasd",         "Rasd",            Maghreb, "Tab'",   { 0, 200, 400, 500, 700, 900, 1000 }, 7, 4, 0, Up, 0, 0, "Andalusian nuba, major with a flat seventh", 6, 1100, 1000 },
    { "ma-sika",      "Sika (Maghreb)",  Maghreb, "Tab'",   { 0, 150, 350, 550, 700, 850, 1050 }, 7, 2, 0, Middle, 0, 0, "Sika as played in North Africa" },

    // ---- Turkish makams
    { "tr-rast",      "Rast (makam)",    Turkish, "Makam",  { 0, 204, 384, 498, 702, 906, 1086 }, 7, 4, 0, Up, 0, 0, "Rises from the tonic, rests on the fifth" },
    { "ussak",        "Ussak",           Turkish, "Makam",  { 0, 165, 294, 498, 702, 792, 996 }, 7, 3, 0, Middle, 0, 0, "Around the fourth, a comma-flat second" },
    { "huseyni",      "Huseyni",         Turkish, "Makam",  { 0, 165, 294, 498, 702, 884, 996 }, 7, 4, 0, Down, 0, 0, "Starts on the fifth and comes down" },
    { "muhayyer",     "Muhayyer",        Turkish, "Makam",  { 0, 165, 294, 498, 702, 884, 996 }, 7, 7, 0, Down, 0, 0, "Huseyni from the octave down" },
    { "hicaz",        "Hicaz",           Turkish, "Makam",  { 0, 114, 384, 498, 702, 792, 996 }, 7, 3, 0, Middle, 0, 0, "The Turkish hijaz", 5, 883, 792 },
    { "hicazkar",     "Hicazkar",        Turkish, "Makam",  { 0, 114, 384, 498, 702, 792, 1086 }, 7, 4, 0, Middle, 0, 0, "Two augmented seconds", 6, 1086, 996 },
    { "nihavend",     "Nihavend",        Turkish, "Makam",  { 0, 204, 294, 498, 702, 792, 1086 }, 7, 4, 0, Up, 0, 0, "Minor, the Roma favourite", 6, 1086, 996 },
    { "kurdi",        "Kurdi",           Turkish, "Makam",  { 0, 90, 294, 498, 702, 792, 996 }, 7, 3, 0, Middle, 0, 0, "Minor with a flat second" },
    { "tr-saba",      "Saba (makam)",    Turkish, "Makam",  { 0, 165, 294, 430, 702, 792, 996 }, 7, 2, 0, Middle, 0, 0, "Sad, a diminished fourth" },
    { "karcigar",     "Karcigar",        Turkish, "Makam",  { 0, 165, 294, 498, 612, 906, 996 }, 7, 3, 0, Middle, 0, 0, "Ussak below, hicaz from the fourth" },

    // ---- Balkan
    { "dur",          "Major",           Balkan, "Scale",   { 0, 200, 400, 500, 700, 900, 1100 }, 7, 4, 0, Up, 0, 0, "Wedding band major" },
    { "mol",          "Minor",           Balkan, "Scale",   { 0, 200, 300, 500, 700, 800, 1000 }, 7, 4, 0, Middle, 0, 0, "Natural minor" },
    { "harmonic",     "Harmonic minor",  Balkan, "Scale",   { 0, 200, 300, 500, 700, 800, 1100 }, 7, 4, 0, Middle, 0, 0, "Minor with a raised seventh" },
    { "ba-hijaz",     "Hijaz (Balkan)",  Balkan, "Scale",   { 0, 100, 400, 500, 700, 800, 1000 }, 7, 3, 0, Middle, 0, 0, "Roma and Bulgarian hijaz" },
    { "romanian",     "Romanian minor",  Balkan, "Scale",   { 0, 200, 300, 600, 700, 900, 1000 }, 7, 4, 0, Middle, 0, 0, "Minor with a raised fourth" },
    { "double-harm",  "Double harmonic", Balkan, "Scale",   { 0, 100, 400, 500, 700, 800, 1100 }, 7, 4, 0, Middle, 0, 0, "Two augmented seconds" },
    { "mixolydian",   "Mixolydian",      Balkan, "Scale",   { 0, 200, 400, 500, 700, 900, 1000 }, 7, 4, 0, Up, 0, 0, "Major with a flat seventh, Bulgarian and Macedonian tunes" },

    // ---- Greek dromoi
    { "hitzaz",       "Hitzaz",          Greek, "Dromos",   { 0, 100, 400, 500, 700, 800, 1000 }, 7, 3, 0, Middle, 0, 0, "The rebetiko hijaz" },
    { "hitzazkiar",   "Hitzazkiar",      Greek, "Dromos",   { 0, 100, 400, 500, 700, 800, 1100 }, 7, 4, 0, Middle, 0, 0, "Two augmented seconds" },
    { "ousak",        "Ousak",           Greek, "Dromos",   { 0, 100, 300, 500, 700, 900, 1000 }, 7, 3, 0, Middle, 0, 0, "Minor, flat second, major sixth" },
    { "kiourdi",      "Kiourdi",         Greek, "Dromos",   { 0, 100, 300, 500, 700, 800, 1000 }, 7, 3, 0, Middle, 0, 0, "Phrygian" },
    { "sabah",        "Sabah",           Greek, "Dromos",   { 0, 200, 300, 400, 700, 800, 1000 }, 7, 2, 0, Middle, 0, 0, "The diminished fourth" },
    { "gr-rast",      "Rast (dromos)",   Greek, "Dromos",   { 0, 200, 400, 500, 700, 900, 1000 }, 7, 4, 0, Up, 0, 0, "Major with a flat seventh" },
    { "gr-nikriz",    "Nikriz (dromos)", Greek, "Dromos",   { 0, 200, 300, 600, 700, 900, 1000 }, 7, 4, 0, Middle, 0, 0, "A raised fourth" },

    // ---- Caucasus
    { "az-rast",      "Rast (mugham)",   Caucasus, "Mugham", { 0, 200, 400, 500, 700, 900, 1000 }, 7, 4, 0, Up, 0, 0, "Bright and manly" },
    { "az-shur",      "Shur (mugham)",   Caucasus, "Mugham", { 0, 200, 300, 500, 700, 800, 1000 }, 7, 3, 0, Middle, 0, 0, "Lyrical" },
    { "az-segah",     "Segah (mugham)",  Caucasus, "Mugham", { 0, 100, 300, 500, 700, 800, 1000 }, 7, 2, 0, Middle, 0, 0, "Love and longing" },
    { "az-chahargah", "Chahargah (mugham)", Caucasus, "Mugham", { 0, 100, 400, 500, 700, 800, 1100 }, 7, 4, 0, Up, 0, 0, "Passionate" },
    { "armenian",     "Armenian minor",  Caucasus, "Scale",  { 0, 200, 300, 600, 700, 800, 1000 }, 7, 4, 0, Middle, 0, 0, "The duduk's minor with a raised fourth" },

    // ---- Central Asia (Shashmaqom)
    { "buzruk",       "Buzruk",          Central, "Maqom",  { 0, 200, 400, 500, 700, 900, 1100 }, 7, 4, 0, Up, 0, 0, "The 'great' maqom" },
    { "rost",         "Rost",            Central, "Maqom",  { 0, 200, 400, 500, 700, 900, 1000 }, 7, 4, 0, Up, 0, 0, "Straight, with a flat seventh" },
    { "navo",         "Navo",            Central, "Maqom",  { 0, 200, 300, 500, 700, 800, 1000 }, 7, 3, 0, Middle, 0, 0, "Minor" },
    { "dugoh",        "Dugoh",           Central, "Maqom",  { 0, 200, 300, 500, 700, 900, 1000 }, 7, 4, 0, Middle, 0, 0, "Minor with a major sixth" },
    { "segoh",        "Segoh",           Central, "Maqom",  { 0, 100, 300, 500, 700, 800, 1000 }, 7, 2, 0, Middle, 0, 0, "Phrygian colour" },
    { "iroq",         "Iroq",            Central, "Maqom",  { 0, 100, 400, 500, 700, 800, 1100 }, 7, 4, 0, Middle, 0, 0, "Two augmented seconds" },

    // ---- Indian ragas (Hindustani, then Carnatic)
    { "yaman",        "Yaman",           Indian, "Raga",    { 0, 200, 400, 600, 700, 900, 1100 }, 7, 2, 0, Up, 0, 0, "Evening raga, a raised fourth" },
    { "bhairav",      "Bhairav",         Indian, "Raga",    { 0, 100, 400, 500, 700, 800, 1100 }, 7, 5, 0, Middle, 0, 0, "Dawn raga, flat second and sixth" },
    { "bhairavi",     "Bhairavi",        Indian, "Raga",    { 0, 100, 300, 500, 700, 800, 1000 }, 7, 3, 0, Middle, 0, 0, "All flat: devotion, the closing raga" },
    { "kafi",         "Kafi",            Indian, "Raga",    { 0, 200, 300, 500, 700, 900, 1000 }, 7, 4, 0, Middle, 0, 0, "Spring and folk songs" },
    { "khamaj",       "Khamaj",          Indian, "Raga",    { 0, 200, 400, 500, 700, 900, 1000 }, 7, 2, 0, Middle, 0x02, 0, "Light classical, no Re going up", 6, 1100, 1000 },
    { "asavari",      "Asavari",         Indian, "Raga",    { 0, 200, 300, 500, 700, 800, 1000 }, 7, 5, 0, Down, 0x44, 0, "Morning raga, no Ga and Ni going up" },
    { "todi",         "Todi",            Indian, "Raga",    { 0, 100, 300, 600, 700, 800, 1100 }, 7, 5, 0, Middle, 0, 0, "Late morning, serious" },
    { "marwa",        "Marwa",           Indian, "Raga",    { 0, 100, 400, 600, 900, 1100 }, 6, 1, 0, Middle, 0, 0, "Sunset, without Pa" },
    { "bhupali",      "Bhupali",         Indian, "Raga",    { 0, 200, 400, 700, 900 }, 5, 2, 0, Up, 0, 0, "Pentatonic major, evening" },
    { "malkauns",     "Malkauns",        Indian, "Raga",    { 0, 300, 500, 800, 1000 }, 5, 2, 0, Down, 0, 0, "Pentatonic, deep night" },
    { "durga",        "Durga",           Indian, "Raga",    { 0, 200, 500, 700, 900 }, 5, 2, 0, Middle, 0, 0, "Pentatonic, joyful" },
    { "desh",         "Desh",            Indian, "Raga",    { 0, 200, 400, 500, 700, 900, 1000 }, 7, 1, 0, Middle, 0x24, 0, "Monsoon, no Ga and Dha going up", 6, 1100, 1000 },
    { "kalyani",      "Kalyani",         Indian, "Raga (Carnatic)", { 0, 200, 400, 600, 700, 900, 1100 }, 7, 2, 0, Up, 0, 0, "The Carnatic Yaman" },
    { "mohanam",      "Mohanam",         Indian, "Raga (Carnatic)", { 0, 200, 400, 700, 900 }, 5, 2, 0, Up, 0, 0, "Pentatonic major" },
    { "shankarabharanam", "Shankarabharanam", Indian, "Raga (Carnatic)", { 0, 200, 400, 500, 700, 900, 1100 }, 7, 4, 0, Up, 0, 0, "The Carnatic major" },
    { "mayamalavagowla", "Mayamalavagowla", Indian, "Raga (Carnatic)", { 0, 100, 400, 500, 700, 800, 1100 }, 7, 4, 0, Middle, 0, 0, "The first raga taught" },

    // ---- Modern
    { "phrygian-dom", "Phrygian dominant", Modern, "Scale", { 0, 100, 400, 500, 700, 800, 1000 }, 7, 4, 0, Middle, 0, 0, "The 'oriental' scale of pop" },
    { "mo-harmonic",  "Harmonic minor (pop)", Modern, "Scale", { 0, 200, 300, 500, 700, 800, 1100 }, 7, 4, 0, Middle, 0, 0, "Dark pop minor" },
    { "mo-minor",     "Minor (pop)",     Modern, "Scale",   { 0, 200, 300, 500, 700, 800, 1000 }, 7, 4, 0, Middle, 0, 0, "Natural minor" },
    { "mo-major",     "Major (pop)",     Modern, "Scale",   { 0, 200, 400, 500, 700, 900, 1100 }, 7, 4, 0, Up, 0, 0, "Major" },
    { "mo-double",    "Double harmonic (pop)", Modern, "Scale", { 0, 100, 400, 500, 700, 800, 1100 }, 7, 4, 0, Middle, 0, 0, "Two augmented seconds" },
};
const int kNumModes = (int) (sizeof (kModes) / sizeof (kModes[0]));

int findMode (const juce::String& idOrName)
{
    const auto s = idOrName.trim();
    for (int i = 0; i < kNumModes; ++i)
        if (s.equalsIgnoreCase (kModes[i].id) || s.equalsIgnoreCase (kModes[i].name))
            return i;
    return -1;
}

//==============================================================================
const Instrument kInstruments[] = {
    // Lead and second voice (and accompaniment where it fits)
    { "tar",        "Tar",              L | S | A, "Persia, Azerbaijan",          60, 48, 84, false, true,  false },
    { "setar",      "Setar",            L | S,     "Persia",                      60, 50, 84, false, true,  false },
    { "santur",     "Santur",           L | S | A, "Persia",                      60, 52, 88, false, true,  false },
    { "kamancheh",  "Kamancheh",        L | S,     "Persia, Azerbaijan, Kurdistan", 60, 55, 91, true, false, false },
    { "ney",        "Ney",              L | S,     "Persia, Arab world, Turkey",  72, 60, 96, true,  false, false },
    { "oud",        "Oud (Barbat)",     L | S | A, "Arab world, Persia, Turkey",  48, 40, 76, false, true,  false },
    { "qanun",      "Qanun",            L | S | A, "Arab world, Turkey",          60, 48, 91, false, true,  false },
    { "violin",     "Violin",           L | S,     "Arab world, Turkey, Balkans, India", 60, 55, 96, true, false, false },
    { "clarinet",   "Clarinet",         L | S,     "Turkey, Balkans, Greece",     60, 50, 91, true,  false, false },
    { "kaval",      "Kaval",            L | S,     "Balkans, Turkey",             72, 55, 91, true,  false, false },
    { "baglama",    "Baglama (Saz)",    L | S | A, "Turkey, Kurdistan",           60, 48, 84, false, true,  false },
    { "bouzouki",   "Bouzouki",         L | S | A, "Greece",                      60, 48, 84, false, true,  false },
    { "sorna",      "Sorna (Zurna)",    L | S,     "Persia, Kurdistan, Turkey, Balkans", 72, 60, 91, true, false, false },
    { "duduk",      "Duduk",            L | S,     "Armenia, Caucasus",           60, 50, 77, true,  false, false },
    { "balaban",    "Balaban",          L | S,     "Azerbaijan",                  60, 50, 77, true,  false, false },
    { "tanbur",     "Tanbur",           L | S | A,   "Kurdistan (Yarsan)",          60, 50, 80, false, true,  false },
    { "dotar",      "Dotar",            L | S,     "Khorasan, Central Asia",      60, 50, 80, false, true,  false },
    { "rubab",      "Rubab",            L | S | A, "Afghanistan",                 60, 48, 81, false, true,  false },
    { "gheychak",   "Gheychak",         L | S,     "Baluchistan",                 60, 55, 86, true,  false, false },
    { "sitar",      "Sitar",            L | S,     "India",                       60, 48, 84, false, false, false },
    { "bansuri",    "Bansuri",          L | S,     "India",                       72, 59, 91, true,  false, false },
    { "sarangi",    "Sarangi",          L | S,     "India",                       60, 55, 86, true,  false, false },
    { "shehnai",    "Shehnai",          L | S,     "India",                       72, 60, 89, true,  false, false },
    { "accordion",  "Accordion",        L | S | A, "Balkans, Egypt, Persian pop", 60, 48, 91, true,  false, false },
    { "keyboard",   "Keyboard (Org)",   L | S | A, "Arabic, Persian and Turkish pop", 60, 36, 96, true, false, false },
    { "harmonium",  "Harmonium",        L | S | A, "India, Pakistan, Afghanistan", 60, 48, 84, true, false, false },
    { "guitar",     "Guitar",           A,         "Pop of every region",         48, 40, 76, false, true,  false },

    // Bass and drone
    { "doublebass", "Double bass",      B, "Arab orchestras, Balkans, Greece", 36, 28, 55, false, false, false },
    { "bassguitar", "Bass guitar",      B, "Pop of every region",          36, 28, 60, false, false, false },
    { "synthbass",  "Synth bass",       B, "Modern",                       36, 24, 60, true,  false, false },
    { "guembri",    "Guembri",          B, "Morocco (Gnawa)",              36, 28, 55, false, false, false },
    { "tanpura",    "Tanpura (drone)",  B, "India",                        48, 36, 60, true,  false, true },
    { "shruti",     "Shruti box (drone)", B, "India",                      48, 36, 60, true,  false, true },
    { "dam",        "Dam duduk (drone)", B, "Armenia",                     48, 36, 60, true,  false, true },
};
const int kNumInstruments = (int) (sizeof (kInstruments) / sizeof (kInstruments[0]));

int findInstrument (const juce::String& id)
{
    const auto s = id.trim();
    for (int i = 0; i < kNumInstruments; ++i)
        if (s.equalsIgnoreCase (kInstruments[i].id) || s.equalsIgnoreCase (kInstruments[i].name))
            return i;
    return -1;
}

//==============================================================================
const School& schoolFor (int region)
{
    // step, leap, density, ornament, ornaments, sequence, accompaniment
    static const School schools[] = {
        { 0.80f, 3, 0.55f, 0.55f, "gtrs", 0.15f, 0 },   // Persian: stepwise, tahrir, trills and the riz
        { 0.72f, 4, 0.60f, 0.50f, "gtms", 0.30f, 0 },   // Arabic
        { 0.70f, 3, 0.55f, 0.40f, "gts",  0.35f, 0 },   // Khaliji
        { 0.70f, 3, 0.60f, 0.40f, "gtm",  0.35f, 0 },   // Maghreb
        { 0.72f, 4, 0.60f, 0.50f, "gms",  0.30f, 0 },   // Turkish
        { 0.60f, 4, 0.75f, 0.55f, "gm",   0.50f, 2 },   // Balkan: busy runs, sequences, oom-pah
        { 0.65f, 4, 0.65f, 0.45f, "gms",  0.40f, 2 },   // Greek
        { 0.65f, 4, 0.70f, 0.45f, "gtr",  0.40f, 0 },   // Caucasus
        { 0.75f, 3, 0.60f, 0.50f, "gtr",  0.25f, 0 },   // Central Asia
        { 0.70f, 3, 0.50f, 0.60f, "sgm",  0.20f, 1 },   // Indian: meend and kan; the harmonium echoes
        { 0.65f, 4, 0.65f, 0.35f, "gs",   0.45f, 2 },   // Modern
    };
    return schools[juce::jlimit (0, (int) (sizeof (schools) / sizeof (schools[0])) - 1, region)];
}

Defaults defaultsFor (int style)
{
    struct Entry { int region, group; const char* mode; const char* instruments[kParts]; };
    // The first entry that matches the style's region and group (-1 = any group) wins.
    static const Entry entries[] = {
        { Persian, 1, "shur",      { "keyboard", "violin", "santur", "bassguitar" } },
        { Persian, 2, "shur",      { "sorna", "", "keyboard", "bassguitar" } },
        { Persian, 3, "shur",      { "sorna", "kamancheh", "tanbur", "" } },
        { Persian, 4, "dashti",    { "sorna", "kamancheh", "", "" } },
        { Persian, 5, "shur",      { "dotar", "gheychak", "", "" } },
        { Persian, 6, "dashti",    { "kamancheh", "ney", "", "" } },
        { Persian, 7, "homayun",   { "tanbur", "ney", "", "" } },
        { Persian, -1, "shur",     { "tar", "kamancheh", "santur", "" } },
        { Arabic, 2, "bayati",     { "keyboard", "violin", "oud", "bassguitar" } },
        { Arabic, -1, "bayati",    { "qanun", "violin", "oud", "doublebass" } },
        { Khaliji, -1, "bayati",   { "oud", "violin", "qanun", "bassguitar" } },
        { Maghreb, 0, "gnawa",     { "oud", "violin", "", "guembri" } },
        { Maghreb, -1, "ma-hijaz", { "oud", "violin", "qanun", "bassguitar" } },
        { Turkish, 1, "huseyni",   { "baglama", "kaval", "baglama", "" } },
        { Turkish, 2, "hicaz",     { "clarinet", "violin", "qanun", "bassguitar" } },
        { Turkish, -1, "hicaz",    { "ney", "qanun", "oud", "" } },
        { Balkan, 2, "romanian",   { "violin", "accordion", "accordion", "doublebass" } },
        { Balkan, -1, "ba-hijaz",  { "clarinet", "kaval", "accordion", "doublebass" } },
        { Greek, 1, "hitzaz",      { "bouzouki", "violin", "guitar", "doublebass" } },
        { Greek, -1, "ousak",      { "clarinet", "violin", "bouzouki", "doublebass" } },
        { Caucasus, 1, "armenian", { "duduk", "", "", "dam" } },
        { Caucasus, -1, "az-shur", { "tar", "kamancheh", "", "" } },
        { Central, 0, "kafi",      { "rubab", "harmonium", "", "" } },
        { Central, -1, "navo",     { "dotar", "gheychak", "", "" } },
        { Indian, 1, "kafi",       { "shehnai", "harmonium", "harmonium", "bassguitar" } },
        { Indian, 2, "bhairavi",   { "harmonium", "bansuri", "", "tanpura" } },
        { Indian, 3, "kalyani",    { "violin", "bansuri", "", "tanpura" } },
        { Indian, -1, "yaman",     { "sitar", "sarangi", "harmonium", "tanpura" } },
        { Modern, -1, "phrygian-dom", { "keyboard", "violin", "keyboard", "synthbass" } },
    };
    const auto& st = kStyles[juce::jlimit (0, kNumStyles - 1, style)];
    for (auto& e : entries)
        if (e.region == st.region && (e.group == st.group || e.group < 0))
        {
            Defaults d;
            d.mode = juce::jmax (0, findMode (e.mode));
            // The mode MelodyLab learned for this very style wins over its group's.
            if (const auto* learned = styleModel (st.id); learned != nullptr && findMode (learned->mode) >= 0)
                d.mode = findMode (learned->mode);
            for (int r = 0; r < kParts; ++r)
                d.instruments[r] = e.instruments[r][0] != 0 ? findInstrument (e.instruments[r]) : -1;
            return d;
        }
    Defaults d;
    d.mode = 0;
    for (auto& i : d.instruments) i = -1;
    return d;
}
} // namespace sp::karvan::mel
