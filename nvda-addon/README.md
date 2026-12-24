# eSpeak NG Development for NVDA

This add-on installs a separate synthesizer for testing eSpeak NG changes
with 64-bit NVDA 2026.1 and later. The driver is adapted from
[NVDA 2026.3.2](https://github.com/nvaccess/nvda/tree/release-2026.3.2/source/synthDrivers)
(`espeak.py` and `_espeak.py`, GPL version 2 or later). It loads the DLL,
voice variants and dictionaries next to the driver. NVDA's bundled eSpeak NG
and its settings stay available.

## Test a change

1. Download the `nvda-addon` artifact from the Windows workflow for a trusted
   revision. Extract the outer ZIP and open the `.nvda-addon` file.
2. Install the add-on and restart NVDA. For experimental engine changes,
   use a portable copy of NVDA and keep a working screen reader available.
3. Press NVDA+Control+S and choose **eSpeak NG Development**. Match the voice,
   variant, rate, rate boost, pitch, inflection and volume to the built-in
   driver. Switch back to **eSpeak NG** with the same shortcut.
4. Try character navigation, language switching, Say All, pausing with Shift
   and interrupting with Control. Repeat after switching synthesizers.
   Include the add-on version from NVDA's log in bug reports.

## Build on Windows

Use a separate build directory with Visual Studio's x64 C++ tools, CMake
3.14 or newer and Git. The first build fetches the same pinned Sonic sources
as Android. To build offline, set `FETCHCONTENT_SOURCE_DIR_SONIC-GIT` to a
local checkout of that revision.

```powershell
cmake -B build-nvda -A x64 -DBUILD_NVDA_ADDON=ON
cmake --build build-nvda --config Release --target nvda-addon
```

The package is in `build-nvda/nvda-addon/Release/`. Repeat the second command
after changing the engine, data or driver. The version includes the Git
revision if available. Installing an updated package requires an NVDA restart.

The build embeds Sonic in the DLL. NVDA handles playback, queuing and emoji
names, so asynchronous engine output, pcaudiolib, MBROLA and emoji dictionary
entries are disabled by default. To test the latter, configure with
`-DUSE_EMOJI=ON`. NVDA may still expand symbols before they reach the engine.

## Test the add-on

With Python 3.10 or later available when configuring CMake, run

```powershell
ctest --test-dir build-nvda -C Release -R "^nvda-" --output-on-failure
```

The tests check the archive, exercise the staged driver with simulated NVDA
commands and run synchronous synthesis through the staged DLL on Windows.
Cross builds skip the DLL test. To run the driver and engine tests with a
Linux shared build from the repository root, use

```sh
python3 -B nvda-addon/tests/test_driver.py nvda-addon/addon \
  --native build/src/libespeak-ng/libespeak-ng.so build
```

The test player captures audio in memory. Use the manual checks above to
verify device playback and speech navigation inside NVDA.

## Translating the add-on into other languages
You can always contribute to the development of this add-on by adding translations of the help documentation and the add-on description into other languages. This will improve the user experience even more.

### Translating the Help Documentation
To translate the add-on's help documentation, you need:
1. Find the file at addon/doc/en/readme.html and copy it to the clipboard;
2. Return to the addon/doc folder and create a folder named after the language code you want to translate (e.g., fr for French);
3. Paste the readme.html file you just copied to the clipboard into the new addon/doc/fr folder;
4. Open the file in any text editor (Notepad, Notepad++, etc.) and translate it into the desired language;
5. Once the translation is complete, save the file.

### Translate the add-on description
To add a translation of the add-on description into a new language, you need:
1. Find the manifest.ini.in file in the nvda-addon folder and open it with any text editor (Notepad, Notepad++, etc.);
2. Copy the line description = "Test an upstream build of eSpeak NG alongside NVDA's built-in synthesizer." from the file to the clipboard;
3. Go to the addon/locale folder and create a folder there named after the language code you want to translate (for example, fr for French);
4. In the newly created addon/locale/fr folder, create a manifest.ini file and open it with any text editor (Notepad, Notepad++, etc.);
5. Insert the line description = "Test an upstream build of eSpeak NG alongside NVDA's built-in synthesizer." into the newly created file, replacing the text within the quotation marks with the corresponding translation into the new language.
6. When finished, save the file.

**Note:** In the line beginning with description, after the = sign, quotation marks are required on both sides of the add-on description text. So, you only need to replace the original English text with your translation; do not remove the quotation marks!