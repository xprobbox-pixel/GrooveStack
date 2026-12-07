# Architecture

`Core` owns metadata parsing, immutable decoded assets, waveform caches and offline rendering. `PluginProcessor` owns the pool, edit state/history, JUCE parameter tree, worker queue, host timing and plan handoff. `PluginEditor` draws the interface and sends edits to the processor. `Tests` exercises core and processor behaviour and renders the actual editor to PNG.

The message thread owns selection state. Work receives a value snapshot. A revision token discards stale render/import/recall completions. Completions return through AsyncUpdater. Render jobs never publish partial multi-lane plans. Each of three slots has atomic ownership: free → worker → pending → audio → free. The callback exchanges the pending slot once per block and retains the previous plan through a 128-sample crossfade. Only the worker replaces a free slot's allocation. Teardown joins jobs before destroying owned data.

Playback reads tempo-normalised audio at a phase derived from quarter-note position. At a steady tempo the pre-rendered duration is exactly `round(bars * 240 / BPM * sampleRate)`. Export uses the same renderer and first-order filters. For 8 bars at 127 BPM / 48 kHz, the frame count is 725,669.

A source at 126 BPM rendered to 127 BPM uses duration ratio 126/127; pitch transposition is supplied independently to Signalsmith. The renderer repeats the selected source window to warm the spectral engine, removes combined latency and retains one cyclic period. Source rotation occurs before stretching, across the complete source file, rather than inside the previous crop. Full fidelity and transient alignment require real audio/impulse qualification before release.

No runtime network requests, user API keys or cloud processing are involved. Local folders stay linked; ZIPs are extracted into application data. Persistent export files are separate from source storage and plugin lifetime.

## Local toolchain note

The development Mac has Clang 17 but an older libc++ header directory under CommandLineTools. The verified local configuration explicitly uses the installed 15.5 SDK and its libc++ headers:

```sh
cmake -S . -B build/dev -G Ninja -DCMAKE_BUILD_TYPE=Release \
  '-DCMAKE_OSX_ARCHITECTURES=arm64;x86_64' \
  -DCMAKE_OSX_DEPLOYMENT_TARGET=11.0 \
  -DCMAKE_OSX_SYSROOT=/Library/Developer/CommandLineTools/SDKs/MacOSX15.5.sdk \
  '-DCMAKE_CXX_FLAGS=-nostdinc++ -isystem /Library/Developer/CommandLineTools/SDKs/MacOSX15.5.sdk/usr/include/c++/v1'
```

This is a local workaround, not a required flag for a clean Xcode toolchain or Windows. Keep JUCE headers before standard-library includes in the same include group to avoid macOS availability-macro conflicts with older toolchains.

## Pack metadata and key matching (0.1.1)

Folder discovery recursively records each file with its selected pack-root name and nearest-parent metadata context. Decoding uses explicit filename tags first, with folder tags filling missing role, BPM, root and mode. Session source records persist this context. Reimporting a fingerprint already in the pool refreshes missing metadata rather than duplicating the asset. A first usable groove can be created after an earlier unclassified-only import. Recall restores the actual pool and does not add demo loops unless they were present.

`matchKey` returns an explicit eligibility flag and signed transposition. Generation, root/mode changes, enabling Key Lock and releasing Hold share this rule. Bass, Lead and Vocal require a known compatible mode; the root can shift by the shortest interval within six semitones. Exact sources rank first after avoiding the previous source on an explicit roll. Untuned drums stay unshifted. Tagged percussion matches root/fifth within two semitones. Held source, crop, nudge and rendered pitch remain fixed; the editor marks a held mismatch. Enabling Key Lock replaces or clears incompatible unheld tonal clips rather than silently using them unshifted. Disabling Key Lock resets current pitch offsets. Render preparation still commits the complete plan before publishing the new state.
