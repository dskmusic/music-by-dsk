# Design decisions

| # | Topic | Decision | Why |
|---|-------|----------|-----|
| 1 | Origin | Scaffold forked from Memoria by DSK (GPLv3, namespace `gx` kept); other instruments never modified | Reuse build, tool, tests, installer, CI, theme. |
| 2 | Plugin codes | Manufacturer `Dskm`, plugin `Mbdk`, bundle `com.dskmusic.music` | Frozen forever (DAW session compatibility). Checked: no clash with Gnsx, Infm, Apex, Mmra, Dsfz. |
| 3 | Repo visibility | Public from the start (`dskmusic/music-by-dsk`) — author's decision; the common "private until release" rule does not apply to this project | Download counter and README must work before the first release. |
| 4 | Commit e-mail | Repo-local GitHub noreply address from the first commit | History is public. |
| 5 | Installer | New Inno Setup AppId (generated, not copied from Memoria) | Must not upgrade/uninstall other plugins. |
| 6 | Inference engine | **audio.cpp** (Apache-2.0, ggml: CUDA/Vulkan/Metal/CPU) run as a separate worker process (`audiocpp_cli`), downloaded on first use and verified with SHA256 | A GPU out-of-memory or crash cannot take the DAW down; VRAM is freed when the worker exits; the plugin binary stays small and CI never fetches third-party binaries. |
| 7 | Models | Catalog in `src/core/Catalog.cpp`: Magenta RealTime 2 Small/Base (CC-BY-4.0, light, instrumental) and ACE-Step 1.5 Turbo q8 / bf16 (MIT, quality, optional vocals). Downloaded from Hugging Face with the system `curl` (resume) + SHA256 | Light tier must run on a GTX 1650 / CPU-only. Measured on a GTX 1650 4 GB: ACE-Step Turbo q8 does **not** fit in 4 GB VRAM (planner 2.3 GB + DiT 2.4 GB + VAE 0.4 GB), so it falls back to CPU (about 6x the music length). |
| 8 | GPU → CPU fallback | `auto` tries Vulkan/Metal first; on out-of-memory or a failing GPU it retries on CPU and remembers it per model | Works on modest machines without configuration; Settings can force GPU or CPU. |
| 9 | Models folder | Default: next to the plugin/standalone if writable, otherwise `%APPDATA%/DSK Music/Music by DSK/models`; user can change it before downloading; stored in a settings file shared by plugin and standalone | `C:\Program Files\Common Files\VST3` is not writable without admin rights; never write inside a `.vst3`/`.component` bundle. |
| 10 | Tempo | The DAW tempo/time signature is sent to the model as a hint, then the result is analysed (onset autocorrelation) and WSOLA-stretched onto the exact grid, trimmed to whole bars; loops get an equal-power crossfade wrapped from the tail | Generative audio models do not obey BPM exactly. If the music has no clear pulse (ambient) it is only trimmed, never stretched. |
| 11 | Playback | Clip is beat-locked to the host (ppq), varispeed if the host tempo changes afterwards; standalone has its own transport and BPM | Stays aligned with loops/jumps in the DAW. |
| 12 | Project state | The generated clip is stored inside the plugin state as 24-bit FLAC | A saved DAW project keeps what was generated. |
| 13 | Animation | CPU-drawn bars at 30 fps, no OpenGL | The GPU and its VRAM belong to the model while it renders; also avoids pluginval GUI crashes on runners without GPU. |
| 14 | Accent colour | Coral `#FF7A59`, secondaries violet `#8A6BFF` and cyan `#3CD6E6` | Distinct from the other instruments. |
| 15 | Not in v0.1 | Layer mode (ACE-Step `lego`/`complete`), stems (htdemucs), MIDI transcription | Planned next; `lego`/`extract` may need the ACE-Step *base* checkpoint, to verify. MuScriptor/SheetSage are CC-BY-NC and are not used. |
| 16 | ACE-Step metadata | Always send `bpm`, `timesignature` and `keyscale` (Auto key = picked from the seed) | Measured: with all three the planner reports `used_request_metadata 1`, skips its slow thinking phase (22.7 s to 6.8 s on CPU) and the output tempo matched the request exactly (100.0 BPM measured). |
| 17 | Layer mode | ACE-Step `lego` route with the Turbo q8 model, the current clip as source, same bars and BPM; never time-stretched | Tested: 8 s clip in, 8 s bass-only layer out (89 % of energy under 150 Hz, correlation 0.13 with the source). |
| 18 | Stems | HTDemucs 6-stem q8 (41 MB, MIT) through audio.cpp `--task sep`, 44.1 kHz in; optional download | 8 s clip separated in about 16 s on a GTX 1650 (Vulkan). |
| 19 | MIDI | Beta, simple: YIN monophonic pitch tracker for the bass and 3-band onset classifier for drums, quantised to 1/16 | MuScriptor and SheetSage are CC-BY-NC and are not used; ONNX Runtime was not added. Labelled beta in the UI. |
| 20 | Long jobs | Generator, Installer and StemJob are owned by the processor, not the editor | Closing a plugin window must not lose a generation or leave the engine running; destructors kill the child process. |
| 21 | Not done | Patched audio.cpp to run the ACE planner on the CPU and the DiT/VAE on a 4 GB GPU | Needs the Vulkan SDK, a custom worker build and hosting its binary; low value now that Magenta Small runs on the GPU. ACE-Step runs on the CPU. |
