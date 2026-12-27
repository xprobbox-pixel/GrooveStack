# Development status

This first slice establishes the repository, the reference-style JUCE editor and an offline audio path. The supplied brief is the roadmap, not a claim that all acceptance scenarios pass.

## Implemented

- Stereo instrument bus with no audio input; AUv2, VST3 and standalone CMake targets.
- Scalable reference-style layout, brushed metal surfaces, nine coloured waveforms, amber hold indicators, per-lane M/S, crop and beat nudge controls, gain knobs, key selectors, Generate, native drag controls, transient selector, master trim and measured stereo peak meters.
- Eighteen original deterministic synthesised demo loops; no commercial samples.
- Worker-thread folder/file/ZIP import, JUCE decoding, filename/folder role/BPM/key parsing (including Camelot tags), duration validation, content fingerprints, waveform peak caches and automatic exclusion of unresolved files.
- ZIP traversal, absolute/drive path and symlink rejection; bounds of 10,000 entries and 1 GiB expanded data. Top-level folders are scanned recursively without following symlinks. Nested files retain the selected root pack name, and missing filename metadata can fall back to folder tags. This context is saved in sessions. Decode bounds: 120 seconds/file, mono/stereo, 8–192 kHz and 512 MiB decoded audio per import.
- Candidate selection with tempo, phrase, attack timing and transposed eighth-note interval scoring, repeat avoidance among close matches, shared percussion pool without doubling a single loop, holds, deterministic RNG snapshots and 64-entry selection/edit undo/redo.
- Independent pitch/time rendering with Signalsmith Stretch; immutable audio plans published through three bounded slots. Audio callback reads plans and atomics; slot reuse and plan destruction happen outside the callback.
- Host PPQ and tempo following, fallback local audition, seek/loop phase handling; 20 ms gain smoothing and 128-frame plan crossfades.
- Whole-bar crop/length, signed beat rotations through the full source, and 5 ms boundary fades. HP/LP and pan per lane; pre-rendered transient envelopes on hats/clap/percussion/tops only.
- Versioned DAW/session recall, linked-source reload on a worker, selection/RNG recall, atomic session writes.
- Worker-rendered persistent 24-bit stereo WAV stems with frozen BPM/range/rate/source/mix settings. Group stems share frame count and sample-zero origin. Master processing is excluded. Native single/multi-file drag starts on a second gesture once rendering is complete. Session menu chooses the export folder; pack menu reveals files.

## Boundaries and remaining work

- No automatic tempo inference, metadata override UI, role reassignment, downbeat editor, relink workflow, self-contained session bundle or persistent pack-manifest database yet. Source files must remain at their saved paths. Missing sources leave their lanes empty; missing-file diagnostics need improvement.
- Fingerprints deduplicate identical files in the current pool; cross-pack provenance merging and equivalent decoded-audio deduplication remain to implement. ZIP extraction errors are reported but cancelled/successful extractions are not garbage-collected automatically. Import counters are shown on completion; per-file progress UI remains pending.
- Key Lock requires tagged root and matching mode for Bass, Lead and Vocal. It rejects strong scale conflicts, prefers shorter transpositions among close matches and shifts by up to six semitones. Incompatible held lanes remain visible and silent until rematched. Tagged percussion uses root/fifth within two semitones. Untuned drums are unchanged. The spectral check tracks a dominant pitch on the louder channel and cannot reliably identify chords or infer missing keys. Timing scores compare average offbeat displacement and grid proximity in 4/4. Selection is sequential and cannot guarantee artistic compatibility.
- History currently covers selection and clip/tool edits. Pack membership and mix/FX gesture history are pending. Mix parameters are automatable and recallable through JUCE APVTS; host automation uses host history.
- Offline spectral processing is shared by playback/export. Three cyclic periods warm the renderer; the middle period is read after input/output latency compensation. Dedicated drum mode evaluation and impulse alignment/quality qualification are pending.
- PPQ drives each lane's phase against a fixed 4/4 source grid. Missing PPQ uses host seconds when available, otherwise a local beat counter. Non-4/4 hosts still play phrases in quarter-note multiples of four. Tempo changes trigger a worker rebuild at up to 4 Hz; the previous render is temporarily resampled to remain on the musical grid, so pitch may move briefly during fast automation. Production-quality continuous tempo automation remains pending.
- Filters are first-order HP/LP, not a final filter design. Filter and pan parameter ramps remain to implement; gain/master are smoothed. Transient Off is dry. Short/Medium/Long use onset-triggered exponential decay constants of 45/90/160 ms with an 8 ms hold and 25 ms retrigger guard. Envelope quality on real material needs validation.
- Export currently offers 1/2/4/8 bars and 24-bit with lane level/pan/filters. Pre-mix, 16-bar group length, float WAV, stereo master mixdown, source names/export manifests and job progress/cancellation remain pending. Stems deliberately ignore lane mute/solo and master trim. WAV output is atomic per file; failed groups can leave already completed stems in their unique export folder.
- Native drag needs firsthand testing in each DAW. No promise is made about multi-file drops creating separate tracks.
- Portable CI artifacts and a native Universal 2 macOS AU/VST3 installer are configured. The macOS installer provides separate default-selected format choices, fixed system destinations, upgrade receipts, dependency notices and optional Developer ID/notarisation hooks. Windows x64 VST3 installer builds and silent install/uninstall checks have passed on the native Windows runner. Release signing/notarisation and licence decisions remain pending; firsthand DAW qualification remains pending.

## Verification matrix

| Environment | Build | Runtime/host validation |
| --- | --- | --- |
| macOS 15.7.9, AppleClang 17, SDK 15.5 | AU, VST3 and standalone Universal 2 builds passed | 151 checks across core, recursive-import and key-matching suites passed; native editor snapshot checked |
| Windows Server 2022 x64, MSVC 19.44 | Native VST3 and standalone CI builds passed | Core/import/key suites and real silent install/uninstall passed; installed payload hashes, x64 architecture, static runtime and user-data preservation verified |
| Ableton Live macOS / Windows | Plugin formats configured | Pending: host sync, single/multi-stem drag, project reload |
| Logic Pro AU | AU target configured | Pending: AU validation and real host session |
| REAPER VST3 | VST3 target configured | Pending |
| VST3 compatibility checker | Not bundled | Pending |

See `docs/VERIFICATION.md` for actual local results once checks complete.
