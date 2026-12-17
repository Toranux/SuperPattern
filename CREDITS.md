# Credits

## Learned melodies (Karvan Melody)

Karvan Melody's learned leads come from **MelodyLab**, a separate research project. MelodyLab measured these corpora and
turned what it found into counts: moves from each note, cadences, phrase shapes, note lengths, rests, bar rhythms, song forms.
Only those counts are in SuperPattern (`Source/KarvanPhraseModels.cpp`). No melody or phrase of these sources is stored or
copied. In the app: **Settings → About and credits**.

| Source | What we learned from it | Licence |
|---|---|---|
| [Radif Corpus](https://zenodo.org/records/16270318) (M. Kanani, S. O'Leary, J. McDermott; arXiv 2507.10456) | Mirza Abdollah's radif in D. Talai's notation, all 13 dastgahs | CC BY 4.0 |
| [ShourCorpus](https://github.com/maziarkanani/ShourCorpus) (M. Kanani) | Dastgah Shur, radif of Mirza Abdollah | data CC BY 4.0, code MIT |
| [IRMA dataset](https://github.com/SepiSha/irma-dataset) (Iranian Radif MIDI Audio) | radif of Mirza Abdollah (instrumental) and Mahmoud Karimi (vocal) | CC BY-NC 4.0 |
| [iranian-midi.com](https://iranian-midi.com/iranianmidi.html) | fan arrangements of Persian songs: 6/8 and 2/4 phrasing, motifs, song form | songs copyrighted, arrangements by fans |
| [SymbTr](https://github.com/MTG/SymbTr) (M. K. Karaosmanoğlu, MTG) | Turkish makam scores | CC BY-NC-SA 4.0 |
| [SymbTr phrase segmentation dataset](https://github.com/MTG/makam-symbolic-phrase-segmentation-dataset) (MTG) | phrase boundaries in makam music | CC BY-NC-SA |
| [Arab-Andalusian music corpus](https://zenodo.org/records/1291776) (MTG, CompMusic; scores by Amin Chachoo) | Moroccan nawbas | CC BY-NC 4.0 |
| [Arab-Andalusian metadata](https://zenodo.org/records/1299215) (MTG) | tab', nawba and form of each recording | CC BY 4.0 |
| [DiArMaqAr](https://github.com/Music-Intelligence-Lab/DiArMaqAr) (Music Intelligence Lab) | Arabic maqam theory (notes up and down, ghammaz) | none stated |
| [Indian Art Music Raga Recognition Dataset, features](https://zenodo.org/records/7278506) (CompMusic, MTG; Gulati et al.) | pitch tracks of Hindustani ragas | CC BY 4.0 |

## Framework

Built with [JUCE](https://juce.com). See [LICENSING.md](https://github.com/Toranux/SuperPattern/blob/main/LICENSING.md).
