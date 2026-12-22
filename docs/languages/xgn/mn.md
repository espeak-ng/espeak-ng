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
| `espeak-ng-data/lang/xgn/mn` | voice: pitch, speed, formant scaling, tunes |
| `src/libespeak-ng/tr_languages.c` | translator options (`case L('m', 'n')`) |
| `dictsource/mn_rules` | spelling-to-phoneme rules |
| `dictsource/mn_list` | numbers, symbols, signs that stand for a word (° № ₮ − ± ½), frequent words, abbreviations, acronyms |
| `dictsource/mn_emoji` | emoji names; not compiled with `USE_EMOJI=OFF`, so nothing that running text needs is kept here |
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
| аа оо уу ээ өө үү ий ы | `a:` … `i:` | aː … iː | doubled letters and ий are long; ы is long [iː] in the first syllable |
| ы after the first syllable | `i2` | i | written [i] as in WikiPron, but held like ий there, not reduced: speakers hold it 70 ms in -ын -ыг (ий 60 and 90 ms, a reduced vowel 30–40 ms) |
| иа иу, final ио | `i^a:` … | i̯aː … | glide + long vowel (ангиа, хорио); the glide has its own [j] frames (`j_j`), since the vowel's start replaces й's |
| ай | `aI` | ɛː | a steady long fronted vowel (WikiPron; Svantesson et al. 2005) |
| ой уй эй үй | `OI UI eI yI` | | vowel + й, gliding toward [i] |

- **Vowel harmony.** Back vowels carry `isFlag2`, front vowels `isFlag1`, и is neutral. The
  rules and phoneme definitions use these flags to choose consonant variants, such as the two
  kinds of г.
- **Reduced vowels.** Unstressed short vowels after the first syllable become the shorter,
  centralised `#` forms (`a#`, `e#`, …). A written final short vowel after б г м н т х is not
  pronounced (дарга [tark]), also after a diphthong (тайга [tʰɛːk], хойно [xɔin]); after other
  consonants it stays (WikiPron's majority per consonant). A final о is dropped only after о (бодно, хонго):
  after another vowel the word is a loanword and keeps it (манго, казино, авто). After a vowel, a final я е ё is only
  the glide (гуя [kʊj], хөөе [xɵːj]); after и it keeps its vowel (-ие).
- **Voluntative.** A final -ъя -ье -ъё is [iː] (явъя [jawiː], хэлье [xeɮiː]).
- **Fronting before palatalised consonants.** а and о before a consonant with ь are fronted
  (`&`, `O&`), as in хань.
- **я after м н** (мянга, мягмар, нягт, нярав) is one front vowel that opens (`&^`), with no й between: speakers
  release the nasal straight into it, its second formant at 2000 Hz at the release and 1700 Hz 80 ms later (that
  of their на is at 1300 Hz; 85 speakers, 112 tokens). Said as a nasal, a й of 60 ms and a back а, a recognizer
  wrote 44 of the voice's 56 such words without the nasal (мянга as янга) and 1 right; now it writes 16 right and
  the right nasal in 42 (the speakers' own recordings: 43 and 52). Long яа after м н (няалдах) is rare (no token
  in 1219 sentences) and keeps the й.
- **Durations** follow the narrator: first-syllable short vowels about 60 ms, long vowels about
  120 ms, reduced vowels about 40 ms. A vowel directly before a pause is about 1.7 times as long
  (`length_mods_mn` in `setlengths.c`): long vowels about 170 ms.
  Three lengths follow the male Common Voice and FLEURS speakers instead: reduced vowels are a quarter longer
  (а a half), because at this voice's slower tempo they were short for their neighbours, ээ inside a word is
  1.5 times э (it was 1.24 times; those speakers have 1.8), and the vowel that ends a one-syllable word: the и of
  би чи is 110 ms (43 Common Voice speakers hold it 100 and 80 ms; fitted to the narrator's 300 ms it was 226 ms,
  longer than the ий of бий), the э of вэ бэ 120 and 170 ms (speakers 110 and 170 ms; it was 76 and 126 ms).
  м and н at a word start are 80 and 90 ms (they were 110 and 125 ms): 85 speakers hold м before a vowel 80 ms and н
  60 ms, at a word start as after a vowel (840 and 2100 tokens). н at 70 ms cost a recognizer words (15.4 % of the
  letters of 100 sentences wrong against 14.8 %), so it stays at 90.

- **Formants and edges.** Every vowel is three pieces (files in `phsource/mongolian/ve/`): a start chosen by the sound
  before it (`VowelStart`), a held centre, and an ending chosen by the sound after it (`VowelEnding`), in a procedure
  `edges_<vowel>` per vowel. Neighbours are grouped into labial, coronal, lateral, rhotic, palatal and dorsal
  consonants, vowels and pause; groups whose effect on a vowel sounds alike are merged. The frame values were fitted to
  the narrator through the wave generator's own peak formula (`PeaksToHarmspect`, the mn voice's peak shape). After
  м н ң нь л й w the consonant's own start file keeps its murmur and ends in a short release and the fitted onset of the
  vowel type (after л the release is no louder than that onset: louder, it was a click), instead of a 45 ms crossfade into the vowel centre. Some endings depend on the consonant itself: before в
  and р, and у before a back г, whose F2 falls to about 660 Hz as the narrator's does. Long у alone is not the
  narrator's: his first formant there is 331 Hz, the median of 72 male Common Voice speakers is 428 (FLEURS 446), and
  the pieces of `u_long` have their first peak at 380 Hz (it was 324; measured at the centre 345, not 324). A speech
  recognizer then wrote уу in a first syllable right 76 % of the time instead of 70 on the development sentences and
  81 % instead of 68 on sentences of other speakers, and үү as often as before. Moving every vowel to
  those speakers' medians made the recognizer worse (15.5 % of letters wrong became 17.1 %).
  Where the same words spoken by the male Common Voice and FLEURS speakers and by the narrator all bend a formant
  another way than the merged piece does (at least 35 Hz in each group and 70 Hz on average, 25 word pairs or more),
  that neighbour has a piece of its own, the merged piece moved by the measured gap: а after г к (second formant
  129 Hz lower in the vowel's first quarter), а and о next to ж ч ш, а before м and л, ээ ий үү after р, and others.
  Over the 215 measured pairs of vowel and neighbour the mean gap in the second formant fell from 72 to 49 Hz. After
  б the vowel is measured from the end of б's own 30 ms glide, and only у changed there: its start now holds the
  vowel's centre, because the shared start first swung the second formant 546 Hz the wrong way. The reduced а was as
  open as a full а (first formant 682 Hz); male speakers' is 480 Hz, and its pieces now have it there.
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
| г | Uvular [ɢ] in back-vowel words, velar [ɡ] in front-vowel words. Between vowels the back г has a clear release (`q_once`): with a weak one it was heard as б (дагуу). The releases have 8 to 11 dB less noise above 3 kHz than espeak's (`q_burst`, `q_burst_round`, `q_once`, `g_burst`): the strongest 20 ms of speakers' г lies 24 to 34 dB under their vowels above 2.5 kHz, and the unfiltered releases, 7 to 11 dB over that, were heard as a noise behind the voice. After р л н в the voice does not go silent before г, as speakers do not. In a front word between voiced sounds (`g2`) it has no closure at all: speakers' г there is a continuant 5 dB under the vowels, and with a closure that dipped 19 dB a recognizer wrote д (47 times in 200 sentences, 11 without it). Voiceless unaspirated after a pause and at the end of a word, voiced between vowels. Before т ч ц с ш it is a fricative, written [k] as WikiPron writes every г. Before т (`Gx`) it is a lesser х, as speakers': the voice dies away into noise that is 6 dB weaker than х before т and ends 20 ms sooner, and the closure of т is longer; with noise as long as х's and 3 dB under it, гт was heard as хт. Before ч ц с ш (`xg`) it is short and without closure. Phonemes `G G2 G3` (uvular) and `g1 g2 g3` (velar), chosen by harmony and position. At a word end г ends in a burst at 1.5–2.5 kHz (`g_burst`), lower after о у (`g_burst_round`), as the narrator's; before a vowel-initial word it stays a stop. That burst is as loud as the 85 speakers' word-final г (its strongest 20 ms 29 dB under the vowel above 2.5 kHz); 6 dB louder it was a click after the word. |
| д | Unaspirated [t] with a voiced closure, also word-initially inside a phrase. Before a consonant or a word end it is 45 ms long and ends in a short, late burst. Before a pause it ends in release noise (`d_burst_final`), its cue there: with only a short burst it was heard as н. After a consonant at a word end inside a phrase the release is short (`d_burst_after_sonorant`), as the narrator's 10 ms. After a voiceless consonant (`d0`) the closure is 48 ms: at 16 ms the д of очихдоо was lost after х. The release of `d0`, which also starts a sentence, lies 17 dB under the vowel above 2.5 kHz (speakers' word-initial д 20 dB); it was 5 dB under, a click. After a pause that release is 7 ms long with the vowel right after it (`d_release`), as speakers' 6–10 ms: the engine plays any sample for 20 ms at least and looped the short burst into 21 ms of noise, as long as the release of т. |
| з, ж | Voiceless unaspirated affricates [ts], [tʃ], their closure voiced and their noise shaped like the narrator's. з has 45–55 ms of frication between vowels and before a pause (`z_long`), and a shorter, quieter one (40 ms) at a word start and next to a consonant: as strong as between vowels it was heard as ц (зургаан as цургаан). ж before a vowel has its own fitted noise (`tsh_pre`), before a consonant, also one in the next word, the first 55 ms of `ustop/tsh` (`tsh_mid`), and a word-final ж is devoiced. |
| ц, ч | Aspirated affricates, their noise shaped like the narrator's; ц carries aspiration at 0.8–3.5 kHz, about 10 dB above з's. |
| т | Aspirated, with the narrator's short release: about 20–30 ms of burst (`t_back`, `t_front`) and a little breath; a 57 ms release, the word-initial VOT of Ueta's speakers, was heard as ц. Before a vowel after a voiced sound the closure fades for 116 ms with breath (`t_vbar_after_voiced`): speakers' voice ends 115 ms before the vowel, and at 86 ms т was heard as д more often. After р л the closure has no voice bar (breath, then silence) and the full release plays. So it does at a word start before а о у (30 ms; speakers' т after a pause has 17–39 ms to the voice): with the 22 ms release a recognizer wrote д for it 35 times of 167, 9 with the full one. In front words and inside words the short release stays: longer there, т was written з г к. At a word end after л м н р the release is 30–50 ms of breath (`ustop/t_`). A word-final release lies 15 dB under the vowel above 2.5 kHz and lasts 50 ms; speakers' lies 20 dB under and lasts 100 ms, and at 11 dB under the voice's was a click. |
| п | Aspirated [pʰ]. Before a vowel its release is espeak's `ustop/p` with 6–11 dB less noise from 2 kHz up (`p_release`): the release of speakers' п has that much less there than the release of their т, and with the stock sample the two were alike. A recognizer then wrote п right 13 times of 36 instead of 7; it still often takes п for т. |
| к | Aspirated [kʰ], in loanwords. The noise of its release follows the vowel, as speakers' does: espeak's dark releases before а (`ustop/k_asp_a`, noise at 0.75–1.75 kHz) and before о у (`ustop/k_asp_u`, under 1.25 kHz), the bright one before э и. With the bright one before every vowel a recognizer took к for л or т; it now writes к right 38 times of 51 instead of 25. |
| л | Lateral fricative [ɮ], mostly frication (Ueta 2022 found it voiceless or partly voiced in 81 % of tokens between vowels); 70 ms between vowels, shorter is heard as р. Voiced before д, voiceless before т; louder at a word end and before a pause. лл between vowels is one voiceless friction, as 85 speakers' (105 ms against 80 for their л; inside it the noise above 2.5 kHz falls 4 dB at most): as two л its noise fell 14 dB after 40 ms and came back, a stumble that a recognizer wrote as гл (ажилладаг as ажигладаг). |
| р | A tap of about 20 ms between vowels. Before a consonant one tap and a short release (`r_tap_release`: 13 ms contact, 16 ms release), voiceless [r̥] before the aspirated т ц ч п к. At a word end and after a consonant (газраас, өдрийг) a short, loud trill of two contacts (55 ms): the single tap has no vowel to dip from there and was lost. Noise at 1–3 kHz (`r_trill`) in every position: it is what makes р heard as р and not л. |
| в | Labial approximant [w̜]. Before a vowel a 45 ms glide with friction noise (`w`), as speakers' в between vowels (50 ms, 3–7.5 kHz 26 dB under the vowel): the glide alone was heard as р when short and as м when long. Before a consonant inside a word a 60 ms fricative frame with breath. Before т ч ц с ш х it is mostly breath, as speakers' (9 dB under the utterance, half voiceless): as a murmur it was written м or р (гэвч as гэрч), right 45 of 70 times, 61 as breath. Before another word a voice bar, as the narrator's 50–60 ms. Before a pause the vowel fades for about 55 ms, after э и ү with its upper peak dropping to 800 Hz, then a short, dark voiceless release follows (`w_closing_*`, `w_release_*`): 85–105 ms, 32 dB under the vowel and falling from 500 Hz up, as speakers'. A release twice as long with a peak at 1–2.5 kHz was heard as х (цэнэглэгдэв). |
| н | [ŋ] before г к х and word-finally, [m] before б м п (also across words). Before a consonant the nasals [n ŋ m] are short before the aspirated т ц ч п к х с ш and long before the others (Ueta 2020). |
| х | Velar fricative [x] in front-vowel words, uvular [χ] in back-vowel words, and darker next to a rounded vowel: four noises (`x_front`, `x_back`, `x_front_round`, `x_back_round`), picked by the word's vowels. 100 ms at a word start, 68 ms inside a word and 88 ms at a word end, as the narrator's. The noises are one sample, the base x_ku equalised in 1 kHz bands to the narrator's (2–5 kHz +9 dB) and levelled in 5 ms steps (a bump before the vowel sounded like a г release), filtered to the median levels of the male Common Voice and FLEURS speakers for each kind (250 Hz bands at the centre of х, against the vowel before). One noise for every х was on average 5–7 dB from those levels, and 14 dB next to ө ү (20 dB too bright above 2.5 kHz); the four are within 1 dB. |
| с, ш | With the narrator's noise peaks (about 6.3 kHz and 5.4 kHz). сс between vowels is 1.4 times one с (speakers' 1.3 times, the narrator's 1.5); it was twice as long. |
| й | Darker and shorter than the base palatal glide, fitted to the narrator. |
| ь | Palatalises the consonant before it; a silent final и does the same. |

Doubled consonants in loanwords are single, and гг is one г; лл, сс, дд and нн between vowels are long. Loanwords keep the sound [je] for е
(Европ), while native word-initial е is [jɵ]; `--ipa` writes both [jɵ], as WikiPron does.

## Stress and intonation

Khalkha has no lexical stress. espeak's stress marks the first syllable of each word
(`STRESSPOSN_1L`), and the accent is a small rise over the first two morae: after a short first vowel
the second syllable is the higher one (`accent_mora_long_length`). A long first vowel
holds both morae and rises to the second syllable's pitch by itself.

The pitch follows 85 male speakers of Common Voice and FLEURS reading 1219 sentences, the pitch of each vowel
taken against the sentence's median vowel. A word rises about 1 semitone from its first vowel to its second. The
first word of a sentence is the highest (+1.2 semitones on its first vowel, +3.7 on its second), every next word
starts 1.5 lower than the word before ended, and a statement ends 3 under the median. A sentence moves 8.0
semitones between its 5th and 95th percentile (quartiles 6.3 and 10.0), the voice 6.8. An earlier tune rose 6
semitones into every second syllable and moved 13.4 in a sentence: a recognizer found word starts better with it,
a native listener heard it as waving.

The tunes sit at the speakers' height: the voice's median pitch over read sentences is 120 Hz, the speakers' 124
(it was 155). A recognizer wrote 13.9 % of the letters of 100 sentences wrong with the earlier tune, 16.2 % with
the calm one at the old height and 14.5 % at the speakers' height.

Inside a vowel the speakers' pitch falls 0.3 to 0.6 semitones from the first third to the last. The voice's first
vowels rise 0.45 and its later ones fall 1.1 (espeak lets every syllable without stress fall 9 pitch units and
start again above the next one). Both were tried the speakers' way and are left: with first syllables that fall
the recognizer wrote 17.1 % of the letters wrong, with the later syllables' fall narrowed to 4 units 17.0 %.

From word to word the pitch runs on (`word_gap` bit 6). espeak starts a voiced consonant after a pause 16 pitch
units under its vowel, and the 1 ms word boundary counted as a pause: at every word that begins with м н л в р й б
д г the pitch fell 4 to 10 semitones under the end of the word before and rose again (9.5 in Энэ юу вэ). Speakers'
м н л в р й after a vowel is as high as the vowel it leads into (0.0 semitones, 2505 tokens), after a fricative
0.7 over it; the voice's after a fricative was 3.3 under it and is 0.6 under. A recognizer wrote 15.5 % of the
letters of 85 sentences wrong with it and 14.8 % without (35 sentences better, 35 worse). After a real pause and
after a stop the rise stays: without it there too the recognizer lost one word start in six (words that begin with
м н л в р й right: 54 % with the rise, 45 % without).

From м н л р through й into the vowel (лянхуа, няалдах) the pitch has no dip (`sonorant_glide_onset`): the
voice's sonorant fell 4 semitones and its й rose 4 again, as espeak does for a sonorant that is not before a vowel;
speakers' pitch stays within 0.1 semitones from the sonorant through й into the vowel (112 tokens).

- Front-harmony words are 0.8 semitones higher than back-harmony words (speakers' 0.5 to 0.7; it was 2.5;
  `front_harmony_pitch_raise`).
- A short pause follows words that end a clause: converbs in -аад -ээд -оод -өөд, the conditional -вал -вэл, бол, нь,
  ба, болон, бас, но, тэд.
- Pauses at punctuation are 145 % of espeak's (`clause_pause_percent`), toward the narrator's: he pauses about
  340 ms at a comma, where espeak has 250.
- First syllables carry almost no extra loudness. The last word of a sentence keeps its loudness: faded as the
  narrator's (later vowels 11 dB down), a native listener heard the sentence end as lost.
- Statements fall.
- Before a comma the pitch stays level, and the next word starts a little higher.
- Yes/no questions do not fall at the end: the particle stays level with the word before it. They end 1.1
  semitones under the median, between the 16 speakers with such questions (2.0 under) and the narrator (0.3
  under). This also holds without "?" when the clause ends with уу, үү, юу or юү (`question_particles`).
- Content questions with вэ or бэ fall like statements, even with "?"
  (`statement_tune_particles`).
- A case ending written after a hyphen on a number, an acronym or a Latin-script word has no stress of its
  own (`unstressed_hyphen_endings`): 5-наас, АНУ-гийн, API-г.

## Numbers

Number reading uses several options that only `mn` sets (see `translate.h`).

| Input | Reading | Mechanism |
|---|---|---|
| 5 км, 21 цагт | таван километр, хорин нэгэн цагт | `NUM2_ATTRIBUTIVE`: the last unit takes its attributive form (`_Ne`) before a noun; `_1ex` keeps a lone 1 as нэг |
| 5 юм | тав юм | `attributive_stop_words`: particles keep the plain form |
| 115 дугаарт, 3 дугаар, 70 наслах | зуун арван тав дугаарт, гурав дугаар, дал наслах | `ordinal_word_parts` (дугаар, дүгээр) and the verb наслах: they follow a name, an ordinal or an age, not a count |
| 2020 гуравдугаар сар | хоёр мянга хорь гуравдугаар сар | the same option: a number before a word for an ordinal is a year or a name |
| А4 цаас, Ми-8 | а дөрөв цаас, ми найм | a number written onto a letter or hyphenated to a word is part of a name and keeps the plain form |
| "Учиртай гурван толгой"-1934 онд | … мянга есөн зуун гучин дөрвөн онд | before он such a number is a year and counts it |
| 5-аас, 10-нд, 20-иод | таваас, арванд, хориод | case endings after a hyphen pick the stem (`_Nv`, `_Nd`, `_Ni`, `_Nu`) |
| 3-р, XXI зуун | гуравдугаар, хорин нэгдүгээр | `ordinal_indicator`, Roman ordinals; `NUM2_ROMAN_SINGLE_NATIVE` for V сар |
| 10000-р, 10 000-р | арван мянгадугаар | the ordinal of a round number is on its scale word (`_0M1o` to `_0M4o`) |
| XX-XXI зуун | хориос хорин нэгдүгээр зуун | a range of Roman numbers, as `NUM2_RANGE_FROM` |
| ХIV зуун, ХХ-р зуун, Х зууны | арван дөрөвдүгээр зуун, хорьдугаар зуун, аравдугаар зууны | Roman numbers typed with the Mongolian letter Х (`InRomanNumberWithKha`): mixed with I V X, two or three Х, or one Х before зуун, in a range or with the ordinal ending (Х-р анги); elsewhere one Х is the letter (Х.Бат) |
| 10 –аас, 7 -р анги, 17- ны, 5т | арваас, долдугаар анги, арван долооны, тавт | an ending typed after a number, an acronym or a Latin word, a space and a dash (also the one letters т д н р г), after a hyphen and a space, or one letter (т д н р) typed onto the number, is read as after a hyphen (`number_ending_words`, which include the instrumental and comitative: 5 -аар, 50 -тай, USB -тэй); after a Mongolian word such an ending stays apart, as a text about grammar cites it (нь -ын) |
| "Эх орон"-36 хөтөлбөр | эх орон гучин зургаа хөтөлбөр | a number after a closing quote or bracket and a hyphen is not a minus (`JoinNumberOverClosingMark`) |
| 10-15 хоног, 10–15 хоног | арваас арван таван хоног | `NUM2_RANGE_FROM` (`_Nfr`); an en dash typed without spaces between numbers or letters is a hyphen |
| La–20-25% | La хориос хорин таван хувь | an en dash between a word and a range parts them |
| 18:27 цагт | арван найман цаг хорин долоон минутад | `NUM2_CLOCK` with `_min_<word>` entries |
| 1:100, 100:1, 1:3.5 | нэг харьцах зуу, зуу харьцах нэг, нэг харьцах гурав аравны тав | a digit against a hundred or more, or against a decimal, is a ratio (`mn_rules`): нэг зуу would be one hundred. A score (3:2, 101:99) stays two numbers |
| 7,4 хувь, 25000,5 төгрөг | долоо аравны дөрвөн хувь, хорин таван мянга аравны таван төгрөг | `NUM2_COMMA_DECIMAL`, `NUM_DFRACTION_6` with `_0Z1`–`_0Z5`; one or two digits after the last group of a long number too |
| 1,2,3 дугаар, 17,18-ны, 60,70 хувь | нэг хоёр гурав дугаар, … жар далан хувь | a comma makes a list, not a decimal, between three or more numbers, before an ordinal or a date ending, and between two rising round numbers |
| 31,35 дугаар анги, 114,04 дүгээр өргөрөг | гучин нэг гучин тав дугаар анги, зуун арван дөрөв зууны дөрөв дүгээр өргөрөг | two numbers before a word for an ordinal are a list, unless the second starts with 0 (12 lists and this one decimal in 200K sentences) |
| 3.1.2 заалт | гурав цэг нэг цэг хоёр заалт | three or more numbers joined by dots are read one by one with цэг (dates and thousands groups excepted) |
| 2020.09.01-ний, 01.09.2020-ний | хоёр мянга хорин оны есдүгээр сарын нэгний | `NUM2_DATE_DOTS`; a date with the day first and a year of four digits is read in the same order |
| 2020-09-01, 2020/9/1 | хоёр мянга хорин оны есдүгээр сарын нэг | a date with the year first and hyphens (two digits each for month and day) or slashes is read as the dotted one (`DotYearFirstDates`; 21 in 200K sentences); 2010-12, 2010-2-14 and 2010-13-14 stay numbers |
| 32.01.2020 | гучин хоёр зууны нэг арван мянганы хоёр мянга хорь | not a date: the numbers are read as they would be without the date rule |
| 15.09.2020 100 хүн | хоёр мянга хорин оны есдүгээр сарын арван тав, зуун хүн | a number after a date is not a thousands group of the day |
| 192.000, 3.800 гаруй, 10.000-11.000 | зуун ерэн хоёр мянга, гурван мянга найман зуу гаруй, арван мянгаас арван нэгэн мянга | the tokenizer drops the dots between groups of three digits (`IsThousandsDot`); one group before %, хувь or a scale word (сая, тэрбум, their case forms; not хувьцаа or саяхан) stays a decimal |
| 03 дугаар | гурав дугаар | `NUM2_NO_LEADING_ZERO` |
| 99112233, 9911-2233 | ерэн ес арван нэг хорин хоёр гучин гурав | `NUM2_PHONE_PAIRS`: an 8-digit number starting with 7, 8 or 9 is a phone number, read in pairs; one that ends in 000 is an amount (75000000 төгрөг) |
| 1/2 | хоёрны нэг | `(1 / 2)` list entries; `NUM2_DIGIT_ENTRY_WHOLE` keeps them off 24/7 |
| 120 м2, 5 км², 50 мВт | зуун хорин метр квадрат, таван километр квадрат, тавин мегаватт | unit entries in `mn_list`; ² and ³ after a letter are 2 and 3 |
| 12 км 2 газар, 5 м 3 ус | арван хоёр километр квадрат газар, таван метр куб ус | a 2 or 3 typed after a length unit and a space is its power (`IsSpacedUnitPower`); "2 м 3 см" and "5 м 3 л" are two measures, because the word after the digit has no vowel, and so are "100 м 2 удаа" and "42 км 2 цаг" |
| 42 км 3 цаг 20 минут, 400 м 2 дугаар байр | дөчин хоёр километр гурван цаг хорин минут, дөрвөн зуун метр хоёр дугаар байр | before цаг, минут, секунд, өдөр, хоног, удаа, хүн and дугаар the digit counts that word |
| 100 г давс, 790 г. жинтэй, 100-г | зуун грамм давс, долоон зуун ерэн грамм жинтэй, зууг | a г typed after a number and a space is the gram sign, as when typed onto it (`JoinSpacedGramSign`); after a hyphen it is the accusative ending, and also after a fraction or a number that follows a Latin name (1/3 г, RFC 2385 г). |
| 5-г, 40-г, 1000-г, 0,5-г; 6-г, 100-г | тавыг, дөчийг, мянгыг, тэг аравны тавыг; зургааг, зууг | a г after a number and a hyphen is the accusative: said in full after a numeral that ends in a consonant, by its last spoken part (`_5ac` … `_0Mac` in `mn_list`), a plain г after a long vowel (49 of 200K sentences had тавг, нэгг, дөчг) |
| 0,5 г давс, 2,25г | тэг аравны таван грамм давс, хоёр зууны хорин таван грамм | before the gram sign a decimal comma is read as a point (`PointDecimalBeforeGramSign`): the fraction after a comma is a word of its own, as far from the sign as the number of "100-г" from its ending |
| 150 т жинтэй, 2.5 т тэжээл, 5-т, 41т | зуун тавин тонн жинтэй, хоёр аравны таван тонн тэжээл, тавт, дөчин нэгт | a lone т after a number and a space is the tonne sign (13 of 13 in 200K sentences); after a hyphen or typed onto the number it is the dative ending |
| $100, $ 19.95, $3 тэрбум орчим, $6 гаруй сая | зуун доллар, арван ес зууны ерэн таван доллар, гурван тэрбум доллар орчим, зургаа гаруй сая доллар | a currency sign before its amount is read after the number, гаруй and the scale word (`NUM2_CURRENCY_SIGN_FIRST`, `MoveCurrencySignsAfterAmounts`; 34 in 200K sentences, 31 of them the dollar sign) |
| €50, ₮5000, £20, ¥100 | тавин евро, таван мянган төгрөг, хорин паунд, зуун иен | the same for the other currency signs |
| $200-аас, $30–35, $5-$10 | хоёр зуун доллараас, гучаас гучин таван доллар, таваас арван доллар | an ending typed onto the amount follows the currency; a range is read before it |
| $600 сая долларын | зургаан зуун сая долларын | the sign is not read when the amount names its currency |
| 192.168.100.200 | зуун ерэн хоёр цэг зуун жаран найм цэг зуу цэг хоёр зуу | four numbers up to 255 are an address, read with its dots; 2.147.483.647 is a number |
| 25°C, −5°C, 5°С-ийн, 2-5°С -аар | хорин таван градус, хасах таван градус, таван градусын, хоёроос таван градусаар | °C with a Latin or a Mongolian С is one sign, read градус: the endings written after it follow that word (аар 6, аас 4, т 2 against д 2, ийн 1 in 200K sentences) |
| 25°Cийн, 25°Сын | хорин таван градусын | an ending typed onto the sign is read as after a hyphen |
| 3 x 4, 3×4 | гурав үржих дөрөв | x, х or × between two numbers |

## Text conventions

- **Acronyms.** The most frequent acronyms in Mongolian news are read as their full names
  (УИХ → Улсын Их Хурал). A written case ending agrees with the full name's last word, so it
  is read after the name. Where the ending changes that word's stem, a two-word entry gives
  the inflected name: `(уих ын)` Улсын Их Хурлын, `(ану д)` Америкийн Нэгдсэн Улсад. The
  phonemes of these entries are the voice's own reading of the full name. Regenerate them
  after changing phonemes or rules.
- Acronyms said as words (МАН, АН, НӨАТ, МИАТ) need no expansion. Other all-capital words are
  spelled with the letter names when short, or when they start with two consonants
  or end in three (`spell_caps_cluster`), since no native word does; loanwords that end in three
  consonants (ТЕКСТ, МИНИСТР: `caps_word_endings`) and those that start with a loanword onset and a vowel
  (СПОРТ, ПРОГРАМ, КЛУБ: `caps_word_onsets`) stay words, unless they have a front vowel (ө ү) and a back
  one (а о у), which no loanword has (МҮОНТР). Latin capitals (COVID) are read as English.
- An ending typed onto an acronym without a hyphen (ЗХУын, ОХУд) is read as after a hyphen.
- **Letter names.** A capital consonant alone or as an initial is said by its name (Н.Бат: эн Бат). The
  name эн ends in the phoneme `n#`, which stays [n] before б, п and м, where the н of a word is [m]:
  Н.Бат and НБА do not sound like М.Бат and МБА.
- **Slashes.** A slash between two single letters or two digits is read (у/м, 24/7; м/с and 1/2 have
  their own readings). At a word edge it is a bracket and is silent (/2020.10.15/). Between a letter and a
  digit, as in document numbers (А/174), between two Latin-script words (TCP/IP) and between two Mongolian
  words (эцэг/эх, хүн/км²) it is silent too. After a unit it is silent and the unit after it is read (5 мг/л таван
  миллиграмм литр, 8 км/с, 2 т/га): the unit with its slash is an entry of `mn_list`, the single letters л с г after
  it are rules of `mn_rules`.
- **Quotes and brackets** before a hyphenated ending ("коронавирус"-ийн, (АНУ)-ыг) do not cause a pause.
- **Variant letters.** й and ё typed with combining marks, and the Cyrillic fita ѳ typed for ө,
  are normalised in the `.replace` section of `mn_rules`. The Kazakh letters қ ғ ң ә ұ і һ are read there as
  к г н э у и х (Қазақстан, Нұрсұлтан); unlisted, such a word was spelled out with the letter's code.
- **Latin letters in Cyrillic words.** A Latin letter that looks like a Cyrillic one (a c e o p x y,
  A B C E H K M O P T X, and Y for Ү) inside a Cyrillic word is read as that letter, and a Latin v typed
  for ү is ү (vйл, хvн, and the particle vv). A v beside another Latin letter stays Latin (TVийн, Kyivт).
  Zero-width characters and soft hyphens are dropped.
- **Mongolian letters in Latin words.** The other way round, a Mongolian letter typed for the Latin one it looks
  like (Сovid, Аpple, СNN, facebоok: 165 per 200K sentences) is read as that Latin letter. The word must have a
  Latin letter that no Mongolian letter looks like, and no letter that only Mongolian has before its last Latin
  letter; Mongolian letters after that are an ending (chatаас).
- **Other scripts.** A Chinese, Japanese or Hebrew character is named in Mongolian (`_zh`, `_ja`, `_he`: хятад
  үсэг, япон үсэг, еврей үсэг), a letter of any other script is үсэг (`_?A`) and its code and an unknown sign тэмдэг (`_??`).

## Voices

- `mn`: `pitch 36 168`; with the tunes of `phsource/intonation` a median of about 120 Hz over read sentences. The first pitch number also scales the F2
  targets of the consonant–vowel transitions (`Vowelin`, `Vowelout`), to 86 % at 36.
- `speed 66`: a little slower than the narrator's articulation rate (`speed 74`, 13 sounds per second without
  pauses), which a native listener found too fast. The narrator also pauses more, at a third of all word junctions.
- Voiceless consonants are twice espeak's usual level. The level is in the sound samples' `WAV` values in
  `ph_mongolian`, not in a `consonants` line here: a variant resets that setting, and `mn+f3` then had ш с ч ц half
  as loud as `mn`. Next to the following vowel the voice's ш с ч ц т were 6–10 dB under the median of the male
  Common Voice and FLEURS speakers (ш −10.6 dB against −2.9 and −6.0); the narrator, whom they had been fitted to,
  is unusually soft there (−10.4). Each now sits near those speakers' median: ш −4.6, с −5.9, ч −6.6, ц −9.4,
  т −14.6, п −14.4, к −12.5, х −11.8, ж −6.5, з −12.2 dB. ш is 115 ms long, as theirs (110–120).
- `formant 5 100 120 250 200`: the top resonance of the vowels is wider, a little stronger and 200 Hz higher. The
  vowel frames end at about 3.4 kHz, and at the centre of full vowels the voice was 6–9 dB under the male Common
  Voice and FLEURS speakers at 3–4 kHz and 20 dB under them at 4–4.5 kHz (500 Hz bands re the whole spectrum:
  −42 −45 −62 against −36 −36 −41); now −36 −33 −43.
- No `tone`, breath noise or phase settings: a native listener found the voice clearer with espeak's own voiced
  spectrum than with one shaped toward the narrator's.
- Female and other male voices come from the standard variants (`mn+f1` … `mn+f5`, `mn+m1` …), as for
  every other language.

## Known limitations

- Voiced sounds have nothing above 4.5 kHz (speakers' vowels are 43–51 dB under their whole spectrum there, the
  voice's 57–65): the wave generator makes harmonics only up to its sixth peak, and its three higher peaks whistled
  and are off.
- The `klatt` variants (`mn+klatt` … `mn+klatt4`) are not tuned: the sounds are made for espeak's own
  synthesizer, and with the Klatt one э и ү clip and у ө are faint.
- A speech recognizer still writes the cluster гт as хт or хд in half the cases (тагтаа; г right 13 of 28, т 16 of
  28; 6 and 11 before `Gx`). Speakers' г before т is a fricative too, so part of the spelling comes from the word,
  which the recognizer does not always find. в between vowels is still heard as р, г or л in four of ten cases (30 of
  49 right), в before a pause as г, м or й in three of ten (22 of 30 right).
- After р л н в speakers' г before a vowel has no silent closure, only 20–50 ms of voiced narrowing. The voice's
  closure is voiced through there (letter error on 70 sentences with such г 11.8 %, with the silent closure 12.1 %),
  and it still ends in a release: trials with the narrowing in its place were recognised worse (12.2–13.1 %;
  between vowels the weak г was written р).
- п is still weak: a recognizer writes it right 13 times of 36 and takes it for т in most of the rest. Its release is
  as dark as speakers', but the vowel after it starts as after any other consonant; the 34 recordings of п were too
  few to measure that start.
- After м н л й в the start of some vowels is 100–250 Hz from speakers' in the second formant in the same words (а аа
  after м too high, аа уу after й too low). These consonants carry one start per vowel type, the same for a short
  and a long vowel, and the nasal cases are uncertain: a nasal onset misleads the formant tracker.
- A currency sign is read where it stands before an amount whose ending is typed onto a scale word (`$233 саяын`),
  after another number (`2020 $100`), before three numbers (`$5-10-15`) and after letters (`US$100`).
- Three digits after a dot are thousands (`1.609 км` is 1609); leading zeros of a number up to three digits are
  dropped (`007`), as in dates and times (`05 цаг`).
- A final а и of a loanword is dropped like a native one (такси).
- The converb pause also follows nouns that end in -аад -ээд -оод.

## Tests

- `tests/language-numbers-cardinal.test`: number readings.
- `tests/language-pronunciation.test`: words, loanwords, acronyms and text conventions.
- `tests/language-phonemes.test`: audio hashes of the phoneme inventory and of question
  intonation, for `mn`; `language-pronunciation.test` also checks the `mn+f3` variant.
- `tests/mongolian-*.test`: phoneme references by topic (`phoneme-inventory`, `g2p-regression`,
  `dictionary-regression`, `minimal-pairs`, `phoneme-context`, `morphology`, `vowel-harmony`,
  `text-normalization`, `prosody`, `integration`) and `wav-container` for the command line's WAV output.
  `.gitignore` ignores `tests/*.test`: add new ones with `git add -f`. Runs whose audio is compared use `-D`,
  because the command line seeds the noise source from the clock.
  `minimal-pairs` also requires the two words of a pair to give different audio.
- `tests/mongolian_*.c`: programs that synthesize through the library and read only the samples:
  `audio_validation` (clipping, bursts near full scale, clicks, DC offset, long silences, durations), `deterministic_output` (the same
  text gives the same samples, whatever was spoken before), `prosody` (where the voice is silent inside an
  utterance, how far its pitch moves, whether it ends high or low, how long a one-syllable word sounds, and that
  the pitch does not break between words or between a sonorant and its й),
  `consonant_audio` (the noise above 2.5 kHz of г's release, of a word-final г and т and of д after a pause; no silence
  between р and г; no break in the friction of лл; the length of сс against с; a front vowel after the nasal of мя ня; how long м н hold at a word start), `performance` (95 % of the sentences at a real-time factor of
  0.25 or less) and `fuzz` (seeded malformed input; `MONGOLIAN_FUZZ_ITERATIONS` sets how many). The last two
  are built on Unix only.

When changing Mongolian, also check that no other language's output changes. The engine
options above are only enabled for `mn`. Three engine changes apply to every language: each utterance starts
from the same synthesizer state (`WavegenStartUtterance`: the same text gives the same samples whatever was
spoken before, and a variant's echo of the previous utterance no longer leaks into the next), a
`.replace` match is started afresh at a character the clause loop reads again (`RestartSubstituteChar`), and
a text is finished only when the wave generator has delivered the end of its sound (`Synthesize`: the rest of a
variant's echo was cut off at the end of a buffer, without `espeakENDPAUSE` about 1 % of full scale above zero
with `mn+f3`, and with it too once the end pause is shorter than the echo, from about 350 words a minute:
`en+f3 -s 480` ended 72 ms early. Only that end is new: the samples before it are the same, and voices without
an echo give the same output at every speed).
Run the tests once with `-DUSE_EMOJI=OFF` too.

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
