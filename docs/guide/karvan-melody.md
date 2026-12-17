# Karvan Melody

**The melodic half of the Karvan family.** It plays the same styles (rhythms) as Karvan Drum, in a **mode** of the tradition: a Persian dastgah or avaz, an Arabic maqam, a Turkish makam, a Greek dromos, an Azerbaijani mugham, a Central Asian maqom or an Indian raga. Quarter tones (koron, half-flats, Turkish commas) are included. Four parts play like a small ensemble, and the generator writes them by the rules of each tradition.

![Karvan Melody](../images/karvan-melody.png)

## How it works

1. **Rhythm**: pick a region and a style, exactly as in Karvan Drum. A style of another tradition (region and group) also brings that tradition's **mode** and **instruments**; inside the same group your choices stay.
2. **Mode** (the MODE box): 85 modes grouped by tradition, with the **key** (the tonic: G for Shur on the tar, D for Bayati) and the **octave**. The notes of the mode in that key are shown on the ENSEMBLE title line; quarter tones show their cents (e.g. `A3-50` = A koron).
3. **Four parts**, 34 instruments:
   - **Lead**: the melody (tar, setar, santur, kamancheh, ney, oud, qanun, violin, clarinet, kaval, baglama, bouzouki, sorna, duduk, balaban, tanbur, dotar, rubab, gheychak, sitar, bansuri, sarangi, shehnai, accordion, keyboard, harmonium).
   - **Second voice**: plays the lead's melody its own way, with other ornaments and fewer notes (*heterophony*, the way Middle Eastern ensembles play). In dance traditions it answers the lead instead.
   - **Accompaniment**: an ostinato on the strokes of the cycle (root on the dums, fifth on the teks, the santur's riz on long notes), chords on the off-beats (Balkan, Greek, pop), or a sustained echo of the melody (the Indian harmonium).
   - **Bass / drone**: a bass line on the dums, or a drone (tanpura, shruti box, dam duduk: Pa and Sa held).
4. **The rules of the melody**: phrases **ask** (end on the *shahed*, *ghammaz* or *vadi*) and **answer** (end on the *ist*, *qarar* or Sa). The line moves mostly by step and leans on the shahed on the beat; ragas leave out degrees going up or down (aroha / avaroha); Balkan, Greek and Gulf tunes repeat a motif a degree higher or lower. Ornaments come from the tradition: Persian *tahrir* (grace notes), trills and the *riz*; Arabic and Turkish mordents and slides; Indian *meend* and *kan*.
5. **Learned modes.** For the 12 Persian modes the lead is drawn from what was measured in the radif (Mirza Abdollah, Karimi): which note follows which, how a phrase rises and falls, its cadence, where the next phrase rests, how long each note is given the one before, and how long the silence after a phrase is. 10 Turkish makams (Hicaz, Hicazkar, Huseyni, Karcigar, Kurdi, Muhayyer, Nihavend, Rast, Saba, Ussak), 3 Andalusian tab' (Hijaz, Rasd, Raml al-Maya) and 9 Hindustani ragas (Yaman, Bhairav, Khamaj, Todi, Marwa, Bhupali, Malkauns, Desh, Mohanam) learn the same way from their own music. The other modes (Arabic, Greek, Balkan, Caucasus, Carnatic ...) play by the rules of their tradition. Only these counts are inside the plugin, no melody of the recordings (sources: **⚙ Settings → About and credits**). 6/8 styles take their bar rhythms from Persian 6/8 songs. The last phrase ends where that music ends the mode. Each Persian style also starts in the mode it is usually played in (Baba Karam in Homayun, Gilaki in Dashti, Persian pop in Shur ...), and Reng and Zarbi 2/4 have their own bar rhythms, learned from the radif. The modes were checked against the same data: Segah has A-koron (500), Bayat-e Esfahan the raised seventh (1100), Abu-Ata leans on the third, Dashti and Afshari rest on the fifth and the fourth, Turkish Saba's fourth is 430. Some modes have a **moving degree** that sounds higher going up than coming down: Hijaz's sixth (850 / 800), Hicaz's sixth, the seventh of Hicazkar, Nihavend and Rasd, and Ni in Khamaj and Desh. The next note decides, so you write it as one degree.
6. **Dance and song styles play like songs.** Baba Karam, Bandari, Persian Pop, Shesh-o-Hasht and the Kurdish, Lori, Khorasani, northern and Sufi dance styles don't play radif phrases. Their lead plays one short motif per bar, on a rhythm measured in dance songs. The motif comes back bar after bar, the same or a little changed, in 4-bar forms (AABA, ABAB ...), and its moves come from songs in that scale. Now and then a lower neighbour is played a semitone under the note (the G# under A of Baba Karam). A loop ends where the songs end a 4-bar block; the Ending section brings it home. Here **Complexity** only changes the ornaments. Classical styles (Chaharmezrab, Reng, Pish-daramad, Zarbi) keep the radif phrases.

| Tradition | Modes |
|---|---|
| Persian | Shur, Abu-Ata, Bayat-e Tork, Afshari, Dashti, Homayun, Bayat-e Esfahan, Segah, Chahargah, Mahur, Rast-Panjgah, Nava |
| Arabic | Rast, Bayati, Sikah, Hijaz, Saba, Nahawand, Ajam, Kurd, Huzam, Nikriz, Hijazkar, Suznak |
| Maghreb | Hijaz (Maghreb), Gnawa pentatonic, Raml al-Maya, Rasd, Sika (Maghreb) |
| Turkish | Rast (makam), Ussak, Huseyni, Muhayyer, Hicaz, Hicazkar, Nihavend, Kurdi, Saba (makam), Karcigar |
| Balkan | Major, Minor, Harmonic minor, Hijaz (Balkan), Romanian minor, Double harmonic, Mixolydian |
| Greek | Hitzaz, Hitzazkiar, Ousak, Kiourdi, Sabah, Rast (dromos), Nikriz (dromos) |
| Caucasus | Rast (mugham), Shur (mugham), Segah (mugham), Chahargah (mugham), Armenian minor |
| Central Asia | Buzruk, Rost, Navo, Dugoh, Segoh, Iroq |
| Indian | Yaman, Bhairav, Bhairavi, Kafi, Khamaj, Asavari, Todi, Marwa, Bhupali, Malkauns, Durga, Desh, Kalyani, Mohanam, Shankarabharanam, Mayamalavagowla |
| Modern | Phrygian dominant, Harmonic minor (pop), Minor (pop), Major (pop), Double harmonic (pop) |

## Section, cycles, complexity

The same as Karvan Drum, for a melody: **Groove** (phrases that ask and answer), **Variation** (busier, higher), **Fill** (the last cycle ends in a run that lands home), **Break** (one long note, then a run back in), **Intro** (accompaniment and drone first; the lead comes in with long, sliding notes, like a *taqsim* or an *alap*), **Ending** (a cadence to the stop note, everyone together, then silence). **Cycles** 1, 2 or 4, and **Complexity** (more notes, ornaments and sequences; in the modes with learned phrases, below 0.3 they move in quarters, above in eighths). Use the same style and section as the Karvan Drum next to it, and both follow one cycle.

## Ensemble lanes

One lane per part: time across, **scale degrees** up (the tonic rows are lit, a faint line marks the shahed). Notes are bars; a small letter on a bar is its ornament. Pick a tool under the lanes and paint:

| Tool | What it does |
|---|---|
| **Note** | Click a degree. Drag right to hold it longer, up or down (on its own step) for another degree. **Shift** or **Soft**: a soft note. |
| **Chord** | The degree with the mode's 3rd and 5th above (for the accompaniment). |
| **Hold** / **Rest** | The note before goes on / silence. **Alt** or **right-drag** paints rests with any tool. |
| **Plain** | Takes the ornament off a note. |
| **Grace**, **Trill**, **Mordent**, **Slide**, **Tremolo**, **Chrom** | Puts that ornament on the note under the mouse. A slide is a pitch bend from the degree below. Chrom plays the note a semitone under the degree above (a chromatic lower neighbour). |

Notes are degrees of the mode, so they always stay in it; change the mode and the same melody sounds in the new one. When the transport is stopped you hear each note you paint.

## Feel, tools and output

| Control | Description |
|---|---|
| **VELOCITY**, **HUMAN** | As in the other devices. Soft notes play at 62 %. |
| **ORNAMENTS** | How many of the written ornaments play: 0 = plain notes. The same ones on every pass. |
| **SWING** | Swing of this pattern. |
| **GATE** | Note length: 100 % = legato. |
| **SPEED** | Notes per beat of trills and tremolos. |
| **Generate**, **Vary** | Write the melody again with a new variation / change a few notes and ornaments (the phrase ends stay). |
| **Output…** | **Quarter tones (pitch bend)** on or off (off: the nearest semitone, for synths without pitch bend), the synth's **bend range** (it must match; most use 2), **Split channels** (on by default: lead on the device channel, second voice +1, accompaniment +2, bass +3; pitch bends need their own channel) and the **octave** of each part. |
| Edit… menu | Copy / Cut / Paste, Clear, Shift, **Up / Down a Degree**, Vary, Write Again (undo your edits), Mode and Instruments of the Style. |

**Save .mid** and **Drag MIDI** export one pass with the pitch bends. On the timeline: volume, velocity, ornaments, swing, humanize, gate, key, octave and mute.

**Tip for MPC Beats**: put each part on its own track (channels 1–4) with a keygroup program whose pitch bend range matches **Output… → bend range**.
