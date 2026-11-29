// MusicTool test | icon <dir> | screenshot <dir> [en|es] [demo.wav]
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "core/Jobs.h"

using namespace gx;

static int failures = 0;
#define CHECK(cond) do { if (! (cond)) { ++failures; std::fprintf (stderr, "FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); } } while (0)

static juce::AudioBuffer<float> clickTrack (double bpm, double seconds, double sr, int nch = 2)
{
    juce::AudioBuffer<float> b (nch, (int) (seconds * sr)); b.clear();
    juce::Random rnd (7);
    const double period = 60.0 / bpm * sr;
    for (double t = 0.0; t < b.getNumSamples(); t += period)
        for (int i = 0; i < (int) (0.05 * sr) && (int) t + i < b.getNumSamples(); ++i)
            for (int c = 0; c < nch; ++c) b.setSample (c, (int) t + i, (rnd.nextFloat() * 2.0f - 1.0f) * std::exp (-(float) i / (0.008f * (float) sr)));
    return b;
}

static juce::AudioBuffer<float> sine (double hz, double seconds, double sr)
{
    juce::AudioBuffer<float> b (2, (int) (seconds * sr));
    for (int i = 0; i < b.getNumSamples(); ++i) { const float v = 0.5f * std::sin (juce::MathConstants<float>::twoPi * (float) (hz * i / sr)); b.setSample (0, i, v); b.setSample (1, i, v); }
    return b;
}

static int zeroCrossings (const juce::AudioBuffer<float>& b)
{
    int z = 0; const float* d = b.getReadPointer (0);
    for (int i = 1; i < b.getNumSamples(); ++i) if ((d[i - 1] < 0.0f) != (d[i] < 0.0f)) ++z;
    return z;
}

static void testDsp()
{
    CHECK (std::abs (dsp::secondsForBars (4, 120, 4, 4) - 8.0) < 1e-9);
    CHECK (std::abs (dsp::secondsForBars (2, 90, 3, 4) - 4.0) < 1e-9);
    CHECK (std::abs (dsp::barSeconds (120, 6, 8) - 1.5) < 1e-9);

    const double sr = 48000.0;
    double conf = 0.0;
    const double det = dsp::detectBpm (clickTrack (100.0, 14.0, sr), sr, 88.0, 112.0, &conf);
    CHECK (std::abs (det - 100.0) < 0.8);
    CHECK (conf > 1.8);
    // a steady pad has no pulse: must not be "detected"
    double confPad = 0.0;
    dsp::detectBpm (sine (220.0, 10.0, sr), sr, 80.0, 100.0, &confPad);
    CHECK (confPad < 1.8);

    auto s = sine (440.0, 4.0, sr);
    auto st = dsp::timeStretch (s, sr, 1.25);
    CHECK (std::abs (st.getNumSamples() - (int) std::llround (s.getNumSamples() * 1.25)) <= 1);
    const double hzOut = zeroCrossings (st) / 2.0 / (st.getNumSamples() / sr);
    CHECK (std::abs (hzOut - 440.0) < 12.0);          // pitch preserved
    CHECK (std::abs (st.getRMSLevel (0, 8000, 100000) - s.getRMSLevel (0, 8000, 100000)) < 0.05f);

    dsp::FitOptions o; o.targetBpm = 90.0; o.bars = 4; o.loop = false; o.tempoLock = true;
    auto fit = dsp::fitToGrid (clickTrack (96.0, 11.0, sr), sr, o);
    CHECK (fit.audio.getNumSamples() == (int) std::llround (dsp::secondsForBars (4, 90, 4, 4) * sr));
    CHECK (fit.detectedBpm > 90.0 && fit.detectedBpm < 102.0);
    CHECK (fit.stretchRatio > 1.0);
    CHECK (std::abs (fit.audio.getSample (0, fit.audio.getNumSamples() - 1)) < 1e-3f);   // faded out

    dsp::FitOptions lo; lo.targetBpm = 120.0; lo.bars = 2; lo.loop = true; lo.tempoLock = false;
    auto loop = dsp::fitToGrid (sine (200.0, 6.0, sr), sr, lo);
    CHECK (loop.audio.getNumSamples() == (int) std::llround (4.0 * sr));
    CHECK (std::abs (loop.audio.getSample (0, 0) - loop.audio.getSample (0, loop.audio.getNumSamples() - 1)) < 0.12f);   // seamless wrap
    CHECK (dsp::requestSeconds (lo) > 4.0);
}

static void testCatalog()
{
    juce::StringArray ids;
    for (auto& m : catalog())
    {
        CHECK (! ids.contains (m.id)); ids.add (m.id);
        CHECK (! m.files.empty());
        for (auto& f : m.files) { CHECK (f.sha256.length() == 64); CHECK (f.size > 1000000); CHECK (f.url.startsWith ("https://")); }
        GenParams p; p.modelId = m.id; p.prompt = "test"; p.bars = 4; p.bpm = 100;
        auto a = Generator::buildArgs (m, p, juce::File ("/m"), "cpu", 8.0, 5, juce::File ("/o.wav"));
        CHECK (a.contains ("--backend") && a.contains ("cpu") && a.contains ("--out"));
        if (m.family == "ace_step") { CHECK (a.contains ("[Instrumental]")); CHECK (a[a.indexOf ("--text") + 1].contains ("100 BPM")); }
        p.vocals = true; p.lyrics = "la la";
        if (m.family == "ace_step") CHECK (Generator::buildArgs (m, p, juce::File ("/m"), "cpu", 8.0, 5, juce::File ("/o.wav")).contains ("la la"));
        CHECK (Generator::requestedSeconds (m, p) >= 4.0);
    }
    CHECK (workerSpec().sha256.length() == 64);
    CHECK (findModel ("ace-turbo") != nullptr && findModel ("nope") == nullptr);
}

static void testProcessor()
{
    MusicProcessor p;
    p.setPlayConfigDetails (0, 2, 48000.0, 256);
    p.prepareToPlay (48000.0, 256);
    auto clip = std::make_shared<Clip>();
    clip->audio = sine (300.0, dsp::secondsForBars (2, 120, 4, 4), 48000.0); clip->sampleRate = 48000.0; clip->bpm = 120.0; clip->bars = 2; clip->loop = true;
    p.setClip (clip);
    juce::AudioBuffer<float> b (2, 256); juce::MidiBuffer m;
    p.processBlock (b, m);                                   // adopts the clip, not playing yet
    CHECK (b.getMagnitude (0, 256) == 0.0f);
    p.standalonePlaying = true;
    float peak = 0.0f;
    for (int i = 0; i < 80; ++i) { p.processBlock (b, m); peak = juce::jmax (peak, b.getMagnitude (0, 256)); }
    CHECK (peak > 0.2f);
    p.standalonePlaying = false;
    for (int i = 0; i < 40; ++i) p.processBlock (b, m);      // release ramp
    CHECK (b.getMagnitude (0, 256) < 1e-3f);
    // state round trip keeps the clip
    juce::MemoryBlock mb; p.getStateInformation (mb);
    MusicProcessor q; q.setStateInformation (mb.getData(), (int) mb.getSize());
    CHECK (q.getClip() != nullptr && q.getClip()->bars == 2 && std::abs (q.getClip()->audio.getNumSamples() - clip->audio.getNumSamples()) < 2);
}

// ---- icon ----
static juce::Image makeIcon (int sz)
{
    juce::Image img (juce::Image::ARGB, sz, sz, true);
    juce::Graphics g (img);
    const float s = (float) sz;
    const juce::Rectangle<float> r (s * 0.04f, s * 0.04f, s * 0.92f, s * 0.92f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff1a2040), s * 0.2f, 0.0f, juce::Colour (0xff080a16), s * 0.8f, s, false));
    g.fillRoundedRectangle (r, s * 0.2f);
    g.setColour (juce::Colour (0x40ffffff)); g.drawRoundedRectangle (r.reduced (1.0f), s * 0.2f, s * 0.008f);
    const float hs[5] = { 0.20f, 0.36f, 0.55f, 0.32f, 0.18f };
    const juce::Colour c0 (0xffff7a59), c1 (0xff3cd6e6);
    for (int i = 0; i < 5; ++i)
    {
        const float x = s * (0.20f + 0.13f * i), h = s * hs[i] * 1.15f, y = s * 0.62f - h;
        const auto c = c0.interpolatedWith (c1, i / 4.0f);
        g.setColour (c.withAlpha (0.28f)); g.fillRoundedRectangle (x - s * 0.02f, y - s * 0.02f, s * 0.10f, h + s * 0.04f, s * 0.05f);
        g.setColour (c); g.fillRoundedRectangle (x, y, s * 0.065f, h, s * 0.032f);
    }
    g.setColour (juce::Colour (0xffffd9cc)); g.fillEllipse (s * 0.66f, s * 0.14f, s * 0.12f, s * 0.12f);
    g.setGradientFill (juce::ColourGradient (juce::Colours::white, s * 0.2f, 0.0f, c0, s * 0.8f, 0.0f, false));
    g.setFont (juce::Font (juce::FontOptions (s * 0.11f, juce::Font::bold)));
    g.drawText ("MUSIC", juce::Rectangle<float> (0.0f, s * 0.70f, s, s * 0.14f), juce::Justification::centred);
    g.setColour (juce::Colour (0xff8790ad)); g.setFont (juce::Font (juce::FontOptions (s * 0.06f)));
    g.drawText ("by DSK", juce::Rectangle<float> (0.0f, s * 0.82f, s, s * 0.08f), juce::Justification::centred);
    return img;
}

static juce::MemoryBlock pngOf (const juce::Image& img) { juce::MemoryOutputStream m; juce::PNGImageFormat().writeImageToStream (img, m); return m.getMemoryBlock(); }

static int cmdIcon (const juce::File& dir)
{
    dir.createDirectory();
    dir.getChildFile ("music-icon.png").replaceWithData (pngOf (makeIcon (512)).getData(), pngOf (makeIcon (512)).getSize());
    { auto b = pngOf (makeIcon (128)); dir.getChildFile ("music-icon-small.png").replaceWithData (b.getData(), b.getSize()); }
    // .ico with PNG payloads (Vista+): 256, 64, 48, 32, 16
    const int sizes[] = { 256, 64, 48, 32, 16 };
    juce::MemoryOutputStream ico;
    ico.writeShort (0); ico.writeShort (1); ico.writeShort ((short) std::size (sizes));
    std::vector<juce::MemoryBlock> pngs; for (int s : sizes) pngs.push_back (pngOf (makeIcon (s)));
    int offset = 6 + 16 * (int) std::size (sizes);
    for (size_t i = 0; i < std::size (sizes); ++i)
    {
        ico.writeByte ((char) (sizes[i] == 256 ? 0 : sizes[i])); ico.writeByte ((char) (sizes[i] == 256 ? 0 : sizes[i]));
        ico.writeByte (0); ico.writeByte (0); ico.writeShort (1); ico.writeShort (32);
        ico.writeInt ((int) pngs[i].getSize()); ico.writeInt (offset); offset += (int) pngs[i].getSize();
    }
    for (auto& p : pngs) ico.write (p.getData(), p.getSize());
    dir.getChildFile ("music.ico").replaceWithData (ico.getData(), ico.getDataSize());
    std::printf ("icons written to %s\n", dir.getFullPathName().toRawUTF8());
    return 0;
}

// ---- screenshots ----
static juce::Image snap (juce::Component& c) { return c.createComponentSnapshot (c.getLocalBounds(), true, 1.0f); }
static void save (const juce::Image& img, const juce::File& f) { f.deleteFile(); if (auto os = f.createOutputStream()) juce::PNGImageFormat().writeImageToStream (img, *os); }

static int cmdScreenshot (const juce::File& dir, const juce::String& lang, const juce::File& demo)
{
    dir.createDirectory();
    forcedLanguage() = lang;
    settingsOverrideFile() = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("mbd-shot-settings.xml");
    settingsOverrideFile().deleteFile();
    MusicProcessor proc;
    proc.settings.setEnglish (lang == "en");
    proc.settings.setModelsDir (juce::File ("C:/Users/You/Music by DSK models"));
    proc.settings.setActiveModel ("magenta-small");
    testForceInstalled() = true;
    proc.prepareToPlay (48000.0, 512);
    auto clip = std::make_shared<Clip>();
    clip->bars = 4; clip->bpm = 90.0; clip->loop = true; clip->sampleRate = 48000.0;
    juce::AudioFormatManager fm; fm.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> rd (demo.existsAsFile() ? fm.createReaderFor (demo) : nullptr);
    if (rd != nullptr)
    {
        juce::AudioBuffer<float> raw ((int) rd->numChannels, (int) rd->lengthInSamples);
        rd->read (&raw, 0, (int) rd->lengthInSamples, 0, true, true);
        dsp::FitOptions o; o.targetBpm = 90.0; o.bars = 4; o.loop = true; o.tempoLock = false;
        clip->audio = dsp::fitToGrid (raw, rd->sampleRate, o).audio; clip->sampleRate = rd->sampleRate;
    }
    else clip->audio = sine (220.0, dsp::secondsForBars (4, 90, 4, 4), 48000.0);
    clip->name = "Cinematic ambient piano and strings, slow, emotional  (seed 42)";
    clip->prompt = "Cinematic ambient piano and strings";

    auto ed = std::make_unique<MusicEditor> (proc);
    ed->setSize (kDesignW, kDesignH);
    const juce::String prompt = "Cinematic ambient piano and strings, slow, emotional, wide reverb, warm and intimate";
    ed->setDemoState (prompt, nullptr);
    juce::MessageManager::getInstance()->runDispatchLoopUntil (300);
    save (snap (*ed), dir.getChildFile ("main.png"));
    ed->setDemoState (prompt, clip);
    juce::MessageManager::getInstance()->runDispatchLoopUntil (300);
    save (snap (*ed), dir.getChildFile ("result.png"));
    ed->getStage().progressFn = [] { return 0.62f; };
    ed->getStage().phaseFn = [] { return L ("Componiendo el audio...", "Composing the audio..."); };
    ed->getStage().setBusy (true);
    juce::MessageManager::getInstance()->runDispatchLoopUntil (400);
    save (snap (*ed), dir.getChildFile ("generating.png"));
    ed->getStage().setBusy (false);
    const char* names[] = { "guide", "models", "settings", "advanced", "prompts" };
    ui::savePrompts (proc.settings, { { "Rainy lo-fi", "Lo-fi hip hop beat, dusty vinyl, mellow Rhodes piano, soft drums, rainy night", "" },
                                  { "Epic trailer", "Epic orchestral trailer music, taiko drums, powerful brass, rising strings", "" },
                                  { "Warm ambient", "Cinematic ambient piano and strings, slow, emotional, wide reverb", "" } });
    for (int i = 1; i <= 5; ++i)
    {
        testForceInstalled() = (i != 2);   // the models panel is shown as on a first run
        ed->openOverlay (i);
        juce::MessageManager::getInstance()->runDispatchLoopUntil (400);
        save (snap (*ed), dir.getChildFile (juce::String (names[i - 1]) + ".png"));
        juce::MessageManager::getInstance()->runDispatchLoopUntil (50);
    }
    ed.reset();
    std::printf ("screenshots in %s\n", dir.getFullPathName().toRawUTF8());
    return 0;
}


// ---- real end-to-end helpers (they download / run the engine) ----
static int cmdInstall (const juce::String& id, const juce::File& models)
{
    Settings st; st.setModelsDir (models);
    Installer inst (st, id);
    inst.startThread();
    juce::String last;
    while (inst.isThreadRunning())
    {
        const auto s = inst.state();
        const auto line = s.phase + " " + juce::String (juce::roundToInt (s.progress * 100.0)) + " %";
        if (line != last) { std::printf ("%s\n", line.toRawUTF8()); std::fflush (stdout); last = line; }
        juce::Thread::sleep (1000);
    }
    const auto s = inst.state();
    std::printf (s.failed ? "FAILED: %s\n" : "DONE (worker %s)\n", s.failed ? s.error.toRawUTF8() : (isWorkerInstalled (st) ? "ok" : "missing"));
    return s.failed ? 1 : 0;
}

static int cmdGenerate (const juce::String& id, const juce::File& models, const juce::File& outDir, const juce::String& prompt, int bars, double bpm, const juce::String& backend)
{
    Settings st; st.setModelsDir (models);
    GenParams p; p.modelId = id; p.prompt = prompt; p.bars = bars; p.bpm = bpm; p.backend = backend; p.loop = true;
    Generator gen (st, p);
    gen.startThread();
    juce::String last;
    while (gen.isThreadRunning())
    {
        const auto line = gen.phase() + "  " + juce::String (juce::roundToInt (gen.progress() * 100.0f)) + " %";
        if (line != last) { std::printf ("%s\n", line.toRawUTF8()); std::fflush (stdout); last = line; }
        juce::Thread::sleep (500);
    }
    const auto& r = gen.result();
    if (! r.ok) { std::printf ("FAILED: %s\n", r.error.toRawUTF8()); return 1; }
    outDir.createDirectory();
    juce::WavAudioFormat w;
    auto write = [&] (const juce::String& name, const juce::AudioBuffer<float>& b)
    {
        std::unique_ptr<juce::OutputStream> os = outDir.getChildFile (name).createOutputStream();
        if (auto wr = w.createWriterFor (os, juce::AudioFormatWriterOptions {}.withSampleRate (r.sampleRate).withNumChannels (b.getNumChannels()).withBitsPerSample (24))) wr->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
    };
    write ("raw.wav", r.raw); write ("fitted.wav", r.fitted);
    std::printf ("OK backend=%s raw=%.2fs fitted=%.2fs detectedBpm=%.2f stretch=%.4f -> %s\n", r.backendUsed.toRawUTF8(), r.seconds, (double) r.fitted.getNumSamples() / r.sampleRate, r.detectedBpm, r.stretch, outDir.getFullPathName().toRawUTF8());
    return 0;
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    const juce::String cmd = argc > 1 ? argv[1] : "";
    if (cmd == "test")
    {
        testDsp(); testCatalog(); testProcessor();
        std::printf (failures == 0 ? "ALL TESTS PASSED\n" : "%d FAILURE(S)\n", failures);
        return failures == 0 ? 0 : 1;
    }
    if (cmd == "icon" && argc > 2) return cmdIcon (juce::File::getCurrentWorkingDirectory().getChildFile (argv[2]));
    if (cmd == "screenshot" && argc > 2)
        return cmdScreenshot (juce::File::getCurrentWorkingDirectory().getChildFile (argv[2]), argc > 3 ? argv[3] : "en",
                              argc > 4 ? juce::File::getCurrentWorkingDirectory().getChildFile (argv[4]) : juce::File());
    if (cmd == "install" && argc > 3) return cmdInstall (argv[2], juce::File::getCurrentWorkingDirectory().getChildFile (argv[3]));
    if (cmd == "generate" && argc > 5)
        return cmdGenerate (argv[2], juce::File::getCurrentWorkingDirectory().getChildFile (argv[3]), juce::File::getCurrentWorkingDirectory().getChildFile (argv[4]), argv[5],
                            argc > 6 ? juce::String (argv[6]).getIntValue() : 4, argc > 7 ? juce::String (argv[7]).getDoubleValue() : 100.0, argc > 8 ? argv[8] : "auto");
    std::fprintf (stderr, "usage: MusicTool test | icon <dir> | screenshot <dir> [en|es] [demo.wav] | install <modelId> <modelsDir> | generate <modelId> <modelsDir> <outDir> <prompt> [bars] [bpm] [auto|gpu|cpu]\n");
    return 2;
}
