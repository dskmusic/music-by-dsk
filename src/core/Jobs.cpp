#include "Jobs.h"
#include "Dsp.h"
#include "Midi.h"
#include <juce_cryptography/juce_cryptography.h>

namespace gx
{
// ============================ Installer ============================
void Installer::set (const State& s)
{
    { std::lock_guard<std::mutex> l (m); st = s; }
}

static juce::String curlPath()
{
#if JUCE_WINDOWS
    const auto sys = juce::File::getSpecialLocation (juce::File::windowsSystemDirectory).getChildFile ("curl.exe");
    return sys.existsAsFile() ? sys.getFullPathName() : juce::String ("curl");
#else
    return "curl";
#endif
}

static juce::String sha256Of (const juce::File& f)
{
    juce::FileInputStream in (f);
    if (! in.openedOk()) return {};
    // JUCE's SHA256 reads its stream in tiny blocks; unbuffered that is one system call per few bytes (4 minutes for 1.6 GB). Buffer it.
    juce::BufferedInputStream buffered (in, 8 * 1024 * 1024);
    return juce::SHA256 (buffered).toHexString();
}

bool Installer::fetch (const Item& it, double base, double span)
{
    auto fail = [this] (const juce::String& e) { State s; s.failed = true; s.done = true; s.error = e; set (s); return false; };
    it.dest.getParentDirectory().createDirectory();
    if (it.dest.existsAsFile() && (it.size == 0 || it.dest.getSize() == it.size)) return true;

    const auto part = it.dest.withFileExtension (it.dest.getFileExtension() + ".part");
    if (! (it.size > 0 && part.existsAsFile() && part.getSize() == it.size))
    {
        juce::ChildProcess cp;
        if (! cp.start (juce::StringArray { curlPath(), "-L", "--fail", "--retry", "5", "--retry-delay", "2", "-C", "-", "-sS", "-o", part.getFullPathName(), it.url }, 0))
            return fail (L ("No se pudo ejecutar curl (viene con Windows 10+, macOS y Linux).", "Could not run curl (it ships with Windows 10+, macOS and Linux)."));
        while (cp.isRunning())
        {
            if (threadShouldExit()) { cp.kill(); return fail (L ("Cancelado.", "Cancelled.")); }
            const double done = part.existsAsFile() ? (double) part.getSize() : 0.0;
            State s; s.phase = it.label; s.progress = base + span * (it.size > 0 ? juce::jmin (1.0, done / (double) it.size) : 0.0) * 0.97;
            set (s);
            wait (300);
        }
        if (cp.getExitCode() != 0 && ! (it.size > 0 && part.existsAsFile() && part.getSize() == it.size))
            return fail (L ("Fallo la descarga (", "Download failed (") + juce::String ((int) cp.getExitCode()) + L("). Comprueba la conexion y vuelve a pulsar Descargar: se reanuda.", "). Check your connection and press Download again: it resumes."));
    }
    if (it.size > 0 && part.getSize() != it.size) return fail (L ("Tamano incorrecto tras la descarga.", "Wrong size after download."));

    { State s; s.phase = L ("Verificando ", "Verifying ") + it.label; s.progress = base + span * 0.98; set (s); }
    if (it.sha.isNotEmpty() && ! sha256Of (part).equalsIgnoreCase (it.sha))
    {
        part.deleteFile();
        return fail (L ("La suma SHA256 no coincide: archivo corrupto, descargalo de nuevo.", "SHA256 mismatch: corrupt file, download again."));
    }
    it.dest.deleteFile();
    if (! part.moveFileTo (it.dest)) return fail (L ("No se pudo guardar el archivo (permisos o disco lleno).", "Could not save the file (permissions or disk full)."));
    return true;
}

void Installer::run()
{
    const auto root = settings.modelsDir();
    if (! isWritable (root)) { State s; s.failed = s.done = true; s.error = L ("No se puede escribir en la carpeta de modelos: ", "Cannot write to the models folder: ") + root.getFullPathName(); set (s); return; }
    const auto* spec = findModel (model);
    const auto w = workerSpec();
    std::vector<Item> items;
    if (! isWorkerInstalled (settings))
        items.push_back ({ w.label, w.url, w.sha256, w.size, root.getChildFile ("worker").getChildFile ("worker-archive." + w.archive), true });
    if (spec != nullptr)
        for (auto& f : spec->files)
            items.push_back ({ juce::String::fromUTF8 (settings.english() ? spec->nameEn : spec->nameEs), f.url, f.sha256, f.size, modelFolder (settings, *spec).getChildFile (f.rel), false });

    juce::int64 total = 0; for (auto& i : items) total += juce::jmax<juce::int64> (1, i.size);
    juce::int64 acc = 0;
    for (auto& it : items)
    {
        const double base = (double) acc / (double) total, span = (double) juce::jmax<juce::int64> (1, it.size) / (double) total;
        if (! fetch (it, base, span)) return;
        acc += juce::jmax<juce::int64> (1, it.size);
        if (it.unpack)
        {
            State s; s.phase = L ("Instalando el motor...", "Installing the engine..."); s.progress = base + span; set (s);
            const auto dir = it.dest.getParentDirectory();
            if (it.dest.hasFileExtension ("zip"))
            {
                juce::ZipFile z (it.dest);
                if (! z.uncompressTo (dir, true).wasOk()) { State e; e.failed = e.done = true; e.error = L ("No se pudo descomprimir el motor.", "Could not unpack the engine."); set (e); return; }
            }
            else
            {
                juce::ChildProcess tar;
                if (! tar.start (juce::StringArray { "tar", "-xzf", it.dest.getFullPathName(), "-C", dir.getFullPathName() }, 0) || ! tar.waitForProcessToFinish (120000) || tar.getExitCode() != 0)
                { State e; e.failed = e.done = true; e.error = L ("No se pudo descomprimir el motor (tar).", "Could not unpack the engine (tar)."); set (e); return; }
            }
            it.dest.deleteFile();
            workerExe (settings).setExecutePermission (true);
        }
    }
    State s; s.done = true; s.progress = 1.0; s.phase = L ("Listo", "Done"); set (s);
}

// ============================ Generator ============================
double Generator::requestedSeconds (const ModelSpec& m, const GenParams& p)
{
    if (p.route == "lego" && p.source != nullptr) return (double) p.source->getNumSamples() / p.sourceRate;   // a layer is exactly as long as its clip
    if (p.sfx) return juce::jlimit (minSeconds (m), (double) m.maxSeconds, p.sfxSeconds + (p.sfxLoop ? 1.0 : 0.0));   // the extra second is the tail used to close the loop
    dsp::FitOptions o; o.targetBpm = p.bpm; o.num = p.num; o.den = p.den; o.bars = p.bars; o.loop = p.loop; o.tempoLock = p.tempoLock; o.crossfadeMs = p.crossfadeMs;
    const double need = dsp::requestSeconds (o);
    return juce::jlimit (minSeconds (m), (double) m.maxSeconds, need);   // the extra is trimmed away when fitting to the bars
}

// ACE-Step only follows the BPM exactly (and skips its slow "thinking" phase) when bpm, key AND time signature are all given.
// "Auto" key therefore picks one from the seed: varied between seeds, reproducible for the same seed.
double Generator::minSeconds (const ModelSpec& m)
{
    if (m.id == "sa3-sfx") return 2.0;           // effects can be short (the 8 s floor below is for music)
    if (m.family == "ace_step") return 10.0;
    if (m.family == "stable_audio") return 8.0;
    if (m.family == "yue2") return 8.0;          // its semantic stream has a 200-token minimum (25 tokens per second)   // measured: 4.7 s = noise, 5.5 s and up = clean; 8 s leaves a margin
    return 4.0;
}

bool Generator::looksBroken (const juce::AudioBuffer<float>& b)
{
    const int n = b.getNumSamples();
    if (n < 4096) return false;
    juce::int64 hot = 0, total = 0;
    for (int c = 0; c < b.getNumChannels(); ++c)
    {
        const float* d = b.getReadPointer (c);
        for (int i = 0; i < n; ++i) { hot += std::abs (d[i]) >= 0.995f; ++total; }
    }
    return (double) hot / (double) total > 0.03;   // clean renders measured 0 %; the noisy ones 5-77 % of samples at full scale
}

static juce::String autoKey (int seed)
{
    static const char* names[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    const int k = (int) (((juce::uint32) seed * 2654435761u) >> 8) % 24;
    return juce::String (names[k % 12]) + (k < 12 ? " major" : " minor");
}

static juce::String clean (juce::String s) { return s.replaceCharacters ("\r\n", "  ").trim(); }

// SFX: the first `seconds` of the render. With `loop`, the first xf samples are crossfaded (equal power) with the tail that follows the loop
// point, so the end flows into the start when the clip repeats. ponytail: no search for the best join; another seed if a sound does not close well.
static juce::AudioBuffer<float> sfxFit (const juce::AudioBuffer<float>& raw, double sr, double seconds, bool loop)
{
    const int total = raw.getNumSamples();
    const int want = juce::jlimit (1, juce::jmax (1, total), (int) std::lround (seconds * sr));
    juce::AudioBuffer<float> out (raw.getNumChannels(), want);
    for (int c = 0; c < out.getNumChannels(); ++c) out.copyFrom (c, 0, raw, c, 0, want);
    const int xf = juce::jmin ((int) (0.25 * sr), total - want, want / 2);
    if (loop && xf > 0)
        for (int c = 0; c < out.getNumChannels(); ++c)
        {
            float* d = out.getWritePointer (c); const float* s = raw.getReadPointer (c);
            for (int i = 0; i < xf; ++i)
            {
                const double g = (double) i / (double) xf;
                d[i] = (float) (s[i] * std::sin (g * juce::MathConstants<double>::halfPi) + s[want + i] * std::cos (g * juce::MathConstants<double>::halfPi));
            }
        }
    return out;
}

juce::StringArray Generator::buildArgs (const ModelSpec& m, const GenParams& p, const juce::File& modelPath, const juce::String& backend, double seconds, int seed, const juce::File& out, const juce::File& sourceWav)
{
    juce::StringArray a { "--task", "gen", "--family", m.family, "--model", modelPath.getFullPathName(), "--backend", backend };
    const juce::String bpmTxt = juce::String (juce::roundToInt (p.bpm)) + " BPM";
    juce::String caption = clean (p.prompt);
    if (caption.isEmpty()) caption = "instrumental music";
    auto ro = [&a] (const juce::String& k, const juce::String& v) { a.add ("--request-option"); a.add (k + "=" + v); };

    if (m.family == "ace_step")
    {
        const juce::String key = p.key.isNotEmpty() ? p.key : autoKey (seed);
        caption << ", " << bpmTxt << ", " << p.num << "/" << p.den << ", " << key;
        if (! p.vocals) caption << ", instrumental";
        a.addArray ({ "--task-route", p.route, "--text", caption,
                      "--lyrics", p.vocals ? p.lyrics.trim() : juce::String ("[Instrumental]"),
                      "--num-inference-steps", juce::String (p.steps) });
        if (p.vocals) { a.add ("--language"); a.add (p.language); }
        if (p.route == "lego" && sourceWav != juce::File()) { a.add ("--audio"); a.add (sourceWav.getFullPathName()); ro ("track_name", p.trackName); }
        ro ("bpm", juce::String (juce::roundToInt (p.bpm)));
        ro ("timesignature", juce::String (p.num));
        ro ("keyscale", key);
        ro ("use_cot_caption", "false");
        ro ("lm_temperature", juce::String (p.lmTemp, 3));
        ro ("lm_top_p", juce::String (p.topP, 3));
        ro ("lm_top_k", juce::String (p.topK));
        ro ("lm_repetition_penalty", juce::String (p.lmRep, 3));
        ro ("sampler_mode", p.sampler);
        ro ("shift", juce::String (p.shift, 3));
        if (p.negative.isNotEmpty()) ro ("negative_prompt", clean (p.negative));
    }
    else if (m.family == "stable_audio")   // Stable Audio 3: text-to-music, instrumental
    {
        const juce::String text = p.sfx ? caption + (p.sfxLoop ? juce::String (", continuous, steady, seamless loop, no fade in, no fade out") : juce::String())
                                        : caption + ", " + bpmTxt + (p.key.isNotEmpty() ? ", " + p.key : juce::String());
        a.addArray ({ "--text", text, "--num-inference-steps", juce::String (juce::jmax (1, p.steps)) });
        if (p.negative.isNotEmpty()) ro ("negative_prompt", clean (p.negative));
        if (p.sampler == "euler") ro ("sampler_mode", "euler");
    }
    else if (m.family == "yue2")   // YuE2: lyrics + style -> a song with vocals; length is capped through the semantic token budget
    {
        a.addArray ({ "--lyrics", (p.vocals && p.lyrics.trim().isNotEmpty()) ? p.lyrics.trim() : juce::String ("[instrumental]"),
                      "--session-option", "yue2.model_gguf=yue2-3b-q4_0.gguf", "--session-option", "yue2.vae_gguf=yue2-vae-f16.gguf" });
        ro ("style", caption + ", " + bpmTxt + (p.key.isNotEmpty() ? ", " + p.key : juce::String()) + (p.vocals ? juce::String() : juce::String (", instrumental")));
        ro ("cot", "off");
        ro ("seed", juce::String (seed));
        ro ("semantic_max_tokens", juce::String (juce::jmax (200, (int) std::ceil (seconds * 25.0))));   // measured: 500 tokens = 20 s
        ro ("num_inference_steps", juce::String (juce::jmax (1, p.steps)));
    }
    else   // magenta_realtime_2: text style prompt, instrumental only; every option is a request option (see its docs)
    {
        a.addArray ({ "--text", caption + ", " + bpmTxt + (p.key.isNotEmpty() ? ", " + p.key : juce::String()) });
        ro ("duration_sec", juce::String (seconds, 2));
        ro ("temperature", juce::String (p.temperature, 3));
        ro ("top_k", juce::String (juce::jmax (0, p.topK > 0 ? p.topK : 40)));
        ro ("seed", juce::String (seed));
    }
    if (m.family == "ace_step" || m.family == "stable_audio") a.addArray ({ "--duration-seconds", juce::String (seconds, 2) });
    if (m.family == "ace_step" || m.family == "stable_audio") a.addArray ({ "--seed", juce::String (seed) });
    a.addArray ({ "--log", "--out", out.getFullPathName() });
    return a;
}

void Generator::cancel()
{
    signalThreadShouldExit();
    std::lock_guard<std::mutex> l (m);
    phaseFixed = true;
    phaseText = L ("Cancelando...", "Cancelling...");
    if (active != nullptr) active->kill();
}

juce::String Generator::phase() const
{
    const float p = progress();   // takes the lock itself
    std::lock_guard<std::mutex> l (m);
    if (hasMarkers || phaseFixed) return phaseText;
    if (p < 0.08f) return L ("Cargando el modelo y leyendo tu prompt...", "Loading the model and reading your prompt...");
    if (p < 0.55f) return L ("Componiendo la musica...", "Composing the music...");
    if (p < 0.92f) return L ("Renderizando sonido estereo...", "Rendering stereo sound...");
    return L ("Ultimos retoques...", "Final touches...");
}

float Generator::progress() const
{
    std::lock_guard<std::mutex> l (m);
    const double t = juce::Time::getMillisecondCounterHiRes() * 0.001 - phaseStart;
    const double tau = juce::jmax (2.0, estTotal * (hasMarkers ? 0.10 : 0.45));
    return (float) (floor_ + (ceil_ - floor_) * (1.0 - std::exp (-t / tau)));
}

bool Generator::runOnce (const juce::String& backend, int seed, GenResult& r, bool& oom, double durMul)
{
    oom = false;
    const auto* spec = findModel (params.modelId);
    if (spec == nullptr) { r.error = "unknown model"; return false; }
    const auto tmp = settings.dataDir().getChildFile ("tmp");
    tmp.createDirectory();
    const auto out = tmp.getChildFile ("gen-" + juce::String (juce::Time::currentTimeMillis()) + ".wav");
    const double secs = params.route == "lego" ? requestedSeconds (*spec, params) : juce::jmin ((double) spec->maxSeconds, requestedSeconds (*spec, params) * durMul);
    juce::File srcWav;
    if (params.route == "lego" && params.source != nullptr)
    {
        srcWav = tmp.getChildFile ("gen-src-" + juce::String (juce::Time::currentTimeMillis()) + ".wav");
        std::unique_ptr<juce::OutputStream> os = srcWav.createOutputStream();
        juce::WavAudioFormat w;
        auto wr = os != nullptr ? w.createWriterFor (os, juce::AudioFormatWriterOptions {}.withSampleRate (params.sourceRate).withNumChannels (params.source->getNumChannels()).withBitsPerSample (16)) : nullptr;
        if (wr == nullptr || ! wr->writeFromAudioSampleBuffer (*params.source, 0, params.source->getNumSamples())) { r.error = L ("No se pudo preparar el clip de origen.", "Could not prepare the source clip."); return false; }
    }
    struct Cleanup { juce::File f; ~Cleanup() { if (f != juce::File()) f.deleteFile(); } } cleanup { srcWav };
    estTotal = 6.0 + (backend == "cpu" ? spec->cpuSlowdown : spec->gpuSlowdown) * secs;
    const double expectedChunks = secs * 6.25;   // Magenta decodes one 160 ms chunk at a time and logs each one
    int chunks = 0;

    juce::ChildProcess cp;
    const auto exe = workerExe (settings);
    auto args = buildArgs (*spec, params, modelPathArg (settings, *spec), backend, secs, seed, out, srcWav);
    args.insert (0, exe.getFullPathName());
    {
        std::lock_guard<std::mutex> l (m);
        phaseText = L ("Leyendo tu prompt...", "Reading your prompt...");
        floor_ = 0.0f; ceil_ = spec->family == "ace_step" ? 0.2f : 0.9f; phaseStart = juce::Time::getMillisecondCounterHiRes() * 0.001; hasMarkers = false; phaseFixed = false;
    }
    if (! cp.start (args, juce::ChildProcess::wantStdOut | juce::ChildProcess::wantStdErr)) { r.error = L ("No se pudo lanzar el motor.", "Could not launch the engine."); return false; }
    { std::lock_guard<std::mutex> l (m); active = &cp; }
    struct Release { Generator& g; ~Release() { std::lock_guard<std::mutex> l (g.m); g.active = nullptr; } } release { *this };
    if (threadShouldExit()) { cp.kill(); r.cancelled = true; r.error = L ("Cancelado.", "Cancelled."); return false; }

    juce::String acc, tail;
    auto mark = [this] (float fl, float ce, const juce::String& txt)
    {
        std::lock_guard<std::mutex> l (m);
        floor_ = fl; ceil_ = ce; phaseText = txt; hasMarkers = true; phaseStart = juce::Time::getMillisecondCounterHiRes() * 0.001;
    };
    char buf[4096];
    for (;;)
    {
        if (threadShouldExit()) { cp.kill(); r.cancelled = true; r.error = L ("Cancelado.", "Cancelled."); return false; }
        const int n = cp.readProcessOutput (buf, (int) sizeof (buf) - 1);
        if (n > 0)
        {
            acc += juce::String::fromUTF8 (buf, n);
            for (int nl = acc.indexOfChar ('\n'); nl >= 0; nl = acc.indexOfChar ('\n'))
            {
                const auto line = acc.substring (0, nl); acc = acc.substring (nl + 1);
                tail = (tail + line + "\n").getLastCharacters (1800);
                if (line.contains ("planner.cot.phase_ms"))       mark (0.12f, 0.36f, L ("Pensando la estructura y el estilo...", "Thinking about structure and style..."));
                else if (line.contains ("planner.total_ms"))      mark (0.38f, 0.44f, L ("Escribiendo las partes...", "Writing the parts..."));
                else if (line.contains ("pre_dit.total_ms"))      mark (0.44f, 0.72f, L ("Componiendo el audio...", "Composing the audio..."));
                else if (line.contains ("diffusion.total_ms"))    mark (0.72f, 0.97f, L ("Renderizando sonido estereo...", "Rendering stereo sound..."));
                else if (spec->family == "magenta_realtime_2" && line.contains ("codec.decode_ms"))
                {
                    ++chunks;
                    const float f = (float) juce::jlimit (0.0, 0.97, 0.04 + 0.93 * chunks / expectedChunks);
                    mark (f, juce::jmin (0.985f, f + (float) (0.93 / expectedChunks)), L ("Componiendo y renderizando el audio...", "Composing and rendering the audio..."));
                }
                else if (line.contains ("vae.decode.total_ms"))   mark (0.97f, 0.995f, L ("Ultimos retoques...", "Final touches..."));
            }
        }
        else if (! cp.isRunning()) break;
        else wait (40);
    }
    const auto code = (int) cp.getExitCode();
    if (code != 0 || ! out.existsAsFile())
    {
        oom = tail.containsIgnoreCase ("OutOfDeviceMemory") || tail.containsIgnoreCase ("failed to allocate") || tail.containsIgnoreCase ("out of memory");
        r.error = tail.trim().isNotEmpty() ? tail.trim().getLastCharacters (500) : L ("El motor termino con error.", "The engine exited with an error.");
        settings.dataDir().getChildFile ("last-generation.log").replaceWithText (args.joinIntoString (" ") + "\n\nexit code " + juce::String (code) + "\n\n" + tail);
        return false;
    }
    juce::AudioFormatManager fm; fm.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> rd (fm.createReaderFor (out));
    if (rd == nullptr) { r.error = L ("No se pudo leer el audio generado.", "Could not read the generated audio."); return false; }
    r.raw.setSize ((int) juce::jmax<unsigned> (1, rd->numChannels), (int) rd->lengthInSamples);
    rd->read (&r.raw, 0, (int) rd->lengthInSamples, 0, true, true);
    r.sampleRate = rd->sampleRate; r.seconds = (double) rd->lengthInSamples / rd->sampleRate; r.backendUsed = backend; r.seed = seed;
    rd.reset();
    out.deleteFile();
    return true;
}

void Generator::run()
{
    const auto* spec = findModel (params.modelId);
    const int seed = params.seed >= 0 ? params.seed : juce::Random::getSystemRandom().nextInt (1000000);
    const auto pref = params.backend;
    juce::StringArray order;
    if (pref == "cpu" || (pref == "auto" && spec != nullptr && settings.gpuFailed (spec->id))) order.add ("cpu");
    else { order.add (defaultBackend()); order.add ("cpu"); }

    GenResult r;
    for (int i = 0; i < order.size(); ++i)
    {
        bool oom = false;
        if (runOnce (order[i], seed, r, oom))
        {
            if (looksBroken (r.raw) && ! threadShouldExit())
            {
                bool fixed = false;
                GenResult r2; bool oom2 = false;
                if (order[i] != "cpu")   // some GPUs return garbage for some models (YuE2 on Turing): the CPU is the reference
                {
                    { std::lock_guard<std::mutex> l (m); phaseFixed = true; phaseText = L ("La GPU ha dado un audio roto: repitiendo en la CPU...", "The GPU gave broken audio: repeating on the CPU..."); }
                    if (runOnce ("cpu", seed, r2, oom2) && ! looksBroken (r2.raw))
                    {
                        r = std::move (r2); fixed = true;
                        if (pref == "auto" && spec != nullptr) settings.setGpuFailed (spec->id, true);
                        r.note = L ("La GPU daba un audio roto con este modelo: se uso la CPU y se recordara.", "The GPU gave broken audio with this model: the CPU was used and will be remembered.");
                    }
                }
                if (! fixed && ! threadShouldExit())
                {
                    { std::lock_guard<std::mutex> l (m); phaseFixed = true; phaseText = L ("La salida salio saturada: reintentando con mas duracion...", "The output came out saturated: retrying with a longer duration..."); }
                    GenResult r3; bool oom3 = false;
                    if (runOnce ("cpu", seed + 1, r3, oom3, 1.7) && ! looksBroken (r3.raw)) { r = std::move (r3); r.note = L ("Reintentado automaticamente con mas duracion (la primera salida era ruido).", "Retried automatically with a longer duration (the first output was noise)."); }
                    else r.note = L ("Aviso: la salida parece saturada o con ruido; prueba con mas compases u otra semilla.", "Warning: the output looks saturated or noisy; try more bars or another seed.");
                }
            }
            { std::lock_guard<std::mutex> l (m); phaseText = L ("Ajustando al tempo y los compases...", "Fitting to your tempo and bars..."); floor_ = ceil_ = 0.995f; }
            if (params.sfx)
            {
                r.fitted = sfxFit (r.raw, r.sampleRate, params.sfxSeconds, params.sfxLoop); r.detectedBpm = 0.0; r.stretch = 1.0;
            }
            else
            {
                dsp::FitOptions o; o.targetBpm = params.bpm; o.num = params.num; o.den = params.den; o.bars = params.bars;
                o.loop = params.loop; o.tempoLock = params.tempoLock && params.route != "lego"; o.crossfadeMs = params.crossfadeMs;
                auto fr = dsp::fitToGrid (r.raw, r.sampleRate, o);
                r.fitted = std::move (fr.audio); r.detectedBpm = fr.detectedBpm; r.stretch = fr.stretchRatio;
            }
            r.ok = true; break;
        }
        if (r.cancelled || threadShouldExit()) break;
        if (i + 1 < order.size())
        {
            if (pref == "auto" && spec != nullptr) settings.setGpuFailed (spec->id, true);
            std::lock_guard<std::mutex> l (m);
            phaseFixed = true;
            phaseText = oom ? L ("La GPU no tiene memoria suficiente: usando la CPU...", "Not enough GPU memory: switching to the CPU...")
                            : L ("La GPU no esta disponible: usando la CPU...", "GPU unavailable: switching to the CPU...");
        }
    }
    res = std::move (r);
    juce::MessageManager::callAsync ([cb = onFinished] { if (cb) cb(); });
}

// ============================ StemJob ============================
void StemJob::cancel()
{
    signalThreadShouldExit();
    std::lock_guard<std::mutex> l (m);
    if (active != nullptr) active->kill();
}

bool StemJob::runOnce (const juce::String& backend, const juce::File& in, const juce::File& outDir, juce::String& err)
{
    const auto* spec = findModel ("stems6");
    juce::ChildProcess cp;
    juce::StringArray args { workerExe (settings).getFullPathName(), "--task", "sep", "--family", spec->family, "--model", modelPathArg (settings, *spec).getFullPathName(),
                             "--backend", backend, "--audio", in.getFullPathName(), "--out-dir", outDir.getFullPathName(), "--log" };
    if (! cp.start (args, juce::ChildProcess::wantStdOut | juce::ChildProcess::wantStdErr)) { err = L ("No se pudo lanzar el motor.", "Could not launch the engine."); return false; }
    { std::lock_guard<std::mutex> l (m); active = &cp; }
    struct Release { StemJob& j; ~Release() { std::lock_guard<std::mutex> l (j.m); j.active = nullptr; } } release { *this };
    juce::String tail; char buf[4096];
    for (;;)
    {
        if (threadShouldExit()) { cp.kill(); err = L ("Cancelado.", "Cancelled."); return false; }
        const int n = cp.readProcessOutput (buf, (int) sizeof (buf) - 1);
        if (n > 0) tail = (tail + juce::String::fromUTF8 (buf, n)).getLastCharacters (1500);
        else if (! cp.isRunning()) break;
        else wait (40);
    }
    if (cp.getExitCode() != 0) { err = tail.trim().getLastCharacters (400); return false; }
    return true;
}

void StemJob::run()
{
    auto fail = [this] (const juce::String& e) { std::lock_guard<std::mutex> l (m); st.failed = true; st.done = true; st.error = e; };
    t0 = juce::Time::getMillisecondCounterHiRes() * 0.001;
    estTotal = 8.0 + 2.0 * (double) input.getNumSamples() / rate;
    { std::lock_guard<std::mutex> l (m); st.phase = L ("Separando stems...", "Separating stems..."); }
    const auto tmp = settings.dataDir().getChildFile ("tmp"); tmp.createDirectory();
    const auto in = tmp.getChildFile ("stems-in.wav");
    auto b44 = dsp::resample (input, rate, 44100.0);
    if (b44.getNumChannels() == 1) { b44.setSize (2, b44.getNumSamples(), true); b44.copyFrom (1, 0, b44, 0, 0, b44.getNumSamples()); }
    {
        in.deleteFile();
        std::unique_ptr<juce::OutputStream> os = in.createOutputStream();
        juce::WavAudioFormat w;
        auto wr = os != nullptr ? w.createWriterFor (os, juce::AudioFormatWriterOptions {}.withSampleRate (44100.0).withNumChannels (2).withBitsPerSample (16)) : nullptr;
        if (wr == nullptr || ! wr->writeFromAudioSampleBuffer (b44, 0, b44.getNumSamples())) { fail (L ("No se pudo preparar el audio.", "Could not prepare the audio.")); return; }
    }
    const auto outDir = settings.outputDir().getChildFile (base + "-stems");
    outDir.deleteRecursively(); outDir.createDirectory();
    juce::String err;
    bool ok = false;
    const auto pref = settings.backendPref();
    juce::StringArray order; if (pref == "cpu") order.add ("cpu"); else { order.add (defaultBackend()); order.add ("cpu"); }
    for (auto& be : order) { if (runOnce (be, in, outDir, err)) { ok = true; break; } if (threadShouldExit()) break; }
    in.deleteFile();
    if (! ok) { fail (err); return; }
    { std::lock_guard<std::mutex> l (m); st.phase = L ("Creando el MIDI...", "Creating the MIDI..."); }
    const auto midiFile = outDir.getChildFile (base + ".mid");
    const bool midiOk = midi::midiFromStems (outDir, clipBpm, sigNum, sigDen, midiFile);
    std::lock_guard<std::mutex> l (m);
    for (auto* n : { "drums", "bass", "vocals", "other", "guitar", "piano" })
        if (auto f = outDir.getChildFile (juce::String (n) + ".wav"); f.existsAsFile()) st.stems.push_back ({ n, f });
    if (midiOk) st.stems.push_back ({ "midi", midiFile });
    st.done = true; st.progress = 1.0f;
}
}
