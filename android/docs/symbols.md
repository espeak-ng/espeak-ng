# Symbol processing on Android

Open the eSpeak engine settings and choose **Symbol processing**.

- **Native eSpeak** is the default. **Speak punctuation** controls which
  characters eSpeak announces. The engine still expands negative numbers
  such as `(-1)` in supported languages.
- **NVDA** uses the symbol dictionary for the selected voice. Choose **NVDA
  punctuation level** to control which symbols are spoken. Your native
  punctuation settings remain saved when you switch modes.

The four levels are cumulative. The exact symbols depend on the language
and their position in the text. For example, with the Russian voice:

| Level | Example |
| --- | --- |
| None | `-1` includes “минус”, while `1+2` omits the plus sign. |
| Some (default) | `1+2` includes “плюс”. |
| Most | `1-2` includes “дефис”. |
| All | `Да!` includes “восклицательный знак”. |

With NVDA enabled, use a low punctuation setting in your screen reader
when comparing the modes. The engine can only process symbols that reach it.
If the reader already replaced a symbol with its name, changing the engine
level cannot undo that replacement.

## How it works

The engine applies optional Unicode normalization first. Context rules
such as decimal separators take priority over literal symbols. A run of
four or more identical symbols can be spoken as a count and a name.
The dictionaries also specify which characters to retain for pauses or
pronunciation. The engine disables native punctuation announcements for
these requests and maps word boundaries back to the original text.

The service loads dictionaries on demand, with English as the fallback
for missing entries and unsupported languages. SSML requests use native
processing so that markup, embedded voices and pronunciation instructions
are preserved. This feature covers NVDA's built-in `symbols.dic` files.
It does not load personal dictionaries, add-ons or separate CLDR emoji data.

## Updating the dictionaries

Follow the pinned checkout instructions in
[`import-nvda-symbols.py`](../import-nvda-symbols.py). Run the script from
the repository root with the path to a clean NVDA checkout. Check the
generated files in `android/assets/nvda/` and
`android/res/raw/nvda_negative_numbers.tsv` into Git. Normal builds do
not fetch NVDA or require Python.

The importer resolves inherited fields and keeps context rules in priority
order. It handles space-separated fields in the Central Kurdish dictionary
and uses local minus terms for Bengali, Kannada, Burmese and Punjabi.
Run `NvdaSymbolsTest` on Android after an update to verify that the packaged
patterns compile and the expected dictionaries are present.
