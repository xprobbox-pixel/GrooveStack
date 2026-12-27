# GrooveStack

An offline sample-pack groove instrument built with C++20, JUCE and CMake.
Development repository: https://github.com/xprobbox-pixel/GrooveStack

The interface follows the supplied GrooveStack reference: brushed graphite panels, nine coloured waveform lanes, cyan selection lighting, amber holds, cobalt Generate, metal level knobs and a stereo master meter. All controls and surfaces are drawn in JUCE and scale together from 1000 × 667 to 1920 × 1280.

![GrooveStack editor](assets/GrooveStack.png)

This is a **development foundation**, not a release-qualified implementation of the entire [product brief](docs/product-brief.txt). Read [implementation status](docs/STATUS.md) before host use.

## Build

Requires CMake 3.24+, Ninja, a C++20 compiler, and macOS Command Line Tools/Xcode or Windows Visual Studio 2022 C++ desktop tools. On Windows run from an x64 developer shell. Dependencies download on the initial configure; runtime use is offline.

```sh
cmake --preset macos    # or windows
cmake --build --preset macos
ctest --preset macos
```

The macOS preset targets arm64 and x86_64 with deployment target 11.0. Outputs appear under `build/macos/GrooveStack_artefacts/Release/` in `AU`, `VST3` and `Standalone`. Windows outputs are under `build/windows/GrooveStack_artefacts/Release/`. Copy `.component` to `~/Library/Audio/Plug-Ins/Components` or `.vst3` to `~/Library/Audio/Plug-Ins/VST3` on macOS. On Windows install VST3 in `C:\Program Files\Common Files\VST3`.

## macOS installer

Build a single `.pkg` containing AU and VST3, both selected by default:

```sh
cmake --build build/macos --target macos_installer
python3 scripts/verify-macos-installer.py build/macos/installers/GrooveStack-0.1.2-macOS-Universal2.pkg
```

The installer is written to `build/macos/installers/GrooveStack-0.1.2-macOS-Universal2.pkg` with a SHA-256 checksum. It installs `GrooveStack.component` into `/Library/Audio/Plug-Ins/Components` and `GrooveStack.vst3` into `/Library/Audio/Plug-Ins/VST3`, for all users. Administrator authorisation is requested by macOS Installer. Quit your DAW before installation, then reopen it and rescan plugins if needed. Existing copies at those destinations are upgraded without relocating the payload to another plugin folder.

By default this is an unsigned development installer with ad-hoc signed plugin bundles. Developer ID signing and notarisation are optional build hooks: set `GROOVESTACK_APPLICATION_IDENTITY`, `GROOVESTACK_INSTALLER_IDENTITY`, and, for notarisation, `GROOVESTACK_NOTARY_PROFILE` to a configured keychain profile. No credentials are embedded in the project. Release signing/notarisation and a real installation/DAW scan remain pending.

The local snapshot harness renders the actual plugin editor, including its controls:

```sh
build/macos/GrooveStackTests_artefacts/Release/GrooveStackTests --snapshot /absolute/path/GrooveStack.png
```

## Windows installer

On Windows x64 with Visual Studio C++ tools, CMake/Ninja, and Inno Setup 6.3+ installed:

```powershell
cmake --preset windows
cmake --build build/windows --target windows_installer
```

The installer is `build/windows/installers/GrooveStack-0.1.2-Windows-x64-Setup.exe`, with a SHA-256 checksum. It installs VST3 system-wide into `C:\Program Files\Common Files\VST3\GrooveStack.vst3`. Administrator authorisation is requested. Quit your DAW before installing, then reopen it and rescan VST3 plugins. Uninstall through Windows Settings; sample packs, sessions and exports remain untouched. The MSVC runtime is linked statically, avoiding a separate redistributable download. Standalone remains available in the portable development ZIP.

CI runs the three audio/import/key test suites and a real silent install/uninstall on a disposable Windows worker. The installer check compares every installed plugin file to the build, checks x64 architecture and runtime dependencies, confirms notices and uninstaller files, then removes the plugin while preserving a user-data sentinel. Do not run this install/uninstall check on a workstation with GrooveStack already installed.

The default `.exe` is an unsigned development installer. Optional Authenticode signing uses `GROOVESTACK_WINDOWS_CERTIFICATE_SHA1` with a certificate already in the Windows store and `signtool.exe` on PATH. Firsthand Ableton/REAPER host tests remain pending.

## First groove

1. Open the standalone app or insert GrooveStack as an instrument. No input bus is required.
2. Press **DEMO** for eighteen original synthesised loops, or **ADD PACK** to import a folder, ZIP or audio files. Files can also be dropped on the window. Select **Import folder and all subfolders** and choose the top-level pack folder. All supported audio inside it is scanned recursively and stays grouped under that pack, including samples that need metadata. Tags such as `Bass_126_Am_Loop.wav` supply role, tempo and key; missing tags can come from folders such as `Bass/126BPM/A minor/001.wav`. Explicit filename tags take priority. Corrupt/unsupported files and import limits are reported.
3. Press the triangle or Space to audition, or start the host transport. Generate chooses candidates for unheld lanes; the amber padlock holds a lane. Dice rerolls one lane. `M` and `S` control mute and solo.
4. Click a role or crop button to choose phrase length, crop start and reset nudge. Arrows rotate the source start by one beat. Click **FX** for lane high-pass, low-pass and pan settings.
5. Set a common 1, 2, 4 or 8 bar range. **DRAG ALL** first renders persistent aligned 24-bit WAV files. After the status says ready, press it again to start a native file drag. Lane grip buttons render individual stems. The pack menu can reveal completed exports for manual DAW import.
6. Use **SESSION** to save/open a `.groovestack` file. DAW state stores selections and linked paths. Demo audio is regenerated deterministically on recall.

Leave **KEY** lit to keep Bass, Lead and Vocal in the selected key. GrooveStack requires a tagged root and matching major/minor mode, then shifts by the shortest interval (up to six semitones). It recognises note names and Camelot tags in filenames and folders. Untuned drums stay unchanged. Tagged percussion can move up to two semitones to the root or fifth.

During import GrooveStack measures attacks and estimates dominant notes every eighth note. Generate and the lane dice favour similar swing, modest tempo changes, repeating phrase lengths and consonant intervals after transposition. A better-fitting transposed loop can beat an exact tag. If only poor alternatives remain, a roll can keep the current sound. A single percussion file plays on just one lane.

KEY rejects tonal loops whose clear notes strongly contradict the tagged scale. These checks depend on reliable tags and can miss chords, passing notes or detuning. They do not infer missing keys. A held loop that no longer matches remains in place with its edits, silent in playback and excluded from export. Release Hold to rematch it or return to its original target key. Switching KEY off permits unmatched loops at their original pitch.

Exports live in `~/Documents/GrooveStack Exports` by default and outlive the plugin. Source folders stay linked; ZIPs expand into the platform application-data directory under `GrooveStack/Assets`.

## Dependencies and release

JUCE is pinned to 8.0.12 commit `29396c22c93392d6738e021b83196283d6e4d850`; Signalsmith Stretch to `88061fd4eda56a2353c5d65c74aa3f4ccf76f9da`; its Linear dependency uses 0.6.6. See [dependency notices](docs/DEPENDENCIES.md). No source-code release licence is selected yet. JUCE licensing must be resolved before distribution.

CI builds Universal 2 macOS and x64 Windows artifacts and a portable ZIP. These are development artifacts. A native macOS AU/VST3 installer is available. Release signing, notarisation, real DAW compatibility tests remain pending. Native Windows VST3 installer builds and real silent install/uninstall checks passed in CI.
