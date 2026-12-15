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
