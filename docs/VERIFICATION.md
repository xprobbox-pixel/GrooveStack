# Local verification

Date: 7 December 2026. Machine: macOS 15.7.9 on Apple Silicon. Compiler: AppleClang 17.0.0.17000013, macOS 15.5 SDK, SDK libc++ headers. CMake 4.5.1, Ninja 1.13.2.

| Check | Actual result |
| --- | --- |
| CMake Release build | Passed: AUv2, VST3, standalone and test harness |
| Mach-O architectures (`lipo -archs`) | `x86_64 arm64` in all three product binaries |
| CTest `GrooveStackCore` | Passed: 53 assertions, approximately 3.5 seconds |
| Original fixtures | 18 deterministic generated loops; no third-party samples |
| Metadata | Role/alias precedence, explicit/standalone tempo, duration contradiction, unknown mode, key wrap, pitch caps |
| Core rendering | Audible output, exact expected length at a changed BPM, finite nudge output |
| History and recall | Held source/nudge retained, no immediate repeat on reroll, exact undo/redo, fresh-instance recall without reroll |
| Export | Nine readable stereo 24-bit WAVs at the common frame count |
| Playback/export comparison | Mean absolute difference below 0.002 for a captured kick lane versus its offline stem after the gain ramp |
| Import diagnostics | Mixed valid/corrupt WAV batch and cancellation passed |
| UI | Actual JUCE component snapshots rendered and visually inspected at 1536 × 1024 and 1000 × 667 |
| Formatting/presets | clang-format check and JSON parse passed |

The capture comparison is an initial smoke test, not a sample-null or transient-alignment qualification. The exact 725,669-frame calculation for eight bars at 127 BPM / 48 kHz is asserted. Host sync through 64 bars, tempo automation quality, real decoder fixtures across platforms, ZIP interruption/security corpus testing, AU validation, a VST3 compatibility checker, and firsthand Ableton/Logic/REAPER use remain pending. Native Intel execution has not been tested even though both architectures compile. The standalone editor was exercised through the snapshot harness; audio-device and manual GUI flows are still pending.

Reproduce with `cmake --build build/dev`, `ctest --test-dir build/dev --output-on-failure`, and the snapshot command in the README. The local compiler-header workaround is documented in `ARCHITECTURE.md`.

## Native macOS installer

Built `build/dev/installers/GrooveStack-0.1.0-macOS-Universal2.pkg` with Apple's `pkgbuild` and `productbuild`. AU and VST3 are separate default-selected choices. Extracted payload verification confirmed the expected system plugin destinations, versioned receipts, non-relocatable upgrade metadata, both Mach-O architectures and valid ad-hoc bundle signatures. Installer welcome and dependency notices are included. The SHA-256 checksum was verified.

The package itself is unsigned and not notarised. Optional Developer ID application/installer and keychain-profile notarisation hooks are implemented but were not exercised. Verification used `installer -showChoicesXML` and extracted payloads; no system installation or real DAW plugin scan was performed.

## Version 0.1.1: recursive packs and Key Lock

Rebuilt macOS Universal 2 AU, VST3 and standalone, then ran CTest: all three suites passed (151 checks total). The refreshed `.pkg` passed payload/destination, version, upgrade, architecture, bundle-signature and default-choice verification. The native editor snapshot was inspected. Installation into a DAW was not performed.

### Recursive pack import

40 checks cover root-level plus deeply nested WAVs, generic filenames with role/BPM/key inherited from folders, filename-tag precedence, unknown modes, hidden folders, corrupt/non-audio files, top-level pack grouping, metadata refresh on reimport, an additional pack preserving selections, and session recall retaining the exact imported pool and folder context.

### Key matching

58 checks cover exact source preference, shortest-interval same-mode transposition, unknown/mismatched-mode exclusion, major/minor source replacement, Camelot tags, compatible rerolls, held lane preservation/warnings, releasing Hold, Key Lock off/on, undo, no-compatible-source handling, preserved duration, actual rendered A-to-C pitch measured from waveform zero crossings, transposition recall beyond two semitones, and opening the editor without overwriting the selected key. The existing core suite's 53 checks also passed.

## Windows x64 installer

On 7 December 2026, Windows Server 2022 / MSVC 19.44.35230 built the native 0.1.1 VST3, standalone and tests. Inno Setup 6.7.1 produced `GrooveStack-0.1.1-Windows-x64-Setup.exe` (3,857,102 bytes). The three CTest suites passed. Windows installation verification actually ran the installer and uninstaller on the disposable CI worker: both installed plugin files matched their source hashes, the plugin PE architecture was x64, dependency inspection found no separate MSVC runtime requirement, dependency notices and the uninstaller were present, and uninstall removed the plugin while preserving an AppData sentinel.

The downloaded artifact matched GitHub's SHA-256 digest, and the extracted installer matched its generated checksum. Local output: `build/windows/installers/GrooveStack-0.1.1-Windows-x64-Setup.exe`; install/uninstall logs and `result.txt` are next to it under `verification/`.

Successful Windows job: https://github.com/xprobbox-pixel/GrooveStack/actions/runs/47936521657/job/147038516376

The installer is unsigned. Authenticode signing and firsthand Windows DAW tests remain pending. An earlier packaging attempt compiled successfully but could not write a checksum because its child PowerShell lacked `Get-FileHash`; hashing now uses .NET directly and the complete rerun passed.
