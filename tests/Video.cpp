// MusicTool frames <dir> demo|trailer : renders the REAL editor (offscreen) frame by frame with bilingual captions.
// ffmpeg then turns <dir>/f%05d.png + an audio track into the .mp4 (see the commands printed at the end).
#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace gx;
using namespace gx::ui;

namespace
{
std::shared_ptr<Clip> loadClip (const juce::File& f, double bpm, int bars, const juce::String& name, const juce::String& prompt)
{
    juce::AudioFormatManager fm; fm.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> rd (fm.createReaderFor (f));
    if (rd == nullptr) return nullptr;
    auto c = std::make_shared<Clip>();
    c->audio.setSize ((int) rd->numChannels, (int) rd->lengthInSamples);
    rd->read (&c->audio, 0, (int) rd->lengthInSamples, 0, true, true);
    c->sampleRate = rd->sampleRate; c->bpm = bpm; c->bars = bars; c->loop = true; c->name = name; c->prompt = prompt;
    return c;
}

void drawCaption (juce::Image& img, const juce::String& en, const juce::String& es)
{
    if (en.isEmpty()) return;
    juce::Graphics g (img);
    const float w = (float) img.getWidth(), h = (float) img.getHeight(), k = w / 1180.0f;
    g.setGradientFill (juce::ColourGradient (juce::Colours::transparentBlack, 0.0f, h - 190.0f * k, juce::Colour (0xf5080a16), 0.0f, h - 125.0f * k, false));
    g.fillRect (0.0f, h - 190.0f * k, w, 190.0f * k);
    g.setColour (juce::Colours::white); g.setFont (font (30.0f * k, true));
    g.drawText (en, 0, (int) (h - 104.0f * k), (int) w, (int) (40.0f * k), juce::Justification::centred);
    g.setColour (col::accent); g.setFont (font (21.0f * k));
    g.drawText (es, 0, (int) (h - 64.0f * k), (int) w, (int) (30.0f * k), juce::Justification::centred);
}

// a full-screen title / end card, drawn like the plugin's logo
juce::Image card (int w, int h, const juce::String& big, const juce::String& l1en, const juce::String& l1es, const juce::String& foot, float anim)
{
    juce::Image img (juce::Image::ARGB, w, h, true);
    juce::Graphics g (img);
    g.fillAll (col::bgDeep);
    g.setGradientFill (juce::ColourGradient (col::accent2.withAlpha (0.18f), w * 0.5f, h * 0.38f, juce::Colours::transparentBlack, w * 0.5f, 0.0f, true));
    g.fillRect (0, 0, w, h);
    const float k = (float) w / 1180.0f;
    const float x0 = w * 0.09f, base = h * 0.46f;                  // bars on the left, the name to their right, "by DSK" after it
    const float hs[7] = { 40.0f, 74.0f, 112.0f, 150.0f, 112.0f, 74.0f, 40.0f };
    for (int i = 0; i < 7; ++i)
    {
        const float u = i / 6.0f, pulse = 1.0f + 0.12f * (float) std::sin (anim * 3.0 + i * 0.8);
        const auto c = u < 0.5f ? col::accent.interpolatedWith (col::accent2, u * 2) : col::accent2.interpolatedWith (col::accent3, (u - 0.5f) * 2);
        const float bh = hs[i] * k * 1.5f * pulse;
        g.setColour (c.withAlpha (0.25f)); g.fillRoundedRectangle (x0 + i * 34.0f * k * 1.5f - 6 * k, base - bh * 0.5f - 6 * k, 30.0f * k * 1.5f, bh + 12 * k, 12 * k);
        g.setColour (c); g.fillRoundedRectangle (x0 + i * 34.0f * k * 1.5f, base - bh * 0.5f, 18.0f * k * 1.5f, bh, 9 * k);
    }
    g.setGradientFill (juce::ColourGradient (juce::Colours::white, w * 0.4f, 0.0f, col::accent, w * 0.75f, 0.0f, false));
    g.setFont (techFont (150.0f * k));
    const float textX = x0 + 333.0f * k + 70.0f * k;
    g.drawText (big, (int) textX, (int) (base - 110 * k), (int) (480 * k), (int) (170 * k), juce::Justification::centredLeft);
    g.setColour (col::textDim); g.setFont (font (34.0f * k));
    g.drawText ("by DSK", (int) (textX + 440.0f * k), (int) (base + 20 * k), (int) (200 * k), (int) (50 * k), juce::Justification::centredLeft);
    g.setColour (juce::Colours::white); g.setFont (font (40.0f * k, true));
    g.drawText (l1en, 0, (int) (h * 0.68f), w, (int) (56 * k), juce::Justification::centred);
    g.setColour (col::accent); g.setFont (font (30.0f * k));
    g.drawText (l1es, 0, (int) (h * 0.68f + 62 * k), w, (int) (44 * k), juce::Justification::centred);
    g.setColour (col::textDim); g.setFont (font (26.0f * k));
    g.drawText (foot, 0, (int) (h * 0.88f), w, (int) (40 * k), juce::Justification::centred);
    return img;
}

void save (const juce::Image& img, const juce::File& f)
{
    if (auto os = f.createOutputStream()) juce::PNGImageFormat().writeImageToStream (img, *os);
}

float smooth (float t) { t = juce::jlimit (0.0f, 1.0f, t); return t * t * (3.0f - 2.0f * t); }
}

int runFrames (const juce::File& dir, bool trailer)
{
    dir.createDirectory();
    if (juce::SystemStats::getEnvironmentVariable ("MBD_ONLY_CARDS", {}) != "1")   // a cards-only pass must keep the other frames
        for (auto& f : dir.findChildFiles (juce::File::findFiles, false, "f*.png")) f.deleteFile();
    forcedLanguage() = "en";
    settingsOverrideFile() = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("mbd-video-settings.xml");
    settingsOverrideFile().deleteFile();
    MusicProcessor proc;
    proc.settings.setEnglish (true);
    proc.settings.setModelsDir (juce::File ("C:/Users/You/Music by DSK models"));
    proc.settings.setActiveModel ("magenta-small");
    testForceInstalled() = true;
    proc.prepareToPlay (48000.0, 512);

    const auto cwd = juce::File::getCurrentWorkingDirectory();
    const auto lofi = loadClip (cwd.getChildFile (".spike/out/fitted.wav"), 90.0, 4, "Lo-fi hip hop beat, dusty vinyl, mellow Rhodes piano  (seed 4821)", "lofi");
    const auto techno = loadClip (cwd.getChildFile (".spike/out_techno/fit2.wav"), 120.0, 4, "Techno, driving four-on-the-floor kick  (seed 77)", "techno");
    const auto drums = loadClip (cwd.getChildFile (".spike/out_sa3_auto/fitted.wav"), 100.0, 4, "[SAMPLE] Tight punchy drum loop, dry  (seed 5)", "drums");
    if (lofi == nullptr || techno == nullptr || drums == nullptr) { std::puts ("missing clips in .spike (run the generate tests first)"); return 1; }
    const auto stems = cwd.getChildFile (".spike/stems_demo/demo-stems");

    auto ed = std::make_unique<MusicEditor> (proc);
    ed->setSize (kDesignW, kDesignH);
    double now = 0.0;
    virtualClock() = [&] { return now; };

    const int fps = 30, W = 1652, H = 1036;     // 1.4 x the 1180 x 740 design, ffmpeg pads it to 1920 x 1080
    const juce::String promptText = "Lo-fi hip hop beat, dusty vinyl, mellow Rhodes piano, soft drums, relaxed late night";
    struct Scene { double end; };
    // demo timeline (seconds): title 4 | typing 8 | bars 4 | generating 8 | result 12 | stems 8 | layer 6 | sample 6 | models 4 | guide 3 | end 5
    const double total = trailer ? 20.0 : 68.0;
    int frames = (int) (total * fps);
    int written = 0;
    for (int f = 0; f < frames; ++f)
    {
        const double t = (double) f / fps;
        now = t;
        MusicEditor::DemoState d;
        d.prompt = promptText; d.mode = 1; d.bars = 4; d.bpm = 90.0;
        juce::String en, es;
        std::shared_ptr<Clip> clip = nullptr;
        juce::Image img;
        auto play = [&] (double t0, const std::shared_ptr<Clip>& c) { d.playing = true; d.playBeat = (t - t0) * c->bpm / 60.0; };
        bool cardFrame = false;

        if (! trailer)
        {
            if (t < 4.0) { img = card (W, H, "MUSIC", "A free AI music generator that runs on your computer", juce::String::fromUTF8 ("Un generador de música con IA, gratis y en tu ordenador"), "VST3  -  AU  -  Standalone", (float) t); cardFrame = true; }
            else if (t < 12.0)
            {
                const double k = (t - 4.0) / 5.0;
                d.prompt = promptText.substring (0, juce::jlimit (0, promptText.length(), (int) (k * promptText.length())));
                en = "Write what you want to hear"; es = juce::String::fromUTF8 ("Escribe lo que quieres oír");
            }
            else if (t < 16.0)
            {
                d.bars = t < 13.3 ? 2 : t < 14.7 ? 3 : 4;
                en = "Loop or full track, measured in bars. Tempo follows your DAW"; es = juce::String::fromUTF8 ("Loop o pista completa, en compases. El tempo sigue a tu DAW");
            }
            else if (t < 24.0)
            {
                d.busy = true; d.progress = (float) smooth ((float) ((t - 16.0) / 7.2));
                d.phase = d.progress < 0.1f ? "Loading the model and reading your prompt..." : d.progress < 0.6f ? "Composing the audio..." : d.progress < 0.95f ? "Rendering stereo sound..." : "Fitting to your tempo and bars...";
                clip = nullptr;
                en = "100 % local: no cloud, no subscription"; es = juce::String::fromUTF8 ("100 % local: sin nube, sin suscripción");
            }
            else if (t < 36.0) { clip = lofi; play (24.5, lofi); d.toastText = t < 28.0 ? "Done: drag the waveform to your DAW or press play." : juce::String();
                en = "Locked to your tempo. Click the waveform to play from there"; es = juce::String::fromUTF8 ("Anclado a tu tempo. Clic en la onda para reproducir desde ahí"); }
            else if (t < 44.0) { clip = techno; play (36.0, techno); d.stemsDir = stems; d.bpm = 120.0; d.toastText = t < 39.5 ? "Stems and MIDI ready: drag each chip into your DAW." : juce::String();
                d.prompt = "Techno, driving four-on-the-floor kick, hypnotic bassline"; en = "Stems and MIDI, ready to drag into your DAW"; es = juce::String::fromUTF8 ("Stems y MIDI, listos para arrastrar a tu DAW"); }
            else if (t < 50.0) { clip = techno; play (44.0, techno); d.mode = 2; d.bpm = 120.0; d.prompt = "Warm sub bass line, simple root notes";
                en = "Layer: write a new bass, drums or guitar over your clip"; es = juce::String::fromUTF8 ("Capa: escribe un bajo, batería o guitarra nuevos sobre tu clip"); }
            else if (t < 56.0) { clip = drums; play (50.0, drums); d.mode = 3; d.bpm = 100.0; d.prompt = "Tight punchy drum loop, kick snare hi-hats, dry, no melody";
                en = "Samples and loops, exactly on your tempo"; es = juce::String::fromUTF8 ("Samples y loops, justo a tu tempo"); }
            else if (t < 60.0) { clip = drums; d.mode = 3; d.bpm = 100.0; d.overlay = 2; testForceInstalled() = false;
                en = "Download only the models you want, in the folder you choose"; es = juce::String::fromUTF8 ("Descarga solo los modelos que quieras, en la carpeta que elijas"); }
            else if (t < 63.0) { clip = drums; d.mode = 3; d.bpm = 100.0; d.overlay = 1; testForceInstalled() = true;
                en = "A prompt guide, your own prompts and lyrics, and every parameter"; es = juce::String::fromUTF8 ("Guía de prompts, tus prompts y letras, y todos los parámetros"); }
            else { img = card (W, H, "MUSIC", "Free and open source  -  VST3  -  AU  -  Standalone", juce::String::fromUTF8 ("Gratis y de código abierto  -  Windows, macOS y Linux"), "dskmusic.com   -   github.com/dskmusic/music-by-dsk", (float) t); cardFrame = true; }
        }
        else   // 20 s teaser
        {
            if (t < 2.5) { img = card (W, H, "MUSIC", "COMING SOON", juce::String::fromUTF8 ("PRÓXIMAMENTE"), "by DSK Music", (float) t); cardFrame = true; }
            else if (t < 6.0) { clip = lofi; play (2.5, lofi); d.toastText = juce::String(); en = "AI music, generated on your own computer"; es = juce::String::fromUTF8 ("Música con IA, generada en tu propio ordenador"); }
            else if (t < 9.5)
            {
                d.busy = true; d.progress = (float) smooth ((float) ((t - 6.0) / 3.2)); d.phase = "Composing the audio...";
                en = "Instrumental by default. Vocals and lyrics when you want them"; es = juce::String::fromUTF8 ("Instrumental por defecto. Voz y letra cuando quieras");
            }
            else if (t < 13.0) { clip = techno; play (9.5, techno); d.stemsDir = stems; d.bpm = 120.0; en = "Loops, layers, samples, stems and MIDI"; es = juce::String::fromUTF8 ("Loops, capas, samples, stems y MIDI"); }
            else if (t < 16.0) { clip = drums; d.mode = 3; d.bpm = 100.0; d.overlay = 2; testForceInstalled() = false; en = "Runs even on a GTX 1650. Free, local, open source"; es = juce::String::fromUTF8 ("Funciona incluso en una GTX 1650. Gratis, local y abierto"); }
            else { img = card (W, H, "MUSIC", "COMING SOON  -  VST3  -  AU  -  Standalone", juce::String::fromUTF8 ("PRÓXIMAMENTE  -  Gratis y de código abierto"), "dskmusic.com", (float) t); cardFrame = true; }
        }

        if (! cardFrame && juce::SystemStats::getEnvironmentVariable ("MBD_ONLY_CARDS", {}) == "1") continue;   // re-render just the title/end cards
        if (! cardFrame)
        {
            if (d.overlay == 0 || d.overlay == 1) testForceInstalled() = true;
            ed->setDemo (d, clip);
            img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.4f);
            img = img.rescaled (W, H);
        }
        drawCaption (img, en, es);
        save (img, dir.getChildFile ("f" + juce::String (f).paddedLeft ('0', 5) + ".png"));
        ++written;
        if (f % 150 == 0) { std::printf ("frame %d / %d\n", f, frames); std::fflush (stdout); }
    }
    ed.reset();
    std::printf ("DONE %d frames at %d fps in %s\n", written, fps, dir.getFullPathName().toRawUTF8());
    return 0;
}
