# Change Log

1.  [espeak-ng](#espeak-ng)
2.  [espeak](#espeak)

## espeak-ng

### Android 2.0.0

android:
* aligned the Android app version with the 2.0.0 release (versionName 2.0.0 and versionCode 42)
* updated the Android build configuration to compile against SDK 37 and target SDK 37
* published the signed Android APK through GitHub Releases


The espeak-ng project is a fork of the espeak project.

### 1.53.1

features:
*  added the public `espeak_SetNumberOptions()` API (API revision 14) for configurable number pronunciation: read decimal fractions as whole numbers, omit the separator in recognized clock times, preserve dots in digit-letter identifiers, force English number pronunciation, or automatically select the number language from the digit script -- pfsdev-lab
*  added automatic number-language detection for Latin digits (including fullwidth and mathematical forms), Arabic-Indic digits, and Persian digits; mixed or unrecognized scripts continue to use the current voice language -- pfsdev-lab
*  added Android preferences for decimal pronunciation, time separators, dotted identifiers, and number pronunciation language, including an accessible Auto detect choice -- pfsdev-lab
*  added a standalone eSpeak NG Development synthesizer for NVDA, with CMake packaging and tests for the add-on archive, speech commands, and engine lifecycle -- pfsdev-lab

bug fixes:
*  limited the time-separator option to complete, valid clock formats (including optional seconds and AM/PM), preserving colons in URLs, IPv4/IPv6 addresses, ports, identifiers, and invalid times -- pfsdev-lab
*  fixed dotted numeric identifiers so their dot and alphabetic suffix are retained and translated correctly (for example, `m4.ir` and `m4.com`), without changing ordinary dotted numeric addresses -- pfsdev-lab
*  preserved the original Unicode digit script during normalization and translation, preventing generic language rules from overriding Auto detect -- pfsdev-lab
*  corrected Persian dictionary numeric separators and suffix markers, including duplicated glottal-stop markers and lowercase letter-group markers -- pfsdev-lab
*  fixed English dictionary token boundaries for IPv4, IPv6, IDv3, and grubx64 -- pfsdev-lab
*  fixed `espeak_SetParameter()` to return success when setting punctuation and capitalization parameters -- pfsdev-lab
*  kept the existing Romanian decimal-fraction behaviour and bounded whole-number decimal conversion to the engine's supported limits -- pfsdev-lab

android:
*  connected the number-reading preferences to the native synthesis engine while keeping existing language defaults unless an option is selected -- pfsdev-lab

build:
*  added a manually triggered GitHub Actions release workflow that creates or verifies a version tag, builds a signed Android APK and Windows MSI, and publishes them as GitHub Release assets -- pfsdev-lab
*  moved macOS CI to the native Apple Silicon macOS 26 runner -- pfsdev-lab

### 1.53.0

new languages:
*  ab (Abkhaz) -- Marat Ionov
*  crh (Crimean Tatar) -- Andyvladescu73
*  lij (Ligurian) -- Jean Maillard
*  mn (Mongolian) -- Battseren Badral
*  ps (Pashto) -- Hanif Rahman
*  rup (Aromanian) -- Andy Vladescu

updated languages:
*  de (German) -- Sur3
*  en (English) -- Fabio Lima
*  es (Spanish) -- Fabio Lima, Mateito
*  fa (Persian) -- ehsan esmaeeli
*  fr (French) -- Fabio Lima
*  he (Hebrew) -- Eyal Cohen
*  hu (Hungarian) -- Attila Hammer
*  ko (Korean) -- harmlessman
*  ku (Kurdish) -- austek
*  pt (Portuguese) -- Fabio Lima
*  ru (Russian) -- Alexander Epaneshnikov, AlexanderKhalmaktanov, Danstiv, kirill-jjj, mitrokun
*  sv (Swedish) -- Daniel Nylander
*  th (Thai) -- Samuel Thibault
*  tlh (Klingon) -- fionnlagh

bug fixes:
*  fixed Han ideographs under the Arabic voice being spelled as "Chinese letter" instead of read with the Mandarin translator -- uyt3ar
*  numerous buffer-overflow, out-of-bounds and memory-safety hardening fixes across number, clause, dictionary, letter-lookup, Roman-numeral, klatt and mbrola code (fuzzing-driven) -- Samuel Thibault, Rudi Heitbaum, Jiami Lin, Erik Chan
*  fixed infinite loop in rule matching with UTF-8 input -- Samuel Thibault
*  fixed loss of final input byte from stdin -- Samuel Thibault
*  fixed big-endian architecture support in libsonic -- Samuel Thibault
*  fixed fuzzing of MBROLA voices -- Samuel Thibault
*  improved error reporting in libpcaudio -- Samuel Thibault
*  warn when MBROLA or Klatt synthesis is not compiled in -- Samuel Thibault
*  fixed number handling for Slovak -- Samuel Thibault
*  handled fread errors and propagate ENS_UNEXPECTED_EOF in spect -- Rudi Heitbaum
*  fixed %x format specifier type mismatch in SSML parsing -- Rudi Heitbaum
*  fixed character classification to handle ZWJ and variation selectors -- Tamas Geczy
*  fixed silently dropped emoji descriptions in Chinese, Cantonese and Thai: dictionary replacement text is now word-segmented like normal input, with nested text replacements (hanzi to pinyin) -- Alexander Epaneshnikov
*  fixed PATH_ESPEAK_DATA macro type -- Anthony DePasquale
*  added different voice identifier for Windows -- Charley3d
*  increased Sonic synthesis activation threshold -- Danstiv
*  fixed IPA/phoneme output ignoring prevPh/prevPhW conditions (regression since #2082): restores linking-j suppression after i-vowels, German r-flap, etc. -- Alexander Epaneshnikov
*  fixed reads of stale phoneme-table pointers after a mid-clause phoneme-table switch -- Alexander Epaneshnikov
*  fixed crash when synthesizing mixed-script text that switches phoneme table mid-clause (e.g. a Latin word or ordinal under a non-Latin voice) -- Alexander Epaneshnikov
*  fixed dictionary compilation leaking bogus entries from over-length list lines -- Ramees Muhammed
*  fixed Sinhala ZWJ conjunct clusters being read as separate letters instead of one conjunct -- Ramees Muhammed
*  fixed Arabic text being spelled letter-by-letter under non-Arabic voices -- Ramees Muhammed
*  fixed Russian decimal fractions to use feminine unit forms and numerators (e.g. "одна сотая", "две тысячных") -- Danil Kostenkov
*  fixed Kurdish (ku) word stress for the oblique plural suffix and for negated/imperative/preverb-prefixed verbs and subject pronouns -- austek
*  fixed Kurdish (ku) numbers from one billion up being read as "thousand million"; they now use milyar (10^9) and trilyon (10^12) -- austek
*  fixed the Kurdish (ku) number four being read "car" (dZ) instead of "çar" (tS) -- austek
*  fixed Kurdish (ku) numbers written with a dot as thousands separator and a comma as decimal separator ("1.502", "2,5"), which were read as decimals and as two separate numbers -- austek
*  fixed the Kurdish (ku) decimal point being read "xal" instead of "bêhnok" -- austek
*  fixed flag emoji written without whitespace being spelled out codepoint by codepoint instead of read as country names -- Alexander Epaneshnikov
*  fixed subdivision flag emoji (England, Scotland, Wales) being read as "black flag" -- Alexander Epaneshnikov
*  fixed the first letter of emoji descriptions being dropped when it is a non-ASCII capital ("Казахстан" was read as "азахстан") -- Alexander Epaneshnikov
*  fixed hyphenated emoji descriptions losing everything from the hyphen on, which left flags such as 🇧🇫 silent in 84 languages -- Alexander Epaneshnikov
*  fixed word and phoneme event positions drifting past the audio they belong to at speech rates where libsonic compresses the output, which broke word-boundary highlighting for API callers -- Alexander Epaneshnikov
*  fixed out-of-bounds accesses when loading sound icon files referenced by SSML <audio src> -- Nexory
*  fixed formant_factor being computed against the old default pitch base of 82 instead of the current default of 80, which shifted formant frequencies for every voice with an explicit pitch setting -- Ishan Ajwani

features:
*  matched ZWJ emoji sequences against multi-codepoint dictionary entries -- Alexander Epaneshnikov
*  added skin tone emoji support: sequences are spoken as the base name plus the modifier names -- Alexander Epaneshnikov
*  updated emoji and symbol data from CLDR 33.1 to CLDR 48.2 (Unicode Emoji 12..16) for 66 languages, with a new additive tools/update-emoji updater -- Alexander Epaneshnikov
*  added emoji and symbol pronunciation for 28 more languages from CLDR data (Hebrew, Ukrainian, Thai, Norwegian, Belarusian, Uzbek, Kazakh, Faroese, ...) -- Alexander Epaneshnikov
*  split emoji from adjacent words at clause tokenization -- Alexander Epaneshnikov
*  added emoji recognition support for dictionary lookup -- Tamas Geczy
*  added espeak_TextToPhonemesWithTerminator API function -- Jonathan McDowell
*  split a word where the script changes to a foreign one, so mixed-script tokens are translated per script instead of spelled out -- Ramees Muhammed

build:
*  removed autotools build system -- Alexander Epaneshnikov
*  skip fetching libsonic if not present -- Ed Beroset
*  fixed Windows build using stdlib.h _MAX_PATH -- Alexander Epaneshnikov
*  restored intended RPATH behavior in CMake configuration -- Nicolas PARLANT
*  configured CMake to use GNUInstallDirs -- Nicolas PARLANT
*  configured CMake to use libdir for .pc file installation -- Nicolas PARLANT
*  suppressed -Wformat-truncation warning for path buffer snprintf calls -- Rudi Heitbaum
*  fixed Emscripten compatibility in wctype.h and refactored CMake dependency handling -- nemb111
*  updated AGP and Gradle wrapper -- Alexander Epaneshnikov
*  set default ESPEAK_COMPAT to ON in CMake -- Bjørn Forsman
*  enabled position-independent code for sonic dependencies -- nihui
*  allowed build with CMake 4.0.0 -- Rudi Heitbaum
*  enabled intonation building during cross-compilation -- Rudi Heitbaum
*  fixed pthread detection with earlier glibc versions -- Matthias Reichl
*  added PATH_MAX support on Linux for file paths -- Rudi Heitbaum
*  fixed ucd library linking -- David Chiu
*  conditionally link CoreAudio frameworks on macOS -- thewh1teagle
*  fixed CMake to build MBROLA files when unavailable -- Sertonix
*  added CMake options for cross-compilation -- thewh1teagle
*  restored the fo (Faroese), kaa (Karakalpak) and xex dictionary builds under CMake -- Alexander Epaneshnikov

android:
*  fixed voice settings not being applied live when a slider is changed by a TalkBack gesture -- Amir Mahdi Fard
*  combined the voice parameter sliders into one dialog, keeping one dialog per parameter on Wear -- Amir Mahdi Fard, Alexander Epaneshnikov
*  added fallback to available voice when requested language is filtered out -- Alexander Epaneshnikov
*  implemented Wear rotary crown support for numeric preferences -- Alexander Epaneshnikov
*  removed ActionBar and tailored settings UI for Wear OS -- Alexander Epaneshnikov
*  gated Wear launcher via runtime toggle -- Alexander Epaneshnikov
*  refactored voice data extraction to TtsService -- Alexander Epaneshnikov
*  added rate-boost toggle for Android -- Alexander Epaneshnikov
*  added selectable supported languages in Android -- Alexander Epaneshnikov
*  fixed Android max speech rate -- Danstiv
*  removed compatibility fallback -- Ricardo Snoek-Valkenburg
*  updated Russian localization in Android app and added some missing localization translations (e.g. for the language selector) -- AlexanderKhalmaktanov

documentation:
*  updated documentation to replace autotools references with CMake -- Alexander Epaneshnikov
*  added SAPI5 engine project to README -- Beka Gozalishvili
*  added syntax highlighting instructions for vim -- Fabio Lima
*  added syntax highlighting instructions for nano -- Fabio Lima

### 1.52.0

attention! this is the last release witch support the autoconf build system. use cmake to compile espeak-ng.


*  added cmake build system  -- djphoenix
*  Added stress marks to phoneme events -- Rotem Dan

bug fixes:
*  a meny fixes to core C code -- djphoenix

android:
*  Added directBoot support -- beqabeqa473
*  Integrated ndk-build step into main gradle pipeline

updated languages:
*  ba (Bashkir) -- Andiv06
*  be (Belarusian) -- Andiv06, bespsm, Alaksiej Stankievič
*  cmn (Mandarin) -- Cameron Wong
*  en (English) -- Bill Dengler
*  es (Spanish) -- Sukil Etxenike, Rmcpantoja, gregodejesus
*  fa (Persian) -- MH
*  gn (Guarani) -- Andiv06
*  he (Hebrew) -- Omer I.S, Andiv06
*  it (Italian) -- Christian Leo Mameli
*  ja (Japanese) -- Karl Eick
*  kl (Greenlandic) -- Andiv06
*  ky (Kyrgyz) -- Andiv06, Valdis Vitolins
*  lv (Latvian) -- Valdis Vitolins
*  nog (Nogai) -- Andiv06, boracasli98
*  qdb (Lang Belta) -- Andiv06
*  qya (Quenya) -- Andiv06
*  quc (K'iche') -- Andiv06
*  ro (Romanian) -- Andiv06
*  ru (Russian) -- Kirill-jjj, a11cf0
*  shn (Shan Tay Yai) -- ronaldaug
*  tk (Turkmen) -- Andiv06
*  tr (Turkish) -- Gurbuzguven, Qchristensen
*  uk (Ukrainian) -- Andrij Mizyk
*  uz (Uzbek) -- Andiv06

new languages:
*  crh (Crimean Tatar) -- Andy Vladescu
*  en-Shaw (English, Shavian script) -- Luna Rose
*  ti (Tigrinya) -- Biniam Gebremichael
*  mto (Totontepec Mixe) -- Bill Dengler, Elizabeth Resendiz
*  fo (Faroese) -- Andras Eliassen, iSolveIT ApS and Setur.fo/Ravnur
*  kaa (Karakalpak) -- atabekm
*  xex (Xextan) -- Filomena Rocca

### 1.51

*  Add support for speechPlayer.
*  Add more tests to check the various parts of espeak-ng.
*  Various changes to clean up the codebase (Juho Hiltunen)
*  Remove support for l_length_mods language option
*  Restructure "option brackets" language option to "brackets" and "bracketsAnnounced"
*  Restructure "stressLength" and "stressAdd" language option
*  New Language option: "lowercaseSentence" for ending a sentence if a period is followed by a lower case letter
*  Add voice variants
*  Rename zh to cmn (Mandarin)
*  Rename zhy to yue (Cantonese)
*  cmn (Mandarin) now assumes all latin characters all English text
   Use cmn-latn-pinyin for interpreting latin characters as pinyin
*  Update list of voice varants for Android application
*  Add Chromium extension (guest271314)
*  Replace `ieee80.c` by a free software implementation (Ulrich Müller)

bug fixes:
*  Fix reading malformed SSML (Christopher Brannon)
*  Fix memory allocation (Christopher Brannon)
*  Fix building and phoneme compilation (John Bowler)
*  Fix build scripts for Android (Peter Vágner, Minas Tirith Citizen)

documentation:
* Add documentation about voice and language options.
* Add documentation about dictionary flags.

updated languages:
*  ar (Arabic) -- king-dahmanus
*  ba (Bashkir) -- boracasli98, Valdis Vitolins, Juho Hiltunen
*  cmn (Mandarin) -- Silas S. Brown, Rongcui Dong, Icenowy Zheng, Juho Hiltunen
*  de (German) -- Karl Eick, Henry Krumb
*  el (Modern Greek) -- Reece Dunn (support for variant Greek letter forms)
*  en (English) -- Steven Presser, Ben Talagan
*  eo (Esperanto) -- AlsoScratch
*  eu (Basque) -- agonzalezd
*  fa (Farsi/Persian) -- Shadyar Khodayari
*  ga (Gaelic (Irish)) Chen, Chien-ting
*  grc (Ancient Greek) -- Reece Dunn (support for variant Greek letter forms)
*  hak (Hakka Chinese) -- Juho Hiltunen
*  haw (Hawaiian) -- Juho Hiltunen
*  ka (Georgian) -- Juho Hiltunen
*  kok (Konkani) -- Juho Hiltunen
*  nb (Norwegian Bokmål) -- Juho Hiltunen
*  nci (Classical Nahuatl) -- Juho Hiltunen
*  hy (Armenian) -- tigransimonyan
*  ia (Interlingua) -- nesrad
*  it (Italian) -- Christian Leo
*  ja (Japanese) -- fukuen, Juho Hiltunen
*  jbo (Lojban) -- Juho Hiltunen, xunsku
*  lv (Latvian) -- Valdis Vitolins
*  mi (Māori) -- boracasli98
*  py (Pyash) -- Andrii Logan Zvorygin
*  shn (Shan Tay Yai) -- ronaldaug
*  tr (Turkish) -- boracasli98, SeanTolstoyevski
*  ur (Urdu) -- Ejaz Shah
*  uz (Uzbek) -- boracasli98, Valdis Vitolins, Andiv06
*  yue (Cantonese) -- Andiv06

new languages:
*  be (Belarusian) -- Sergei B
*  chr (Cherokee) -- Michael Conrad
*  cv (Chuvash) -- boracasli98, Valdis Vitolins
*  en-us-nyc (English, New York City) -- Richard Calvi
*  haw (Hawaiian) -- Valdis Vitolins
*  he (Hebrew) -- boracasli98, Valdis Vitolins
*  io (Ido) -- José Miguel López, Valdis Vitolins
*  lb (Luxembourgish) -- Marco Barnig, Valdis Vitolins
*  ltg (Latgalian) -- Valdis Vitolins
*  nog (Nogai) -- boracasli98, Valdis Vitolins
*  piqd (Klingon) -- Valdis Vitolins
*  qu (Quechua) -- Valdis Vitolins
*  qdb (Lang Belta) -- Da Def, Valdis Vitolins
*  qya (Quenya) -- Lucas Werkmeister
*  sjn (Sindarin) -- Lucas Werkmeister
*  smj (Lule Saami) -- Katri Hiovain, Sebastien Le Maguer
*  th (Thai) -- Valdis Vitolins
*  tk (Turkmen) -- boracasli98, Valdis Vitolins
*  ug (Uyghur) -- boracasli98, Valdis Vitolins
*  uk (Ukrainian) -- Valdis Vitolins

### 1.50 - 2019-11-29

*  Add a `--disable-rpath` option to prevent libtool hardcoding rpaths in the executable.
*  Renamed the `hy-arevmda` language to `hyw`, following the 2018-03-30 change to the
   BCP 47 language subtag registry making the newly registered `hyw` language code the
   preferred value for `hy-arevmda`. This change keeps support for detecting the
   `hy-arevela` and `hy-arevmda` language tags.
*  Support any length replacement rule strings for the source part of the rule (replacing
   from the 'source' string to the 'target' string).
*  Add more tests to check the various parts of espeak-ng.
*  Various changes to clean up the codebase.
*  Fix various compiler warnings (`-Winitialized`, `-Wmissing-prototypes`, `-Wreturn-type`,
   and `-Wunused`).

security:

*  Fix several crashes in the emoji support.
*  Fix several static analysis issues detected by Coverity Scan.
*  Fix several static analysis issues detected by Microsoft Visual C++ `/analyze`.
*  `oss-fuzz` support for the SSML logic.
*  Fix running `make check` with `-fsanitize=address` (LLVM AddressSanitizer).

documentation:

*  document the Kirshenbaum phoneme transcription scheme (used as the basis of espeak phonemes).
*  document the X-SAMPA phoneme transcription scheme.
*  document the Conlang X-SAMPA phoneme transcription scheme.

emoji:

*  Update the emoji to Unicode 11.0.
*  Update the emoji translations to CLDR 33.1.
*  gd (Scottish Gaelic)
*  sd (Sindhi)
*  yue (Chinese (Cantonese))

new languages:

*  ba (Bashkir) -- tc-dl, Valdis Vitolins
*  hak (Hakka Chinese) -- Chen Chien-ting
*  ht (Haitian Creole) -- Valdis Vitolins
*  kk (Kazakh) -- boracasli14, Valdis Vitolins, Andiv06
*  py (Pyash) -- Logan Streondj
*  quc (K'iche') -- Valdis Vitolins
*  ru-lv (Russian Latvia) -- Valdis Vitolins
*  shn (Shan Tay Yai) -- ronaldaug
*  uz (Uzbek) -- Valdis Vitolins

updated languages:

*  af (Afrikaans) -- Christo de Klerk
*  ar (Arabic) -- Valdis Vitolins, Mark Readdie, Hesham Assabahi
*  cmn (Chinese Mandarin) -- materia-cccp
*  de (German) -- Reece Dunn, Karl Eick
*  en (English) -- Reece Dunn
*  fa (Farsi/Persian) -- Shadyar Khodayari
*  fi (Finnish) -- Juho Hiltunen
*  fr (French) -- Shallowmallow, Karl Eick, maiido, Reece Dunn
*  ku (Kurdish) -- rojanu
*  it (Italian) -- chrislm
*  lv (Latvian) -- Valdis Vitolins
*  my (Myanmar/Burmese) -- Min Maung
*  ru (Russian) -- Valdis Vitolins, Reece Dunn
*  sd (Sindhi) -- Ejaz Shah
*  ur (Urdu) -- Ejaz Shah
*  vi (Vietnamese) -- Anh Hoang Nguyen

### 1.49.2 - 2017-09-24

*  Provide more validation when reading phoneme tables and voice/language files.
*  Removed support for phoneme equivalence tables. These were disabled in the
   French and German language files.
*  Allow pre- as well as post-jump rules in dictionary files.
*  Support building the Windows version with Visual Studio 2013.
*  Use language and accent names consistently across the language files.
*  Group the encoding handling into a single place with a clean interface and tests.
*  Support all ISO 8859 encodings.
*  Support for multi-word text replacements in language dictionaries.
*  Support compiling `_emoji` dictionary files if present.

bug fixes:

*  Fix running `make clean ; make`.
*  Fix reading stdin buffers larger than 1000.
*  Fixed various language and parent BCP 47 codes (`jp` is now `ja`).
*  Fixed several crashes and bugs in `espeak_SetVoiceByName/Properties`.

new languages:

*  bpy (Bishnupriya Manipuri) -- Vardhan
*  fr-CH (French (Switzerland)) -- Claude Beazley
*  kok (Konkani) -- Vardhan
*  mi (Māori) -- Graham Oliver
*  sd (Sindhi, Arabic script) -- Vardhan, Ejaz Shah

updated languages:

*  af (Afrikaans) -- Christo de Klerk
*  de (German) -- Valdis Vitolins
*  du (Dutch) -- Leonard de Ruijter
*  en (English) -- Reece Dunn. Thanks to Kendell Clark for identifying mispronunciations.
*  fa (Farsi/Persian) -- Shadyar Khodayari
*  fr (French) -- Valdis Vitolins; Reece Dunn
*  gu (Gujarati) -- Vardhan
*  hi (Hindi) -- Vardhan
*  it (Italian) -- chrislm
*  ky (Kyrgyz) -- JRMeyer
*  lv (Latvian) -- Valdis Vitolins
*  mk (Macedonian) -- Reece Dunn. Updated the romanization support:
   *  Don't map đ and ć to Serbian ђ and ћ (use Macedonian ѓ and ќ instead).
   *  Support additional romanizations: ISO 9, BGN/PCGN, Cadastre, and MJMS/SSO.
*  mr (Marathi) -- Vardhan
*  or (Oriya) -- Vardhan
*  ur (Urdu) -- Ejaz Shah

Unicode Emoji support (from the Unicode Emoji 5.0, and CLDR 31.0.1 data files):

*  af (Afrikaans)
*  am (Amharic)
*  ar (Arabic)
*  az (Azerbaijani)
*  bg (Bulgarian)
*  bn (Bengali)
*  bs (Bosnian)
*  ca (Catalan)
*  cs (Czech)
*  cy (Welsh)
*  da (Danish)
*  de (German)
*  el (Greek)
*  en (English) -- American
*  es (Spanish)
*  et (Estonian)
*  eu (Basque)
*  fa (Farsi/Persian)
*  fi (Finnish)
*  fr (French)
*  ga (Irish Gaelic)
*  gu (Gujarati)
*  hi (Hindi)
*  hr (Croatian)
*  hu (Hungarian)
*  hy (Armenian)
*  id (Indonesian)
*  is (Icelandic)
*  it (Italian)
*  ja (Japanese)
*  ka (Georgian)
*  kn (Kannada)
*  ko (Korean)
*  ky (Kyrgyz)
*  lt (Lithuanian)
*  lv (Latvian)
*  mk (Macedonian)
*  ml (Malayalam)
*  mr (Marathi)
*  ms (Malay)
*  my (Myanmar/Burmese)
*  ne (Nepali)
*  nl (Dutch)
*  or (Oriya)
*  pa (Punjabi)
*  pl (Polish)
*  pt (Portuguese) -- Brazil
*  ro (Romanian)
*  ru (Russian)
*  si (Sinhala)
*  sk (Slovak)
*  sl (Slovenian)
*  sq (Albanian)
*  sr (Serbian)
*  sv (Swedish)
*  sw (Swahili)
*  ta (Tamil)
*  te (Telugu)
*  tr (Turkish)
*  ur (Urdu)
*  vi (Vietnamese)
*  zh (Chinese)

### 1.49.1 - 2017-01-21

*  Vim syntax support for rule files.
*  Replace `ieee80.c` with the implementation at
   http://www.realitypixels.com/turk/opensource/ToFromIEEE.c.txt for Debian
   open source license compliance.
*  Documentation updates.
*  Emscripten support.
*  Merged the Android port into the main espeak-ng codebase.
*  Extend `--compile-phoneme` to support specifying the source directory for
   phoneme files.
*  Support using any directory as the data home, not just `espeak-ng-data`.
*  Don't install the `default` voice: use `en` as the default voice.

__NOTE:__ The merger of the Android code is currently experimental. It is
missing support for recognising Unicode characters.

bug fixes:

*  Fix `.Lnn` rule groups to allow groups above 62.
*  Fix reporting the eSpeak NG version in the `--version` string and Windows
   installer.
*  Fix a crash when calling `LoadDictionary` when using clang.
*  Threading fixes and Mac OSX portability for the fifo and event code.
*  Fixes for running the spect code on big-endian architectures.
*  Fix determining the voice directory when installing the 32-bit Windows
   binaries on a 64-bit Windows system.
*  Fix a regression with the saved parameter logic.
*  Reduce the default buffer length to 60mS to improve latency.
*  Don't override buffer length when using espeak-ng for audio.
*  Fix detecting doubled consonants when using Unicode characters.
*  Fix speaking `1,,2`, etc. in languages that use `,` as a decimal separator.

updated languages:

*  af (Afrikaans) -- Christo de Klerk
*  en (English) -- Valdis Vitolins
*  fa (Farsi/Persian) -- Shadyar Khodayari
*  it (Italian) -- chrislm
*  ky (Kyrgyz) -- JRMeyer
*  lv (Latvian) -- Valdis Vitolins
*  tr (Turkish) -- Valdis Vitolins

new languages:

*  ar (Arabic) -- Taha Zerrouki
*  jp (Japanese) -- Reece Dunn (NOTE: Hiragana and Katakana only.)

### 1.49.0 - 2016-09-10

*  Support the `--compile-mbrola` command-line option.
*  Support the `--compile-phonemes` command-line option.
*  Support the `--compile-intonations` command-line option.
*  Support SSML &lt;phoneme alphabet="espeak" ph="..."&gt; tags.
*  Added man files for the `speak-ng` and `espeak-ng` command-line programs.
*  Created a companion espeak-ng API to provide more detailed error codes and
   provide access to the new espeak-ng functionality.
*  Fixed many logic and security issues reported by clang scan-build, Coverity
   and msvc /analyze.
*  Group languages by their language family and use BCP47 compliant names.
*  Support for Windows and BSD platforms.
*  Removed support for WinCE, MS-DOS and RiscOS.
*  Add support for `maintainer` and `status` field in voice files for tracking
   voice maintenance.
*  Vim syntax highlighting for espeak dictionary (list and rules) files.
*  Support reading input from named pipes.
*  Fix wav file truncation when reading multiline text from stdin or a named pipe.

build:

*  Build the code with a C99 compiler, instead of a C++ compiler.
*  Provide a pkg-config file (patch by Luke Yelavich).
*  Use -fPIC to support sparc/sparc64 architectures.
*  Removed the local portaudio header files.
*  Use the system's sonic library and header files.
*  Output phoneme compilation errors to stderr.
*  Generate build failures if building phoneme, intonation or dictionary files
   contain errors.
*  Provide modern Visual Studio project files to build eSpeak NG on Windows,
   with a WiX-based project to create an MSI installer.
*  Use the NetBSD `getopt_long` implementation on Windows.

restructuring:

*  Moved the library code to `src/libespeak-ng`.
*  Renamed `espeak` to `espeak-ng`.
*  Renamed `speak` to `speak-ng`.
*  Use the `libespeak-ng` API in `speak-ng` using a shared implementation with
   `espeak-ng`.
*  Moved the code to build the mbrola voice data, phoneme tables and intonation
   data to libespeak-ng.
*  Removed the `espeakedit` program and the associated wxWidgets dependency.
*  Removed the platforms directory and approaching portability in a similar way
   to how libressl handles portability.
*  Converted the documentation to markdown.
*  Group the Windows and POSIX mbrowrap code to provide the `mbrowrap.h`
   implementation in a single place.
*  Replaced the audio APIs with PCAudioLib to improve portability of the audio
   and to share that across different projects.
*  Reworked the synchronous audio to share the code paths with asynchronous
   audio.

cleanup:

*  Removed unused/empty internal header files.
*  Removed unused and commented out code.
*  Reformatted the code to use a consistent style and indentation.
*  Fixed many GCC and clang warnings.
*  Improved the error handling within the codebase to report the underlying
   error where possible.
*  Inlined several wrapper methods that were adding little/no value.

updated languages:

*  en (English) -- Thanks to Kendell Clark for identifying mispronunciations.
*  el (Greek) : improved polytonic Greek support
*  es (Spanish) : ChrisLeo (improved intonations)
*  fa (Persian) -- Shadyar Khodayari
*  fr (French) -- Thomas Guillory
*  ga (Irish Gaelic) -- Jim Regan
*  it (Italian) -- ChrisLeo
*  lv (Latvian) -- Valdis Vitolins

new languages:

*  gn (Guarani) -- ChrisLeo
*  ky (Kyrgyz) -- JRMeyer
*  mb-br2 (Brazillian Portuguese)
*  mb-de\* (German) : extend support coverage of the German MBROLA voices
*  mb-lt1 (Lithuanian) -- embar
*  mb-lt2 (Lithuanian) -- embar
*  mt (Maltese)
*  my (Myanmar/Burmese) -- Min Maung, Lwin Moe
*  tn (Setswana)
*  tt (Tatar)

## espeak

The espeak project was developed by Jonathan Duddington.

This history log is for a fork of the espeak project maintained by Reece H.
Dunn. This project was designed to:

1.  Make it easier to build espeak on POSIX systems.
2.  Keep track of the source code releases that differed from the releases
    in the subversion repository.

### 1.48.11 - 2014-08-31

*  Support building the MBROLA voice files.
*  mbrola/de6 support for syllabic m and syllabic n.

### 1.47.14 - 2013-12-03

*  Support building with the extended Chinese and Russian dictionary data.

### 1.47.13 - 2013-10-22

updated languages:

*  om (Oromo)

### 1.47.12 - 2013-10-12

*  Added the NVDA voice variants.
*  Do not crash if `espeak_SetPunctuationList` is called with a NULL
   punctuation list.
*  Fix a segfault in `GetTranslatedPhonemeString`.

new languages:

*  om (Oromo)

build:

*  Support the `--with-async` configure option.
*  Support the `--with-sonic` configure option.
*  Support the `--with-mbrola` configure option.
*  Support the `--with-klatt` configure option.
*  Support the `--with-sada` configure option.
*  More build improvements.

### 1.46.23 - 2012-09-11

*  Converted the build to use autotools.

### 1.46.11 - 2011-12-31

*  Support building all the voice dictionaries.
*  More build improvements.

### 1.43.46 - 2010-06-28

*  Initial build changes to make it easier to build espeak on POSIX systems.
