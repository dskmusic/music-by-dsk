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

// soft, swung drum pattern + a pad: harder than a click track
static juce::AudioBuffer<float> softGroove (double bpm, double seconds, double sr)
{
    juce::AudioBuffer<float> b (2, (int) (seconds * sr)); b.clear();
    juce::Random rnd (11);
    const double beat = 60.0 / bpm * sr;
    auto hit = [&] (double at, float amp, bool kick)
    {
        const int i0 = (int) at;
        for (int i = 0; i < (int) ((kick ? 0.12 : 0.05) * sr) && i0 + i < b.getNumSamples(); ++i)
        {
            const float env = std::exp (-(float) i / ((kick ? 0.03f : 0.008f) * (float) sr));
            const float v = kick ? std::sin (juce::MathConstants<float>::twoPi * 60.0f * (float) i / (float) sr) * env : (rnd.nextFloat() * 2.0f - 1.0f) * env;
            for (int c = 0; c < 2; ++c) b.addSample (c, i0 + i, v * amp);
        }
    };
    for (int k = 0; k * beat < b.getNumSamples(); ++k)
    {
        hit (k * beat, 0.35f, k % 2 == 0);                       // soft kick on 1 and 3, snare-ish on 2 and 4
        hit (k * beat + beat * 0.5 + beat * 0.12, 0.12f, false); // swung off-beat hat
    }
    for (int i = 0; i < b.getNumSamples(); ++i) { const float v = 0.08f * std::sin (juce::MathConstants<float>::twoPi * 220.0f * (float) i / (float) sr); b.addSample (0, i, v); b.addSample (1, i, v); }
    return b;
}

static void testDsp()
{
    {   // the models drift 6-17 % from the asked tempo: the lock must still land on the grid
        const double sr = 48000.0;
        for (double actual : { 112.0, 92.0, 123.0 })
        {
            const auto g = softGroove (actual, 14.0, sr);
            double conf = 0.0;
            const double det = dsp::detectBpm (g, sr, 100.0 * 0.80, 100.0 * 1.25, &conf);
            std::printf ("groove actual=%.1f det=%.2f conf=%.2f\n", actual, det, conf);
            CHECK (std::abs (det - actual) < actual * 0.012);
            dsp::FitOptions o; o.targetBpm = 100.0; o.bars = 4; o.loop = false; o.tempoLock = true;
            auto fit = dsp::fitToGrid (g, sr, o);
            CHECK (fit.audio.getNumSamples() == (int) std::llround (dsp::secondsForBars (4, 100, 4, 4) * sr));
            double c2 = 0.0;
            const double again = dsp::detectBpm (fit.audio, sr, 94.0, 106.0, &c2);
            CHECK (std::abs (again - 100.0) < 1.0);                                  // after fitting, the music IS at the target tempo
        }
    }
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
    std::printf ("pad conf=%.2f\n", confPad);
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

static void testMidi()
{
    const double sr = 44100.0, bpm = 100.0, beat = 60.0 / bpm;
    // bass: A1 C2 E2 G1, one beat each, with a small gap
    juce::AudioBuffer<float> b (2, (int) (4 * beat * sr)); b.clear();
    const int notes[4] = { 33, 36, 40, 31 };
    for (int k = 0; k < 4; ++k)
        for (int i = 0; i < (int) (beat * 0.85 * sr); ++i)
        {
            const double hz = 440.0 * std::pow (2.0, (notes[k] - 69) / 12.0);
            const float env = std::min (1.0f, i / 400.0f) * 0.5f;
            const float v = env * (std::sin (juce::MathConstants<double>::twoPi * hz * i / sr) + 0.3f * std::sin (juce::MathConstants<double>::twoPi * 2 * hz * i / sr));
            const int idx = (int) (k * beat * sr) + i; b.setSample (0, idx, v); b.setSample (1, idx, v);
        }
    const auto bl = midi::bassLine (b, sr, bpm);
    CHECK (bl.size() == 4);
    for (size_t i = 0; i < bl.size() && i < 4; ++i) { CHECK (bl[i].note == notes[i]); CHECK (std::abs (bl[i].startBeat - (double) i) <= 0.26); }
    // drums: kick on every beat (60 Hz burst), hat on the off-beats (noise burst)
    juce::AudioBuffer<float> d (2, (int) (4 * beat * sr)); d.clear();
    juce::Random rnd (3);
    for (int k = 0; k < 4; ++k)
    {
        for (int i = 0; i < (int) (0.15 * sr); ++i) { const int idx = (int) (k * beat * sr) + i; if (idx < d.getNumSamples()) d.addSample (0, idx, 0.6f * std::exp (-i / (0.04f * (float) sr)) * std::sin (juce::MathConstants<float>::twoPi * 60.0f * (float) i / (float) sr)); }
        for (int i = 0; i < (int) (0.03 * sr); ++i) { const int idx = (int) ((k + 0.5) * beat * sr) + i; if (idx < d.getNumSamples()) d.addSample (0, idx, 0.3f * std::exp (-i / (0.006f * (float) sr)) * (rnd.nextFloat() * 2.0f - 1.0f)); }
    }
    const auto dh = midi::drumHits (d, sr, bpm);
    int kicks = 0, hats = 0; for (auto& h : dh) { kicks += h.note == 36; hats += h.note == 42; }
    CHECK (kicks >= 3 && kicks <= 5);
    CHECK (hats >= 3);
    const auto f = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("mbd-test.mid");
    CHECK (midi::writeFile (f, bl, {}, dh, bpm, 4, 4));
    juce::FileInputStream in (f); juce::MidiFile mf; CHECK (in.openedOk() && mf.readFrom (in) && mf.getNumTracks() == 3);
    f.deleteFile();
}

static void testChords()
{
    const double sr = 44100.0, bpm = 100.0, beat = 60.0 / bpm;
    juce::AudioBuffer<float> b (2, (int) (4 * beat * sr)); b.clear();
    auto tone = [&] (double hz, int fromBeat, int beats)
    {
        for (int i = (int) (fromBeat * beat * sr); i < (int) ((fromBeat + beats) * beat * sr) && i < b.getNumSamples(); ++i)
        {
            const float v = 0.15f * (std::sin (juce::MathConstants<double>::twoPi * hz * i / sr) + 0.4f * std::sin (juce::MathConstants<double>::twoPi * 2 * hz * i / sr));
            b.addSample (0, i, v); b.addSample (1, i, v);
        }
    };
    for (double hz : { 261.63, 329.63, 392.0 }) tone (hz, 0, 2);    // C major
    for (double hz : { 220.0, 261.63, 329.63 }) tone (hz, 2, 2);    // A minor
    const auto c = midi::chords (b, sr, bpm);
    CHECK (c.size() == 6);
    if (c.size() == 6)
    {
        CHECK (c[0].note == 48 && c[1].note == 52 && c[2].note == 55 && std::abs (c[0].startBeat) < 0.01 && std::abs (c[0].lenBeat - 2.0) < 0.01);
        CHECK (c[3].note == 57 && c[4].note == 60 && c[5].note == 64 && std::abs (c[3].startBeat - 2.0) < 0.01);
    }
}

static void testCatalog()
{
    juce::StringArray ids;
    for (auto& m : catalog())
    {
        CHECK (! ids.contains (m.id)); ids.add (m.id);
        CHECK (! m.files.empty());
        for (auto& f : m.files) { if (f.size > 1000000) CHECK (f.sha256.length() == 64); CHECK (f.size > 0); CHECK (f.url.startsWith ("https://")); }   // small sidecar files have no SHA, only a size check
        if (m.tier == "tool") continue;
        GenParams p; p.modelId = m.id; p.prompt = "test"; p.bars = 4; p.bpm = 100;
        auto a = Generator::buildArgs (m, p, juce::File ("/m"), "cpu", 8.0, 5, juce::File ("/o.wav"));
        CHECK (a.contains ("--backend") && a.contains ("cpu") && a.contains ("--out"));
        if (m.family == "yue2") { const auto j = a.joinIntoString (" "); CHECK (j.contains ("semantic_max_tokens=") && j.contains ("style=") && j.contains ("yue2.model_gguf") && a.contains ("[instrumental]")); }
        if (m.family == "ace_step") { CHECK (a.joinIntoString (" ").contains ("keyscale=")); CHECK (a.joinIntoString (" ").contains ("timesignature=4")); CHECK (a.joinIntoString (" ").contains ("bpm=100")); CHECK (a.contains ("[Instrumental]")); CHECK (a[a.indexOf ("--text") + 1].contains ("100 BPM")); }
        p.vocals = true; p.lyrics = "la la";
        if (m.family == "ace_step") CHECK (Generator::buildArgs (m, p, juce::File ("/m"), "cpu", 8.0, 5, juce::File ("/o.wav")).contains ("la la"));
        CHECK (Generator::requestedSeconds (m, p) >= 4.0);
    }
    {   // layer route: lego + track name + the source clip
        const auto* ace = findModel ("ace-turbo"); GenParams p; p.route = "lego"; p.trackName = "bass"; p.prompt = "sub bass";
        const auto a = Generator::buildArgs (*ace, p, juce::File ("/m"), "cpu", 8.0, 1, juce::File ("/o.wav"), juce::File ("/src.wav")).joinIntoString (" ");
        CHECK (a.contains ("--task-route lego") && a.contains ("track_name=bass") && a.contains ("--audio"));
    }
    {   // short requests are lifted to each model's safe minimum (Stable Audio 3 made noise below ~5 s)
        GenParams p; p.bars = 1; p.bpm = 160; p.loop = false; p.tempoLock = false;
        CHECK (Generator::requestedSeconds (*findModel ("sa3-small"), p) >= 8.0);
        CHECK (Generator::requestedSeconds (*findModel ("ace-turbo"), p) >= 10.0);
        CHECK (Generator::requestedSeconds (*findModel ("magenta-small"), p) >= 4.0);
        juce::AudioBuffer<float> noisy (2, 44100), clean (2, 44100); juce::Random rnd (1);
        for (int i = 0; i < 44100; ++i) { const float n = rnd.nextFloat() > 0.5f ? 1.0f : -1.0f; noisy.setSample (0, i, n); noisy.setSample (1, i, n); const float v = 0.3f * std::sin (0.05f * (float) i); clean.setSample (0, i, v); clean.setSample (1, i, v); }
        CHECK (Generator::looksBroken (noisy));
        CHECK (! Generator::looksBroken (clean));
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
    {   // a clip played once stops and rewinds by itself; Stop and a new clip also go back to the start
        auto once = std::make_shared<Clip>();
        once->audio = sine (300.0, dsp::secondsForBars (1, 120, 4, 4), 48000.0); once->sampleRate = 48000.0; once->bpm = 120.0; once->bars = 1; once->loop = false;
        p.setClip (once);
        p.processBlock (b, m);
        p.standalonePlaying = true;
        for (int i = 0; i < 420; ++i) p.processBlock (b, m);          // > 2 s: the end has been reached
        CHECK (! p.standalonePlaying.load());
        p.standalonePlaying = true;                                    // press play again: it must sound at once, no manual rewind
        float pk2 = 0.0f;
        for (int i = 0; i < 40; ++i) { p.processBlock (b, m); pk2 = juce::jmax (pk2, b.getMagnitude (0, 256)); }
        CHECK (pk2 > 0.2f);
        p.standalonePlaying = false; p.rewindRequest = true;           // Stop
        p.processBlock (b, m);
        p.setClip (clip);                                              // generating again also stops and rewinds
        CHECK (! p.standalonePlaying.load());
    }
    {   // the last generation is remembered even without a saved project: a brand-new instance loads it
        for (int i = 0; i < 80 && ! settingsOverrideFile().getParentDirectory().getChildFile ("mbd-data/last-clip.json").existsAsFile(); ++i) juce::Thread::sleep (100);   // the clip is written by a background thread
        juce::Thread::sleep (300);
        MusicProcessor fresh;
        CHECK (fresh.getClip() != nullptr && fresh.getClip()->bars == clip->bars && std::abs (fresh.getClip()->audio.getNumSamples() - clip->audio.getNumSamples()) < 2);
    }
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
    // seven symmetric bars (a waveform, loudest in the middle), centred above the name
    const float hs[7] = { 0.14f, 0.26f, 0.40f, 0.52f, 0.40f, 0.26f, 0.14f };
    const juce::Colour cA (0xffff7a59), cB (0xff8a6bff), cC (0xff3cd6e6);
    const float pitch = 0.098f, bw = 0.066f, x0 = 0.5f - (6 * pitch + bw) * 0.5f, cy = 0.40f;
    g.setGradientFill (juce::ColourGradient (cB.withAlpha (0.22f), s * 0.5f, s * cy, juce::Colour (0x00000000), s * 0.5f, s * 0.04f, true));
    g.fillRect (s * 0.10f, s * 0.08f, s * 0.80f, s * 0.64f);
    for (int i = 0; i < 7; ++i)
    {
        const float u = i / 6.0f, h = s * hs[i], x = s * (x0 + pitch * i), y = s * cy - h * 0.5f;
        const auto c = u < 0.5f ? cA.interpolatedWith (cB, u * 2.0f) : cB.interpolatedWith (cC, (u - 0.5f) * 2.0f);
        g.setColour (c.withAlpha (0.28f)); g.fillRoundedRectangle (x - s * 0.015f, y - s * 0.015f, s * (bw + 0.03f), h + s * 0.03f, s * 0.045f);
        g.setColour (c); g.fillRoundedRectangle (x, y, s * bw, h, s * 0.033f);
    }
    g.setGradientFill (juce::ColourGradient (juce::Colours::white, s * 0.2f, 0.0f, cA, s * 0.8f, 0.0f, false));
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
    {   // SFX mode: an effect clip (no bar grid), prompt in English
        auto sfx = std::make_shared<Clip>();
        sfx->sfx = true; sfx->loop = true; sfx->bpm = 100.0; sfx->bars = 1; sfx->sampleRate = 48000.0;
        sfx->audio.setSize (2, (int) (3.0 * 48000.0));
        juce::Random rnd (17);
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < sfx->audio.getNumSamples(); ++i)
            {
                const double t = (double) i / 48000.0;
                const double env = 0.55 + 0.35 * std::sin (t * juce::MathConstants<double>::twoPi * 6.0) * std::sin (t * juce::MathConstants<double>::twoPi * 0.7);
                sfx->audio.setSample (c, i, (float) (env * (0.35 * std::sin (t * juce::MathConstants<double>::twoPi * 62.0) + 0.25 * (rnd.nextFloat() * 2.0f - 1.0f) * std::sin (t * 20.0))));
            }
        sfx->name = "Old diesel engine idling, steady, continuous  (seed 17)";
        sfx->prompt = "Old diesel engine idling, steady, continuous";
        ed->setDemoState (prompt, nullptr);
        MusicEditor::DemoState d; d.prompt = sfx->prompt; d.mode = 4; d.bars = 3;
        ed->setDemo (d, sfx);
        juce::MessageManager::getInstance()->runDispatchLoopUntil (300);
        save (snap (*ed), dir.getChildFile ("sfx.png"));
        ed->setDemoState (prompt, clip);
        juce::MessageManager::getInstance()->runDispatchLoopUntil (300);
    }
    ed->getStage().progressFn = [] { return 0.62f; };
    ed->getStage().phaseFn = [] { return L ("Componiendo el audio...", "Composing the audio..."); };
    ed->getStage().setBusy (true);
    juce::MessageManager::getInstance()->runDispatchLoopUntil (400);
    save (snap (*ed), dir.getChildFile ("generating.png"));
    ed->getStage().setBusy (false);
    const char* names[] = { "guide", "models", "settings", "advanced", "prompts", "help", "lyrics" };
    ui::savePrompts (proc.settings, { { "Rainy lo-fi", "Lo-fi hip hop beat, dusty vinyl, mellow Rhodes piano, soft drums, rainy night", "" },
                                  { "Epic trailer", "Epic orchestral trailer music, taiko drums, powerful brass, rising strings", "" },
                                  { "Warm ambient", "Cinematic ambient piano and strings, slow, emotional, wide reverb", "" } });
    ui::savePrompts (proc.settings, { { "Sunrise ballad", "", "[verse]\nSoft morning light is touching the window\nI hear the city waking below\n[chorus]\nStay with the rhythm, let it carry us home" }, { "Night drive", "", "[verse]\nNeon rain on the empty road\n[chorus]\nKeep on driving, never slow" } }, 1);
    for (int i = 1; i <= 7; ++i)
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
    p.lyrics = juce::SystemStats::getEnvironmentVariable ("MBD_LYRICS", {}); p.vocals = p.lyrics.isNotEmpty();   // e.g. for YuE2
    Generator gen (st, p);
    gen.startThread();
    juce::String last;
    const int cancelAfter = juce::SystemStats::getEnvironmentVariable ("MBD_CANCEL_AFTER_MS", "0").getIntValue();
    const auto t0 = juce::Time::getMillisecondCounter(); bool cancelled = false;
    while (gen.isThreadRunning())
    {
        const auto line = gen.phase() + "  " + juce::String (juce::roundToInt (gen.progress() * 100.0f)) + " %";
        if (line != last) { std::printf ("%s\n", line.toRawUTF8()); std::fflush (stdout); last = line; }
        if (cancelAfter > 0 && ! cancelled && juce::Time::getMillisecondCounter() - t0 > (juce::uint32) cancelAfter) { gen.cancel(); cancelled = true; }
        juce::Thread::sleep (200);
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


// MusicTool fit <raw.wav> <bpm> <bars> <out.wav> : run the DAW-grid fitting on a real render and report what it did
static int cmdFit (const juce::File& in, double bpm, int bars, const juce::File& out)
{
    juce::AudioFormatManager fm; fm.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> rd (fm.createReaderFor (in));
    if (rd == nullptr) { std::printf ("cannot read input\n"); return 1; }
    juce::AudioBuffer<float> raw ((int) rd->numChannels, (int) rd->lengthInSamples);
    rd->read (&raw, 0, (int) rd->lengthInSamples, 0, true, true);
    dsp::FitOptions o; o.targetBpm = bpm; o.bars = bars; o.loop = true; o.tempoLock = true;
    auto fr = dsp::fitToGrid (raw, rd->sampleRate, o);
    std::unique_ptr<juce::OutputStream> os = out.createOutputStream();
    juce::WavAudioFormat w;
    if (auto wr = w.createWriterFor (os, juce::AudioFormatWriterOptions {}.withSampleRate (rd->sampleRate).withNumChannels (fr.audio.getNumChannels()).withBitsPerSample (24))) wr->writeFromAudioSampleBuffer (fr.audio, 0, fr.audio.getNumSamples());
    std::printf ("detected=%.2f stretch=%.4f raw=%.2fs fitted=%.2fs\n", fr.detectedBpm, fr.stretchRatio, (double) raw.getNumSamples() / rd->sampleRate, (double) fr.audio.getNumSamples() / rd->sampleRate);
    return 0;
}


// MusicTool stems <clip.wav> <modelsDir> <outputDir> : real stem separation through the same code the plugin uses
static int cmdStems (const juce::File& in, const juce::File& models, const juce::File& outDir)
{
    Settings st; st.setModelsDir (models); st.setOutputDir (outDir);
    juce::AudioFormatManager fm; fm.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> rd (fm.createReaderFor (in));
    if (rd == nullptr) { std::puts ("cannot read input"); return 1; }
    juce::AudioBuffer<float> buf ((int) rd->numChannels, (int) rd->lengthInSamples);
    rd->read (&buf, 0, (int) rd->lengthInSamples, 0, true, true);
    StemJob job (st, buf, rd->sampleRate, "demo");
    job.startThread();
    while (job.isThreadRunning()) juce::Thread::sleep (200);
    const auto r = job.state();
    if (r.failed) { std::puts (("FAILED: " + r.error).toRawUTF8()); return 1; }
    for (auto& p : r.stems) std::puts ((p.first + " -> " + p.second.getFullPathName()).toRawUTF8());
    return 0;
}

// MusicTool layer <clip.wav> <modelsDir> <outDir> <track> <prompt> [bpm] [bars] : real "lego" layer through the plugin's code
static int cmdLayer (const juce::File& in, const juce::File& models, const juce::File& outDir, const juce::String& track, const juce::String& prompt, double bpm, int bars)
{
    Settings st; st.setModelsDir (models);
    juce::AudioFormatManager fm; fm.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> rd (fm.createReaderFor (in));
    if (rd == nullptr) { std::puts ("cannot read input"); return 1; }
    auto src = std::make_shared<juce::AudioBuffer<float>> ((int) rd->numChannels, (int) rd->lengthInSamples);
    rd->read (src.get(), 0, (int) rd->lengthInSamples, 0, true, true);
    GenParams p; p.modelId = "ace-turbo"; p.prompt = prompt; p.route = "lego"; p.trackName = track; p.source = src; p.sourceRate = rd->sampleRate;
    p.bpm = bpm; p.bars = bars; p.backend = "cpu";
    Generator gen (st, p);
    gen.startThread();
    while (gen.isThreadRunning()) juce::Thread::sleep (300);
    const auto& r = gen.result();
    if (! r.ok) { std::puts (("FAILED: " + r.error).toRawUTF8()); return 1; }
    outDir.createDirectory();
    std::unique_ptr<juce::OutputStream> os = outDir.getChildFile ("layer.wav").createOutputStream();
    juce::WavAudioFormat w;
    if (auto wr = w.createWriterFor (os, juce::AudioFormatWriterOptions {}.withSampleRate (r.sampleRate).withNumChannels (r.fitted.getNumChannels()).withBitsPerSample (24))) wr->writeFromAudioSampleBuffer (r.fitted, 0, r.fitted.getNumSamples());
    std::puts (("OK layer " + juce::String ((double) r.fitted.getNumSamples() / r.sampleRate, 2) + " s -> " + outDir.getFullPathName()).toRawUTF8());
    return 0;
}

// MusicTool midi <stemsDir> <bpm> <out.mid> : real stems -> MIDI (beta)
static int cmdMidi (const juce::File& dir, double bpm, const juce::File& out)
{
    juce::AudioFormatManager fm; fm.registerBasicFormats();
    auto load = [&] (const char* n, juce::AudioBuffer<float>& b, double& sr)
    {
        std::unique_ptr<juce::AudioFormatReader> rd (fm.createReaderFor (dir.getChildFile (juce::String (n) + ".wav")));
        if (rd == nullptr) return false;
        b.setSize ((int) rd->numChannels, (int) rd->lengthInSamples); rd->read (&b, 0, (int) rd->lengthInSamples, 0, true, true); sr = rd->sampleRate; return true;
    };
    juce::AudioBuffer<float> bb, dd; double sb = 44100.0, sd = 44100.0;
    std::vector<midi::Note> bass, drums;
    if (load ("bass", bb, sb)) bass = midi::bassLine (bb, sb, bpm);
    if (load ("drums", dd, sd)) drums = midi::drumHits (dd, sd, bpm);
    int k = 0, sn = 0, h = 0; for (auto& d : drums) { k += d.note == 36; sn += d.note == 38; h += d.note == 42; }
    std::puts (("bass notes " + juce::String ((int) bass.size()) + " | drums kick " + juce::String (k) + " snare " + juce::String (sn) + " hat " + juce::String (h)).toRawUTF8());
    for (size_t i = 0; i < bass.size() && i < 12; ++i) std::puts (("  bass beat " + juce::String (bass[i].startBeat, 2) + " len " + juce::String (bass[i].lenBeat, 2) + " note " + juce::String (bass[i].note)).toRawUTF8());
    return midi::writeFile (out, bass, {}, drums, bpm, 4, 4) ? 0 : 1;
}

int runFrames (const juce::File& dir, bool trailer);   // tests/Video.cpp

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    const juce::String cmd = argc > 1 ? argv[1] : "";
    if (cmd == "test")
    {
        settingsOverrideFile() = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("mbd-test-settings.xml");   // never read or write the user's real data
        testDsp(); testMidi(); testChords(); testCatalog(); testProcessor();
        std::printf (failures == 0 ? "ALL TESTS PASSED\n" : "%d FAILURE(S)\n", failures);
        return failures == 0 ? 0 : 1;
    }
    if (cmd == "icon" && argc > 2) return cmdIcon (juce::File::getCurrentWorkingDirectory().getChildFile (argv[2]));
    if (cmd == "screenshot" && argc > 2)
        return cmdScreenshot (juce::File::getCurrentWorkingDirectory().getChildFile (argv[2]), argc > 3 ? argv[3] : "en",
                              argc > 4 ? juce::File::getCurrentWorkingDirectory().getChildFile (argv[4]) : juce::File());
    if (cmd == "fit" && argc > 5) return cmdFit (juce::File::getCurrentWorkingDirectory().getChildFile (argv[2]), juce::String (argv[3]).getDoubleValue(), juce::String (argv[4]).getIntValue(), juce::File::getCurrentWorkingDirectory().getChildFile (argv[5]));
    if (cmd == "stems" && argc > 4) return cmdStems (juce::File::getCurrentWorkingDirectory().getChildFile (argv[2]), juce::File::getCurrentWorkingDirectory().getChildFile (argv[3]), juce::File::getCurrentWorkingDirectory().getChildFile (argv[4]));
    if (cmd == "layer" && argc > 6) return cmdLayer (juce::File::getCurrentWorkingDirectory().getChildFile (argv[2]), juce::File::getCurrentWorkingDirectory().getChildFile (argv[3]), juce::File::getCurrentWorkingDirectory().getChildFile (argv[4]), argv[5], argv[6], argc > 7 ? juce::String (argv[7]).getDoubleValue() : 120.0, argc > 8 ? juce::String (argv[8]).getIntValue() : 4);
    if (cmd == "midi" && argc > 4) return cmdMidi (juce::File::getCurrentWorkingDirectory().getChildFile (argv[2]), juce::String (argv[3]).getDoubleValue(), juce::File::getCurrentWorkingDirectory().getChildFile (argv[4]));
    if (cmd == "frames" && argc > 3) return runFrames (juce::File::getCurrentWorkingDirectory().getChildFile (argv[2]), juce::String (argv[3]) == "trailer");
    if (cmd == "install" && argc > 3) return cmdInstall (argv[2], juce::File::getCurrentWorkingDirectory().getChildFile (argv[3]));
    if (cmd == "generate" && argc > 5)
        return cmdGenerate (argv[2], juce::File::getCurrentWorkingDirectory().getChildFile (argv[3]), juce::File::getCurrentWorkingDirectory().getChildFile (argv[4]), argv[5],
                            argc > 6 ? juce::String (argv[6]).getIntValue() : 4, argc > 7 ? juce::String (argv[7]).getDoubleValue() : 100.0, argc > 8 ? argv[8] : "auto");
    std::fprintf (stderr, "usage: MusicTool test | icon <dir> | screenshot <dir> [en|es] [demo.wav] | install <modelId> <modelsDir> | generate <modelId> <modelsDir> <outDir> <prompt> [bars] [bpm] [auto|gpu|cpu]\n");
    return 2;
}
