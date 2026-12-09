# Changelog

## [Unreleased]

## [1.1.0] - 2026-12-09

### Added
- SFX mode: sound effects, noises, animals and ambiences from a text prompt with the new Stable Audio 3 Small SFX model (1.6 GB, optional download, own model in the models panel). The length is set in seconds (no bars or tempo); an optional continuous loop blends the end of the sound into its start so steady sounds repeat seamlessly.
- SFX clips keep their real length in the project and in the host playback (beat-locked, no bar grid on the waveform).
### Changed
- Mode buttons are narrower to make room for SFX; the models list rows are slightly more compact (nine models).

## [1.0.0] - 2026-11-29

### Added
- First version: prompt-to-music generator running locally (VST3, AU, Standalone).
- Full track or loop/phrase mode measured in bars; tempo and time signature from the DAW (plugin) or a selector (standalone).
- Models downloaded on first use with a chooser (size, RAM/VRAM, licence), a selectable destination folder, resume and SHA256 checks.
- Optional vocals and lyrics (off by default, instrumental) for models that support them.
- Advanced parameters (steps, seed, variations, temperature, top-p/top-k, repetition, sampler, shift, negative prompt, language, compute backend, tempo lock, loop crossfade).
- Prompt guide with building blocks and full examples.
- Results beat-locked to the DAW transport, stored in the project, draggable as WAV into the DAW.
- English / Español interface, built-in Help page, maximisable Standalone window.
- Layer mode (ACE-Step `lego`): a new line (bass, drums, guitar...) of the same length and tempo as the current clip. Experimental.
- Stem separation (HTDemucs 6 stems, optional 41 MB model) with draggable stems, and a beta MIDI export of the bass and drums.
- My prompts (save, load, edit, delete with confirmation), Restore defaults, space bar play/pause, click the waveform to play from there.
- Tempo lock rebuilt on spectral flux with a wider window (models drift 6-17 % from the asked tempo); ACE-Step now gets BPM, key and time signature together and follows the BPM exactly.
- Generations and downloads keep running if the plugin window is closed; Cancel really stops the engine.
- SAMPLE mode (short isolated loops and sounds) and two new models: Stable Audio 3 Small (1.6 GB) and Medium (3.4 GB). Stable Audio 3 followed the requested tempo exactly in tests.
- Stems now also create a MIDI file (bass, chords, drums; beta); My lyrics manager with a large editor and section tags; import/export for My prompts and My lyrics.
- The last generation is remembered and reloaded when the plugin or the Standalone opens again.
- Interface fixes: generation screen layout, status message over the waveform, highlighted Play, text boxes release the keyboard when you click elsewhere, generating stops a running preview.
