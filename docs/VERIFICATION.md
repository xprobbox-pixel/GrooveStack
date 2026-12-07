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
