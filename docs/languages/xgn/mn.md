# Mongolian (Khalkha)

The `mn` voice reads Khalkha Mongolian, the standard language of Mongolia, written in
the Mongolian Cyrillic alphabet (а–я plus ө ү). There is one voice; for a female voice use the
standard variants, e.g. `espeak-ng -v mn+f3` (`mn+f1` … `mn+f5`, `mn+m1` … for other male voices).
Inner Mongolian varieties and the traditional script are not covered.

Pronunciation follows two references. The phonemes of a word are WikiPron's Khalkha
transcriptions: where WikiPron spells a pattern in more than one way, the voice follows the
majority, and `--ipa` prints WikiPron's broad symbols (б [p], т [tʰ]; г [k], but [ɣ] between
vowels after a short vowel and [ɢ] before a dropped final а о у) even where the sound is more
specific. Some labels follow WikiPron where the sound was chosen by ear: е [ʲɵ] after a consonant
and [jɵ] after the glide, ёо [ɔː], дд [t͉t], р [r̥] before т ч ц к п and at a word end. The sounds are fitted to Khalkha read speech (the mbspeech narrator,
Common Voice and FLEURS speakers), measured in context: the speakers' recordings and the voice's
output are segmented by the same forced aligner, and each sound's duration, level, spectrum
and voicing is compared by position and neighbours. Published phonetic studies (below) decide
where the speakers are too few. Earlier blind listening rounds by a native Khalkha speaker
shaped the voice before this.

## Files

| File | Contents |
|---|---|
| `espeak-ng-data/lang/xgn/mn` | voice: pitch, speed, formant scaling, tone, breath noise, harmonic phases, tunes |
| `src/libespeak-ng/tr_languages.c` | translator options (`case L('m', 'n')`) |
| `src/libespeak-ng/wavegen.c`, `voices.c` | the voice attributes `hfnoise` and `pulse` (see [voices](../../voices.md)) |
| `dictsource/mn_rules` | spelling-to-phoneme rules |
| `dictsource/mn_list` | numbers, symbols, frequent words, abbreviations, acronyms |
| `dictsource/mn_emoji` | emoji and symbol names |
| `phsource/ph_mongolian`, `phsource/mongolian/` | phoneme definitions and their spectra |
| `phsource/intonation` | the tunes `s_mn c_mn q_mn e_mn` (statement, comma, question, exclamation) |

## Vowels

Khalkha has seven short vowels, their long counterparts, and diphthongs.

| Letter | Phoneme | IPA | Notes |
|---|---|---|---|
| а | `a` | a | back |
| о | `O` | ɔ | back |
| у | `U` | ʊ | back |
| э | `e` | e | front |
| ө | `8` | o | front |
| ү | `y` | u | front |
| и | `i` | i | neutral |
| аа оо уу ээ өө үү ий ы | `a:` … `i:` | aː … iː | doubled letters and ий are long; ы is long [iː] in the first syllable, short after it |
| иа иу, final ио | `i^a:` … | i̯aː … | glide + long vowel (ангиа, хорио); the glide has its own [j] frames (`j_j`), since the vowel's start replaces й's |
| ай | `aI` | ɛː | a steady long fronted vowel (WikiPron; Svantesson et al. 2005) |
| ой уй эй үй | `OI UI eI yI` | | vowel + й, gliding toward [i] |

- **Vowel harmony.** Back vowels carry `isFlag2`, front vowels `isFlag1`, и is neutral. The
  rules and phoneme definitions use these flags to choose consonant variants, such as the two
  kinds of г.
- **Reduced vowels.** Unstressed short vowels after the first syllable become the shorter,
  centralised `#` forms (`a#`, `e#`, …). A written final short vowel after б г м н т х is not
  pronounced (дарга [tark]), also after a diphthong (тайга [tʰɛːk], хойно [xɔin]); after other
  consonants it stays (WikiPron's majority per consonant). After a vowel, a final я е ё is only
  the glide (гуя [kʊj], хөөе [xɵːj]); after и it keeps its vowel (-ие).
- **Voluntative.** A final -ъя -ье -ъё is [iː] (явъя [jawiː], хэлье [xeɮiː]).
- **Fronting before palatalised consonants.** а and о before a consonant with ь are fronted
  (`&`, `O&`), as in хань.
- **Durations** follow the narrator: first-syllable short vowels about 60 ms, long vowels about
  120 ms, reduced vowels about 40 ms. A vowel directly before a pause is about 1.7 times as long
  (`length_mods_mn` in `setlengths.c`): long vowels about 170 ms.

- **Formants and edges.** Every vowel is three pieces (files in `phsource/mongolian/ve/`): a start chosen by the sound
  before it (`VowelStart`), a held centre, and an ending chosen by the sound after it (`VowelEnding`), in a procedure
  `edges_<vowel>` per vowel. Neighbours are grouped into labial, coronal, lateral, rhotic, palatal and dorsal
  consonants, vowels and pause; groups whose effect on a vowel sounds alike are merged. The frame values were fitted to
  the narrator through the wave generator's own peak formula (`PeaksToHarmspect`, the mn voice's peak shape). After
  м н ң нь л й w the consonant's own start file keeps its murmur and ends in a short release and the fitted onset of the
  vowel type, instead of a 45 ms crossfade into the vowel centre. Some endings depend on the consonant itself: before в
  and р, and у before a back г, whose F2 falls to about 660 Hz as the narrator's does.
- **Joins.** Words run together without audible silence: the word boundary (`phoneme _|`) is 1 ms long. It stays
  before a vowel-initial word too, so that the previous word's vowel does not colour the new one. The closures of
  п т к ц ч fade out over about 60 ms after a voiced sound, with the speaker's breath in them, as the narrator's do
  (`fading_closure`). A back г keeps its voicing through the closure without the breath (`breathless_fading_closure`).
  After a nasal, ц ч т have a silent closure (`tsN`, `tShN`, `tN`, set by the nasal): with a fading closure 10 цагт
  was heard as 10 загт.
- **Mixed bursts.** espeak repeats a sound file that is mixed into a spectrum (`addWav`) when the file is shorter than
  the sound, which turns a short burst into steady noise. The burst files of б д г end in 150 ms of silence, so they
  play once.

## Consonants

Stops and affricates contrast aspiration, not voicing: б д г з ж are voiceless unaspirated
(or weakly voiced between vowels), п т к ц ч are aspirated.

| Letter | Realisation in the voice |
|---|---|
| г | Uvular [ɢ] in back-vowel words, velar [ɡ] in front-vowel words. Voiceless unaspirated after a pause and at the end of a word, voiced between vowels. Before т ч ц с ш it is a fricative (`xg`, written [k] as WikiPron writes every г): like х before т, short and without closure before ч ц с ш. Phonemes `G G2 G3` (uvular) and `g1 g2 g3` (velar), chosen by harmony and position. At a word end г ends in a burst at 1.5–2.5 kHz (`g_burst`), lower after о у (`g_burst_round`), as the narrator's; before a vowel-initial word it stays a stop. |
| д | Unaspirated [t] with a voiced closure, also word-initially inside a phrase. Before a consonant or a word end it is 45 ms long and ends in a short, late burst. Before a pause it ends in release noise (`d_burst_final`), its cue there: with only a short burst it was heard as н. After a consonant at a word end inside a phrase the release is short (`d_burst_after_sonorant`), as the narrator's 10 ms. |
| з, ж | Voiceless unaspirated affricates [ts], [tʃ], their closure voiced and their noise shaped like the narrator's. з has 45–55 ms of frication in every position (`z_long`). ж before a vowel has its own fitted noise (`tsh_pre`), before a consonant, also one in the next word, the first 55 ms of `ustop/tsh` (`tsh_mid`), and a word-final ж is devoiced. |
| ц, ч | Aspirated affricates, their noise shaped like the narrator's; ц carries aspiration at 0.8–3.5 kHz, about 10 dB above з's. |
| т | Aspirated, with the narrator's short release: about 20–30 ms of burst (`t_back`, `t_front`) and a little breath; a 57 ms release, the word-initial VOT of Ueta's speakers, was heard as ц. After р л the closure has no voice bar (breath, then silence) and the full release plays. At a word end after л м н р the release is 30–50 ms of breath (`ustop/t_`). |
| л | Lateral fricative [ɮ], mostly frication (Ueta 2022 found it voiceless or partly voiced in 81 % of tokens between vowels); 70 ms between vowels, shorter is heard as р. Voiced before д, voiceless before т; louder at a word end and before a pause. |
| р | A tap of about 20 ms between vowels. Before a consonant one tap and a short release (`r_tap_release`: 13 ms contact, 16 ms release), voiceless [r̥] before the aspirated т ц ч п к. At a word end a short, loud trill (55 ms). Noise at 1–3 kHz (`r_trill`) in every position: it is what makes р heard as р and not л. |
| в | Labial approximant [w̜] without frication. Before a vowel a 30 ms glide (`w`). Before a consonant inside a word a 60 ms fricative frame with breath; before another word a voice bar, as the narrator's 50–60 ms. Before a pause the vowel fades for about 60 ms, then a voiceless release of about 100 ms follows whose peak follows the vowel (`w_closing_*`, `w_release_*`), measured on 729 of the narrator's tokens. |
| н | [ŋ] before г к х and word-finally, [m] before б м п (also across words). Before a consonant the nasals [n ŋ m] are short before the aspirated т ц ч п к х с ш and long before the others (Ueta 2020). |
| х | Velar fricative [x], 100 ms at a word start, 68 ms inside a word and 88 ms at a word end, as the narrator's. Its noise is the base x_ku equalised in 1 kHz bands to the narrator's (2–5 kHz +9 dB), then levelled in 5 ms steps: a bump before the vowel sounded like a г release. |
| с, ш | With the narrator's noise peaks (about 6.3 kHz and 5.4 kHz). |
| й | Darker and shorter than the base palatal glide, fitted to the narrator. |
| ь | Palatalises the consonant before it; a silent final и does the same. |

Doubled consonants in loanwords are single, and гг is one г. Loanwords keep the sound [je] for е
(Европ), while native word-initial е is [jɵ]; `--ipa` writes both [jɵ], as WikiPron does.

## Stress and intonation

Khalkha has no lexical stress. espeak's stress marks the first syllable of each word
(`STRESSPOSN_1L`), and the accent is a rise over the first two morae: after a short first vowel
the pitch peak is on the second syllable (`accent_mora_long_length`). A long first vowel
holds both morae and rises to the second syllable's pitch by itself.

- Front-harmony words are about 1.2 semitones higher than back-harmony words (`front_harmony_pitch_raise`).
- A short pause follows words that end a clause: converbs in -аад -ээд -оод -өөд, the conditional -вал -вэл, бол, нь,
  ба, болон, бас, но, тэд.
- Pauses at punctuation are 145 % of espeak's (`clause_pause_percent`), toward the narrator's: he pauses about
  340 ms at a comma, where espeak has 250.
- First syllables carry almost no extra loudness, and the last word of a sentence fades, as the narrator's does
  (`final_word_amp`: its first vowel to 72 % of the amplitude, later vowels to 38 %). Before a comma and after "?"
  it fades much less (85 % and 73 %). The loudness follows the punctuation, not the tune: a question marked only by
  its particle fades like a statement.
- Statements fall.
- Yes/no questions rise at the end, also without "?" when the clause ends with уу, үү, юу or
  юү (`question_particles`).
- Content questions with вэ or бэ fall like statements, even with "?"
  (`statement_tune_particles`).

## Numbers

Number reading uses several options that only `mn` sets (see `translate.h`).

| Input | Reading | Mechanism |
|---|---|---|
| 5 км, 21 цагт | таван километр, хорин нэгэн цагт | `NUM2_ATTRIBUTIVE`: the last unit takes its attributive form (`_Ne`) before a noun; `_1ex` keeps a lone 1 as нэг |
| 5 юм, 3 дугаар | тав юм, гурав дугаар | `attributive_stop_words`: particles keep the plain form |
| 5-аас, 10-нд, 20-иод | таваас, арванд, хориод | case endings after a hyphen pick the stem (`_Nv`, `_Nd`, `_Ni`, `_Nu`) |
| 3-р, XXI зуун | гуравдугаар, хорин нэгдүгээр | `ordinal_indicator`, Roman ordinals; `NUM2_ROMAN_SINGLE_NATIVE` for V сар |
| 10-15 хоног | арваас арван таван хоног | `NUM2_RANGE_FROM` (`_Nfr`) |
| 18:27 цагт | арван найман цаг хорин долоон минутад | `NUM2_CLOCK` with `_min_<word>` entries |
| 7,4 хувь | долоо аравны дөрвөн хувь | `NUM2_COMMA_DECIMAL`, `NUM_DFRACTION_6` with `_0Z1`–`_0Z5` |
| 2020.09.01-ний | хоёр мянга хорин оны есдүгээр сарын нэгний | `NUM2_DATE_DOTS` |
| 192.000, 3.800 гаруй | зуун ерэн хоёр мянга, гурван мянга найман зуу гаруй | `NUM2_DOT_THOUSANDS`; one group before хувь or a scale word stays a decimal |
| 03 дугаар | гурав дугаар | `NUM2_NO_LEADING_ZERO` |
| 99112233, 9911-2233 | ерэн ес арван нэг хорин хоёр гучин гурав | `NUM2_PHONE_PAIRS`: an 8-digit number starting with 7, 8 or 9 is a phone number, read in pairs |
| 1/2 | хоёрны нэг | `(1 / 2)` list entries; `NUM2_DIGIT_ENTRY_WHOLE` keeps them off 24/7 |
| 120 м2 | зуун хорин метр квадрат | unit entries in `mn_list` |

## Text conventions

- **Acronyms.** The most frequent acronyms in Mongolian news are read as their full names
  (УИХ → Улсын Их Хурал). A written case ending agrees with the full name's last word, so it
  is read after the name. Where the ending changes that word's stem, a two-word entry gives
  the inflected name: `(уих ын)` Улсын Их Хурлын, `(ану д)` Америкийн Нэгдсэн Улсад. The
  phonemes of these entries are the voice's own reading of the full name. Regenerate them
  after changing phonemes or rules.
- Acronyms said as words (МАН, АН, НӨАТ, МИАТ) need no expansion. Other all-capital words are
  spelled with the letter names when short, or when they start with two consonants
  (`spell_caps_cluster`), since no native word does. Latin capitals (COVID) are read as English.
- **Slashes.** A slash between two letters or two digits is read (м/с, 1/2). At a word edge it is
  a bracket and is silent (/2020.10.15/). Between a letter and a digit, as in document numbers
  (А/174), it is silent too.
- **Quotes and brackets** before a hyphenated ending ("коронавирус"-ийн, (АНУ)-ыг) do not cause a pause.
- **Variant letters.** й and ё typed with combining marks, and the Cyrillic fita ѳ typed for ө,
  are normalised in the `.replace` section of `mn_rules`.

## Voices

- `mn`: `pitch 36 168`, a median of about 140 Hz over read sentences. The first pitch number also scales the F2
  targets of the consonant–vowel transitions (`Vowelin`, `Vowelout`), to 86 % at 36.
- `speed 66`: a little slower than the narrator's articulation rate (`speed 74`, 13 sounds per second without
  pauses), which a native listener found too fast. The narrator also pauses more, at a third of all word junctions.
- `tone` shapes the voiced spectrum toward the narrator's vowel bands: weaker at 1–2.5 kHz and much stronger
  above 3 kHz than espeak's default.
- `hfnoise` adds breath noise above 3.5 kHz that is loudest at the start of each pitch period, as the narrator's
  breath is; steady noise was heard as a second, whispering voice. There is no `breath`: its noise made the voice
  harder for a recognizer to read.
- `pulse 100` spreads the harmonics above 1 kHz over each period. In phase they made a click every period, heard
  as a buzz (about 1150 clicks a minute against the narrator's 377; 440 with `pulse 100`).
- Female and other male voices come from the standard variants (`mn+f1` … `mn+f5`, `mn+m1` …), as for
  every other language.

## Tests

- `tests/language-numbers-cardinal.test`: number readings.
- `tests/language-pronunciation.test`: words, loanwords, acronyms and text conventions.
- `tests/language-phonemes.test`: audio hashes of the phoneme inventory and of question
  intonation, for `mn`; `language-pronunciation.test` also checks the `mn+f3` variant.

When changing Mongolian, also check that no other language's output changes. The engine
options above are only enabled for `mn`.

## References

- Svantesson, Tsendina, Karlsson, Franzén (2005). *The Phonology of Mongolian*. Oxford University Press.
- Ueta (2018, 2024): VOT of Khalkha stops and affricates; devoicing of short vowels.
- Ueta (2020), *Northern Language Studies* 10: VOT and nasal durations before strong and weak
  consonants, six male Khalkha speakers from Ulaanbaatar.
- Ueta (2022): voicing of the lateral л; voiceless or partly voiced in 81 % of 67 tokens between vowels.
- WikiPron (Lee et al. 2020), Khalkha Mongolian broad transcriptions: the reference for the
  phonemes of each spelling pattern.
- Leipzig Corpora Collection, Mongolian news 2020 (100K sentences): the frequency counts behind
  the number, acronym and text rules.
