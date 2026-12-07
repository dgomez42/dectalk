# Canadian DECtalk 4.99

This tree builds the US English engine as a Canadian DECtalk. `CANADA` is on by default in
`src/dectalkf_klsyn.h` (build with `NO_CANADA` for the American voice). Everything in
[DT499.md](DT499.md) applies (user-guide voices, 4.0 intonation and timing, exact A = 440 singing,
smooth glides, DEC phoneme input, head-size fixes); on top of that:

| Part | Where | What |
|---|---|---|
| Phoneme tables | `ph/p_us_rom_460r8_both.c` (`VOICE_ROM_460R8_BOTH`) | DECtalk 4.60 R008, male and female. |
| Dictionary | `dic/Dic_us.txt` | The Canadian dictionary: Canadian spellings (colour, centre, kilometre, favour ...), Canadian places and words (Etobicoke, Iqaluit, toque, eavestrough ...), and the Canadian vowel raising written into the entries (about = xb'^ut, ice = '^is, nice = n'^is). Builds the approved Canadian `dtalk_us.dic` exactly, plus 77 US place names. |
| Letter Z | `include/usa_type.tab` | "zed". |
| Canadian raising | `lts/ls_util.c` | The "ow" diphthong (AW) before a voiceless consonant becomes AH + UW for words the dictionary doesn't have: out, house, south, shout, couch, doubt; not houses, loud or cow. |
| Text normalization | `api/canada_norm.c` (called from `TextToSpeechSpeak`) | Postal codes (K1A 0B1 read letter by letter, A as "eh", Z as "zed"), provinces after a comma (", ON" = Ontario), metric units (km, km/h, kg, L, mL, cm, kPa, °C ...), ISO dates (2026-11-18 = November 18, 2026), highways (Hwy 401 = Highway 4 oh 1), C$ / CAD, Ste. = Saint. Text inside [ ] is left alone. |
| Language | `api/ttsapi.c` | Reports "CA: Canadian English". |
