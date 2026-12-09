#pragma once
#include "Theme.h"
#include "../core/Jobs.h"

namespace gx::ui
{
// Modal-looking panel over the whole editor. Click outside (or the X) closes it.
class Overlay : public juce::Component
{
public:
    Overlay (int w, int h, juce::String t) : pw (w), ph (h), title (std::move (t))
    {
        closeBtn.setButtonText ("X");
        closeBtn.getProperties().set ("small", true);
        closeBtn.onClick = [this] { if (onClose) onClose(); };
        addAndMakeVisible (closeBtn);
    }
    std::function<void()> onClose;
    juce::Rectangle<int> panel() const { return getLocalBounds().withSizeKeepingCentre (pw, ph); }
    void paint (juce::Graphics& g) override
    {
        g.fillAll (juce::Colours::black.withAlpha (0.72f));
        const auto p = panel().toFloat();
        drawPanel (g, p, 10.0f);
        g.setColour (col::text); g.setFont (techFont (18.0f));
        g.drawText (title, (int) p.getX() + 20, (int) p.getY() + 12, (int) p.getWidth() - 80, 32, juce::Justification::centredLeft);
    }
    void resized() override { closeBtn.setBounds (panel().getRight() - 46, panel().getY() + 14, 30, 26); }
    void mouseDown (const juce::MouseEvent& e) override { if (! panel().contains (e.getPosition()) && onClose) onClose(); }
protected:
    int pw, ph;
    juce::String title;
    juce::TextButton closeBtn;
};

// ------------------------------------------------------------------ prompt guide
struct Chip { const char* es; const char* en; };
inline const std::vector<std::pair<const char*, std::vector<const char*>>>& guideChips()
{
    static const std::vector<std::pair<const char*, std::vector<const char*>>> v = {
        { "GENRE", { "ambient", "cinematic", "lo-fi hip hop", "synthwave", "deep house", "techno", "drum and bass", "jazz", "funk", "rock", "folk", "classical", "orchestral", "trap", "reggae", "pop", "chiptune", "trip hop" } },
        { "MOOD", { "calm", "dark", "epic", "uplifting", "melancholic", "dreamy", "tense", "playful", "nostalgic", "aggressive", "romantic", "mysterious" } },
        { "INSTRUMENTS", { "piano", "strings", "acoustic guitar", "electric guitar", "analog synth", "warm bass", "punchy drums", "brass", "flute", "choir pads", "Rhodes", "vibraphone", "arpeggios", "taiko drums" } },
        { "SAMPLES / LOOPS", { "drum loop", "kick one-shot", "snare", "808 bass", "hi-hat pattern", "vinyl crackle", "riser fx", "arpeggio loop", "pad texture", "foley hit", "isolated, dry, no melody" } },
        { "PRODUCTION", { "warm", "dry", "wide stereo", "lo-fi", "punchy", "spacious reverb", "tape saturation", "clean", "vintage", "polished" } },
    };
    return v;
}
inline const std::vector<const char*>& guideExamples()
{
    static const std::vector<const char*> v = {
        "Cinematic ambient piano and strings, slow, emotional, wide reverb, warm and intimate",
        "Lo-fi hip hop beat, dusty vinyl, mellow Rhodes piano, soft drums, relaxed late night",
        "Upbeat synthwave, pulsing analog bass, gated drums, shimmering arpeggios, 80s nostalgia",
        "Epic orchestral trailer music, taiko drums, powerful brass, rising strings, heroic",
        "Acoustic fingerstyle guitar, warm folk melody, gentle, intimate, natural room sound",
        "Deep house groove, four-on-the-floor kick, rolling bassline, warm pads, club energy",
        "Dark techno, driving rhythm, hypnotic sequence, industrial textures, minimal",
        "Jazz trio, upright bass, brushed drums, piano comping, smoky late night mood",
        "Cheerful chiptune, 8-bit square leads, bouncy bass, fast arpeggios, video game level",
        "Tight punchy drum loop only, dry kit, no melody, no bass, solid groove",
        "Funky slap bass line, tight groove, dry, no drums, plays under a chord progression",
        "Ethereal pad drone, evolving texture, lush and slow, no drums, cinematic atmosphere",
    };
    return v;
}

inline const std::vector<const char*>& sfxExamples()
{
    static const std::vector<const char*> v = {
        "Dog barking twice, outdoors",
        "Heavy rain on a tin roof with distant thunder",
        "Wooden door creaking open slowly",
        "Footsteps on gravel, steady walk",
        "Laser blast, sci-fi, short",
        "Crowd cheering in a stadium",
        "Old diesel engine idling, steady, continuous",
        "Wind howling through trees, ambience",
    };
    return v;
}

inline const std::vector<const char*>& sampleExamples()
{
    static const std::vector<const char*> v = {
        "Tight punchy drum loop, kick snare hi-hats, dry, no melody",
        "Deep 808 bass loop, sub heavy, simple pattern, dry, no drums",
        "Warm analog arpeggio loop, plucky synth, isolated, no drums",
        "Lo-fi vinyl texture loop, crackle and soft dust, no melody",
        "Lush ambient pad texture, slow evolving, no drums, no bass",
        "Rhodes piano chord loop, mellow jazzy progression, isolated",
        "Funky guitar rhythm loop, clean and dry, isolated",
        "Cinematic riser, rising tension, noise sweep, 4 bars",
    };
    return v;
}

class GuideDialog : public Overlay
{
public:
    // insert (text, replace)
    GuideDialog (std::function<void (const juce::String&, bool)> insert) : Overlay (940, 640, L ("GUIA DE PROMPTS", "PROMPT GUIDE")), ins (std::move (insert))
    {
        addAndMakeVisible (view);
        view.setViewedComponent (&content, false);
        for (auto& sec : guideChips())
            for (auto* c : sec.second) addChip (c, false);
        for (auto* e : guideExamples()) addChip (e, true);
        for (auto* e : sampleExamples()) addChip (e, true);
        view.setScrollBarsShown (true, false);
    }
    void resized() override { Overlay::resized(); view.setBounds (panel().reduced (20, 0).withTrimmedTop (54).withTrimmedBottom (14)); layoutContent(); }
    void paint (juce::Graphics& g) override
    {
        Overlay::paint (g);
        // section headers are painted by the content component
    }
private:
    struct Content : public juce::Component
    {
        struct Head { juce::String text; int y; };
        std::vector<Head> heads;
        void paint (juce::Graphics& g) override { for (auto& h : heads) { g.setColour (col::accent); g.setFont (techFont (13.0f)); g.drawText (h.text, 0, h.y, getWidth(), 22, juce::Justification::centredLeft); } }
    };

    void addChip (const char* text, bool full)
    {
        auto b = std::make_unique<juce::TextButton> (juce::String::fromUTF8 (text));
        b->getProperties().set ("small", true);
        b->setColour (juce::TextButton::buttonColourId, full ? col::panelHi : col::panelLo);
        const juce::String t = juce::String::fromUTF8 (text);
        b->onClick = [this, t, full] { ins (t, full); };
        content.addAndMakeVisible (*b);
        chips.push_back ({ std::move (b), full });
    }

    void layoutContent()
    {
        const int W = juce::jmax (300, view.getMaximumVisibleWidth() - 4);
        content.heads.clear();
        int y = 0, secIdx = 0; size_t ci = 0;
        auto flow = [&] (size_t count, bool full)
        {
            int x = 0, rowH = 30;
            for (size_t k = 0; k < count; ++k, ++ci)
            {
                auto& b = *chips[ci].first;
                const int w = full ? W : juce::jmin (W, juce::GlyphArrangement::getStringWidthInt (font (11.5f, true), b.getButtonText()) + 26);
                if (! full && x + w > W) { x = 0; y += rowH + 6; }
                if (full) { b.setBounds (0, y, W, rowH); y += rowH + 6; }
                else { b.setBounds (x, y, w, rowH); x += w + 6; }
            }
            if (! full) y += rowH + 10;
        };
        for (auto& sec : guideChips())
        {
            content.heads.push_back ({ juce::String (sec.first), y }); y += 26;
            flow (sec.second.size(), false); ++secIdx;
        }
        content.heads.push_back ({ L ("PROMPTS COMPLETOS (clic para usar)", "FULL EXAMPLES (click to use)"), y }); y += 26;
        flow (guideExamples().size(), true);
        content.heads.push_back ({ L ("PROMPTS PARA EL MODO SAMPLE (loops y sonidos aislados)", "PROMPTS FOR SAMPLE MODE (loops and isolated sounds)"), y }); y += 26;
        flow (sampleExamples().size(), true);
        content.heads.push_back ({ L ("CONSEJOS", "TIPS"), y + 6 }); y += 34;
        tips = { L ("Describe estilo, ambiente, instrumentos y produccion; escribe en ingles para mejores resultados.", "Describe style, mood, instruments and production; English works best."),
                 L ("No hace falta poner el BPM ni la tonalidad: se anaden solos desde los controles.", "No need to write the BPM or key: they are added from the controls."),
                 L ("Para una linea de bajo o una bateria sueltas, pidelo asi: \"drums only, no melody\" o \"bass only\".", "For a lone bass line or drums, ask like: \"drums only, no melody\" or \"bass only\"."),
                 L ("Usa el modo Loop con 2-8 compases para ideas rapidas; la pista completa tarda mas.", "Use Loop mode with 2-8 bars for fast ideas; full tracks take longer."),
                 L ("Cambia la semilla (seed) para obtener otra version de la misma idea.", "Change the seed to get another take on the same idea."),
                 L ("Modo SAMPLE: pide UN sonido o loop aislado e indica lo que NO quieres: \"drum loop, dry, no melody, no bass\".", "SAMPLE mode: ask for ONE isolated sound or loop and say what you do NOT want: \"drum loop, dry, no melody, no bass\"."),
                 L ("SAMPLE funciona con cualquier modelo; Stable Audio 3 da los mejores samples (prompt preciso y tempo exacto).", "SAMPLE works with any model; Stable Audio 3 makes the best samples (precise prompt and exact tempo)."),
                 L ("Para un sample corto usa 1-2 compases: el modelo genera un minimo seguro y la app recorta a tus compases.", "For a short sample use 1-2 bars: the model renders a safe minimum and the app trims it to your bars.") };
        for (auto& t : tips) { content.heads.push_back ({ juce::String ("- ") + t, y }); y += 22; }
        content.setSize (W, y + 20);
    }
    std::function<void (const juce::String&, bool)> ins;
    juce::Viewport view;
    Content content;
    std::vector<std::pair<std::unique_ptr<juce::TextButton>, bool>> chips;
    juce::StringArray tips;
};

// ------------------------------------------------------------------ models
class ModelDialog : public Overlay, private juce::Timer
{
public:
    ModelDialog (Settings& s, std::function<Installer::State()> getState, std::function<bool()> busy,
                 std::function<void (const juce::String&)> startInstall, std::function<void()> cancelInstall, std::function<void (const juce::String&)> use)
        : Overlay (980, 700, L ("MODELOS DE IA", "AI MODELS")), settings (s), getState (std::move (getState)), isBusy (std::move (busy)),
          install (std::move (startInstall)), cancel (std::move (cancelInstall)), useModel (std::move (use))
    {
        changeBtn.setButtonText (L ("Cambiar carpeta...", "Change folder..."));
        changeBtn.onClick = [this] { chooseFolder(); };
        addAndMakeVisible (changeBtn);
        stopBtn.setButtonText (L ("Cancelar descarga", "Cancel download"));
        stopBtn.onClick = [this] { cancel(); };
        addChildComponent (stopBtn);
        for (auto& m : catalog())
        {
            auto b = std::make_unique<juce::TextButton>();
            const auto id = m.id;
            b->onClick = [this, id] { const auto* ms = findModel (id); if (isModelInstalled (settings, *ms)) { if (ms->tier != "tool") useModel (id); } else install (id); };
            addAndMakeVisible (*b);
            btns.push_back (std::move (b));
        }
        startTimerHz (4);
        refresh();
    }

    void resized() override
    {
        Overlay::resized();
        const auto p = panel();
        changeBtn.setBounds (p.getRight() - 190, p.getY() + 62, 170, 28);
        stopBtn.setBounds (p.getRight() - 190, p.getBottom() - 46, 170, 28);
        int y = p.getY() + 138;
        for (auto& b : btns) { b->setBounds (p.getRight() - 236, y + 10, 190, 32); y += 56; }
    }

    void paint (juce::Graphics& g) override
    {
        Overlay::paint (g);
        const auto p = panel();
        g.setFont (font (12.5f)); g.setColour (col::textDim);
        juce::String reason; Settings::suggestedModelsDir (&reason);
        const auto dir = settings.modelsDir();
        g.setColour (col::text); g.setFont (font (13.0f, true));
        g.drawText (L ("Carpeta de modelos: ", "Models folder: ") + dir.getFullPathName(), p.getX() + 20, p.getY() + 52, p.getWidth() - 230, 22, juce::Justification::centredLeft);
        g.setColour (col::textDim); g.setFont (font (11.5f));
        const double freeGB = (double) dir.getBytesFreeOnVolume() / 1073741824.0;
        g.drawText (L ("Espacio libre: ", "Free space: ") + juce::String (freeGB, 1) + " GB   -   RAM: " + juce::String ((double) juce::SystemStats::getMemorySizeInMegabytes() / 1024.0, 1) + " GB   -   "
                    + (isWorkerInstalled (settings) ? L ("Motor instalado", "Engine installed") : L ("Motor: se descarga con tu primer modelo (", "Engine: downloads with your first model (") + juce::String (workerSpec().size / 1048576) + " MB)"),
                    p.getX() + 20, p.getY() + 74, p.getWidth() - 230, 20, juce::Justification::centredLeft);
        if (reason.isNotEmpty()) { g.setColour (col::accent); g.drawText (reason, p.getX() + 20, p.getY() + 94, p.getWidth() - 40, 18, juce::Justification::centredLeft); }
        g.setColour (col::textDim);
        g.drawText (L ("Puedes cambiar la carpeta antes de descargar. Se descargan una vez y los comparten el plugin y el standalone. Velocidad: segundos de calculo por segundo de musica (menos = mas rapido).",
                       "You can change the folder before downloading. Downloaded once, shared by plugin and standalone. Speed: seconds of compute per second of music (lower = faster)."),
                    p.getX() + 20, p.getY() + 116, p.getWidth() - 40, 18, juce::Justification::centredLeft);

        const bool bigRam = juce::SystemStats::getMemorySizeInMegabytes() >= 14000;
        int y = p.getY() + 138;
        for (auto& m : catalog())
        {
            const auto r = juce::Rectangle<float> ((float) p.getX() + 20, (float) y, (float) p.getWidth() - 40, 54.0f);
            drawPanel (g, r, 7.0f, true);
            const bool active = settings.activeModel() == m.id, inst = isModelInstalled (settings, m);
            g.setColour (m.tier == "light" ? col::accent3 : m.tier == "tool" ? col::accent2 : col::accent);
            g.fillRoundedRectangle (r.getX() + 10, r.getY() + 6, 4.0f, 42.0f, 2.0f);
            g.setColour (col::text); g.setFont (font (14.5f, true));
            g.drawText (juce::String::fromUTF8 (settings.english() ? m.nameEn : m.nameEs) + (active ? "   [" + L ("EN USO", "IN USE") + "]" : juce::String()), (int) r.getX() + 26, (int) r.getY() + 3, (int) r.getWidth() - 260, 20, juce::Justification::centredLeft);
            const bool rec = (m.id == "magenta-small" && ! bigRam) || (m.id == "ace-turbo" && bigRam);
            if (rec) { g.setColour (col::accent2); g.setFont (font (11.0f, true)); g.drawText (L ("RECOMENDADO PARA TU PC", "RECOMMENDED FOR YOUR PC"), (int) r.getX() + 26, (int) r.getY() + 3, (int) r.getWidth() - 270, 20, juce::Justification::centredRight); }
            g.setColour (col::textDim); g.setFont (font (11.5f));
            g.drawFittedText (juce::String::fromUTF8 (settings.english() ? m.descEn : m.descEs), (int) r.getX() + 26, (int) r.getY() + 19, (int) r.getWidth() - 260, 18, juce::Justification::topLeft, 1, 0.8f);
            g.setColour (col::text.withAlpha (0.75f)); g.setFont (font (11.0f));
            g.drawText (L ("Disco ", "Disk ") + (m.diskGB < 0.1 ? juce::String (juce::roundToInt (m.diskGB * 1024.0)) + " MB" : juce::String (m.diskGB, 1) + " GB") + "  |  RAM " + juce::String (m.ramGB, 0) + " GB  |  VRAM " + juce::String (m.vramGB, 0) + " GB  |  "
                         + juce::String (m.cpuSlowdown, 1) + "x CPU / " + juce::String (m.gpuSlowdown, 1) + "x GPU  |  " + (m.vocals ? L ("voz opcional", "vocals") : L ("instrumental", "instrumental")) + "  |  " + juce::String (m.licence).upToFirstOccurrenceOf (" (", false, false),
                         (int) r.getX() + 26, (int) r.getY() + 36, (int) r.getWidth() - 250, 16, juce::Justification::centredLeft);
            (void) inst; y += 56;
        }
        const auto st = getState();
        if (isBusy() || st.failed)
        {
            const auto bar = juce::Rectangle<float> ((float) p.getX() + 20, (float) p.getBottom() - 42, (float) p.getWidth() - 230, 12.0f);
            g.setColour (col::bgDeep); g.fillRoundedRectangle (bar, 6.0f);
            g.setColour (col::accent); g.fillRoundedRectangle (bar.withWidth (bar.getWidth() * (float) st.progress), 6.0f);
            g.setColour (st.failed ? col::danger : col::text); g.setFont (font (12.0f));
            g.drawFittedText (st.failed ? st.error : st.phase + "  " + juce::String (juce::roundToInt (st.progress * 100.0)) + " %", (int) bar.getX(), (int) bar.getBottom() + 4, (int) bar.getWidth(), 30, juce::Justification::topLeft, 2);
        }
    }
private:
    void timerCallback() override { refresh(); repaint(); }
    void refresh()
    {
        const bool busy = isBusy();
        for (size_t i = 0; i < btns.size(); ++i)
        {
            const auto& m = catalog()[i];
            const bool inst = isModelInstalled (settings, m);
            btns[i]->setButtonText (inst ? (m.tier == "tool" ? L ("Instalado", "Installed") : L ("Usar este modelo", "Use this model")) : L ("Descargar ", "Download ") + (m.diskGB < 0.1 ? juce::String (juce::roundToInt (m.diskGB * 1024.0)) + " MB" : juce::String (m.diskGB, 1) + " GB"));
            btns[i]->setEnabled (! busy && ! (inst && m.tier == "tool"));
        }
        stopBtn.setVisible (busy);
        changeBtn.setEnabled (! busy);
    }
    void chooseFolder()
    {
        chooser = std::make_unique<juce::FileChooser> (L ("Carpeta para los modelos", "Folder for the models"), settings.modelsDir());
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories, [this] (const juce::FileChooser& fc)
        {
            const auto f = fc.getResult();
            if (f == juce::File()) return;
            if (! isWritable (f)) { juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Music by DSK", L ("No se puede escribir en esa carpeta.", "That folder is not writable.")); return; }
            settings.setModelsDir (f); refresh(); repaint();
        });
    }
    Settings& settings;
    std::function<Installer::State()> getState;
    std::function<bool()> isBusy;
    std::function<void (const juce::String&)> install, useModel;
    std::function<void()> cancel;
    juce::TextButton changeBtn, stopBtn;
    std::vector<std::unique_ptr<juce::TextButton>> btns;
    std::unique_ptr<juce::FileChooser> chooser;
};

// ------------------------------------------------------------------ advanced generation parameters
class AdvancedDialog : public Overlay
{
public:
    AdvancedDialog (GenParams& gp, std::function<void()> changed) : Overlay (860, 440, L ("PARAMETROS AVANZADOS", "ADVANCED PARAMETERS")), p (gp), onChange (std::move (changed))
    {
        addNum (L ("Pasos de difusion", "Diffusion steps"), 1, 8, 1, p.steps, L ("Mas pasos = mas calidad y mas tiempo (Turbo admite hasta 8).", "More steps = more quality and time (Turbo supports up to 8)."));
        addNum (L ("Variaciones (takes)", "Variations (takes)"), 1, 4, 1, p.takes, L ("Genera varias versiones seguidas con semillas distintas.", "Renders several takes in a row with different seeds."));
        addNum (L ("Creatividad (temperatura)", "Creativity (temperature)"), 0.1, 1.6, 0.01, p.lmTemp, L ("Mas alta = mas sorpresas, mas baja = mas predecible.", "Higher = more surprising, lower = more predictable."));
        addNum (L ("Top-p", "Top-p"), 0.1, 1.0, 0.01, p.topP, L ("Recorta las opciones menos probables.", "Trims the least likely choices."));
        addNum (L ("Top-k", "Top-k"), 0, 100, 1, p.topK, L ("0 = desactivado.", "0 = off."));
        addNum (L ("Penalizacion de repeticion", "Repetition penalty"), 1.0, 1.5, 0.01, p.lmRep, L ("Evita que el modelo se repita.", "Stops the model from repeating itself."));
        addNum (L ("Shift del sampler", "Sampler shift"), 1.0, 5.0, 0.1, p.shift, L ("Cambia el reparto del ruido entre pasos.", "Changes how noise is spread across steps."));
        addNum (L ("Temperatura (Magenta)", "Temperature (Magenta)"), 0.2, 1.8, 0.01, p.temperature, L ("Solo modelos Magenta.", "Magenta models only."));
        addNum (L ("Crossfade del loop (ms)", "Loop crossfade (ms)"), 0, 300, 1, p.crossfadeMs, L ("Longitud del empalme para que el loop no suene a corte.", "Length of the splice that hides the loop point."));
        addCombo (L ("Sampler", "Sampler"), { "euler", "heun" }, p.sampler);
        addCombo (L ("Idioma de la voz", "Vocal language"), { "en", "es", "fr", "de", "it", "pt", "ja", "ko", "zh" }, p.language);
        addCombo (L ("Computo", "Compute"), { "auto", "gpu", "cpu" }, p.backend);
        addToggle (L ("Ajuste automatico al tempo", "Automatic tempo lock"), p.tempoLock, L ("Detecta el tempo real y lo estira a la rejilla del DAW.", "Detects the real tempo and stretches it onto the DAW grid."));
        addToggle (L ("Loop sin cortes (crossfade)", "Seamless loop (crossfade)"), p.loop, L ("Solo en modo Loop.", "Loop mode only."));
        negative.setMultiLine (false); negative.setText (p.negative, false);
        negative.setTextToShowWhenEmpty (L ("Prompt negativo: lo que NO quieres (ej. vocals, noise)", "Negative prompt: what you do NOT want (e.g. vocals, noise)"), col::textDim);
        negative.onTextChange = [this] { p.negative = negative.getText(); onChange(); };
        addAndMakeVisible (negative);
        seed.setText (p.seed >= 0 ? juce::String (p.seed) : juce::String(), false);
        seed.setInputRestrictions (9, "0123456789");
        seed.setTextToShowWhenEmpty (L ("Semilla (vacio = aleatoria)", "Seed (empty = random)"), col::textDim);
        seed.onTextChange = [this] { p.seed = seed.getText().isEmpty() ? -1 : seed.getText().getIntValue(); onChange(); };
        addAndMakeVisible (seed);
    }
    void resized() override
    {
        Overlay::resized();
        auto r = panel().reduced (24, 0).withTrimmedTop (56).withTrimmedBottom (16);
        const int colW = r.getWidth() / 2 - 10;
        int i = 0;
        for (auto& row : rows)
        {
            const int cx = r.getX() + (i % 2) * (colW + 20), cy = r.getY() + (i / 2) * 40;
            row.label->setBounds (cx, cy, 190, 28);
            row.comp->setBounds (cx + 190, cy, colW - 190, 28);
            ++i;
        }
        const int y = r.getY() + ((i + 1) / 2) * 40 + 6;
        seed.setBounds (r.getX(), y, colW, 28);
        negative.setBounds (r.getX() + colW + 20, y, colW, 28);
    }
private:
    struct Row { std::unique_ptr<juce::Label> label; std::unique_ptr<juce::Component> comp; };
    void addLabel (Row& r, const juce::String& t, const juce::String& tip)
    {
        r.label = std::make_unique<juce::Label> (juce::String(), t);
        r.label->setTooltip (tip); r.label->setFont (font (12.5f));
        addAndMakeVisible (*r.label);
    }
    template <typename T> void addNum (const juce::String& name, double lo, double hi, double step, T& ref, const juce::String& tip)
    {
        Row r; addLabel (r, name, tip);
        auto s = std::make_unique<juce::Slider> (juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight);
        s->setRange (lo, hi, step); s->setValue ((double) ref, juce::dontSendNotification); s->setTooltip (tip);
        s->setTextBoxStyle (juce::Slider::TextBoxRight, false, 52, 22);
        s->onValueChange = [this, sp = s.get(), &ref] { ref = (T) sp->getValue(); onChange(); };
        addAndMakeVisible (*s); r.comp = std::move (s); rows.push_back (std::move (r));
    }
    void addCombo (const juce::String& name, juce::StringArray items, juce::String& ref)
    {
        Row r; addLabel (r, name, {});
        auto c = std::make_unique<juce::ComboBox>();
        c->addItemList (items, 1);
        c->setText (ref, juce::dontSendNotification);
        c->onChange = [this, cp = c.get(), &ref] { ref = cp->getText(); onChange(); };
        addAndMakeVisible (*c); r.comp = std::move (c); rows.push_back (std::move (r));
    }
    void addToggle (const juce::String& name, bool& ref, const juce::String& tip)
    {
        Row r; addLabel (r, name, tip);
        auto t = std::make_unique<juce::ToggleButton>();
        t->setToggleState (ref, juce::dontSendNotification); t->setTooltip (tip);
        t->onClick = [this, tp = t.get(), &ref] { ref = tp->getToggleState(); onChange(); };
        addAndMakeVisible (*t); r.comp = std::move (t); rows.push_back (std::move (r));
    }
    GenParams& p;
    std::function<void()> onChange;
    std::vector<Row> rows;
    juce::TextEditor seed, negative;
};

// ------------------------------------------------------------------ settings + credits
class SettingsDialog : public Overlay
{
public:
    SettingsDialog (Settings& s, std::function<void()> languageChanged, std::function<void()> openModels, std::function<void()> resetDefaults)
        : Overlay (820, 560, L ("AJUSTES Y CREDITOS", "SETTINGS AND CREDITS")), settings (s), langChanged (std::move (languageChanged)), resetFn (std::move (resetDefaults))
    {
        lang.addItem ("Espanol", 1); lang.addItem ("English", 2);
        lang.setSelectedId (settings.english() ? 2 : 1, juce::dontSendNotification);
        lang.onChange = [this] { settings.setEnglish (lang.getSelectedId() == 2); if (langChanged) langChanged(); };
        addAndMakeVisible (lang);
        backend.addItem (L ("Automatico (GPU y, si falla, CPU)", "Automatic (GPU, falls back to CPU)"), 1);
        backend.addItem (L ("Solo GPU", "GPU only"), 2);
        backend.addItem (L ("Solo CPU", "CPU only"), 3);
        const auto b = settings.backendPref();
        backend.setSelectedId (b == "gpu" ? 2 : b == "cpu" ? 3 : 1, juce::dontSendNotification);
        backend.onChange = [this]
        {
            const int id = backend.getSelectedId();
            settings.setBackendPref (id == 2 ? "gpu" : id == 3 ? "cpu" : "auto");
            for (auto& m : catalog()) settings.setGpuFailed (m.id, false);
        };
        addAndMakeVisible (backend);
        models.setButtonText (L ("Modelos y carpeta de descarga...", "Models and download folder..."));
        models.onClick = [openModels] { openModels(); };
        addAndMakeVisible (models);
        outBtn.setButtonText (L ("Carpeta de resultados...", "Results folder..."));
        outBtn.onClick = [this]
        {
            chooser = std::make_unique<juce::FileChooser> (L ("Carpeta de resultados", "Results folder"), settings.outputDir());
            chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories, [this] (const juce::FileChooser& fc) { if (fc.getResult() != juce::File()) { settings.setOutputDir (fc.getResult()); repaint(); } });
        };
        addAndMakeVisible (outBtn);
        openOut.setButtonText (L ("Abrir carpeta de resultados", "Open results folder"));
        openOut.onClick = [this] { settings.outputDir().createDirectory(); settings.outputDir().revealToUser(); };
        addAndMakeVisible (openOut);
        resetBtn.setButtonText (L ("Restaurar valores por defecto...", "Restore defaults..."));
        resetBtn.setColour (juce::TextButton::buttonColourId, col::danger.darker (0.5f));
        resetBtn.onClick = [this]
        {
            juce::Component::SafePointer<SettingsDialog> sp (this);
            juce::AlertWindow::showAsync (juce::MessageBoxOptions().withIconType (juce::MessageBoxIconType::WarningIcon).withTitle ("Music by DSK")
                .withMessage (L ("¿Restaurar TODO a su configuracion inicial?\n\nSe restablecen idioma, carpetas, modelo activo, computo, parametros, prompt y controles.\nNo se borran los modelos descargados, tus prompts guardados ni los archivos generados.",
                                 "Restore EVERYTHING to its initial configuration?\n\nThis resets language, folders, active model, compute, parameters, prompt and controls.\nDownloaded models, your saved prompts and generated files are NOT deleted."))
                .withButton (L ("Restaurar", "Restore")).withButton (L ("Cancelar", "Cancel")).withAssociatedComponent (this),
                [sp] (int r) { if (sp != nullptr && r == 1 && sp->resetFn) sp->resetFn(); });
        };
        addAndMakeVisible (resetBtn);
    }
    void resized() override
    {
        Overlay::resized();
        const auto p = panel();
        lang.setBounds (p.getX() + 200, p.getY() + 60, 220, 28);
        backend.setBounds (p.getX() + 200, p.getY() + 100, 320, 28);
        models.setBounds (p.getX() + 200, p.getY() + 140, 320, 30);
        outBtn.setBounds (p.getX() + 200, p.getY() + 180, 200, 30);
        openOut.setBounds (p.getX() + 410, p.getY() + 180, 210, 30);
        resetBtn.setBounds (p.getRight() - 270, p.getY() + 60, 250, 30);
    }
    void paint (juce::Graphics& g) override
    {
        Overlay::paint (g);
        const auto p = panel();
        g.setColour (col::text); g.setFont (font (13.0f, true));
        g.drawText (L ("Idioma", "Language"), p.getX() + 24, p.getY() + 60, 170, 28, juce::Justification::centredLeft);
        g.drawText (L ("Computo", "Compute"), p.getX() + 24, p.getY() + 100, 170, 28, juce::Justification::centredLeft);
        g.drawText (L ("Modelos", "Models"), p.getX() + 24, p.getY() + 140, 170, 30, juce::Justification::centredLeft);
        g.drawText (L ("Resultados", "Results"), p.getX() + 24, p.getY() + 180, 170, 30, juce::Justification::centredLeft);
        g.setColour (col::textDim); g.setFont (font (11.5f));
        g.drawText (settings.outputDir().getFullPathName(), p.getX() + 200, p.getY() + 214, p.getWidth() - 220, 18, juce::Justification::centredLeft);
        g.setColour (col::accent); g.setFont (techFont (13.0f));
        g.drawText (L ("CREDITOS Y LICENCIAS", "CREDITS AND LICENCES"), p.getX() + 24, p.getY() + 250, 400, 22, juce::Justification::centredLeft);
        g.setColour (col::textDim); g.setFont (font (11.5f));
        g.drawFittedText (
            juce::String ("Music by DSK ") + MUSIC_VERSION + " - GPLv3 - DSK Music (dskmusic.com)\n"
            "Engine: audio.cpp by ShugoAI LLC (Apache-2.0) - https://github.com/0xShug0/audio.cpp\n"
            "ACE-Step 1.5 (MIT) - ACE Studio / StepFun - https://github.com/ace-step/ACE-Step-1.5\n"
            "Stable Audio 3 - Powered by Stability AI (Stability AI Community License: free below 1 M$ annual revenue) - https://stability.ai\n"
            "Magenta RealTime 2 (CC-BY-4.0) - Google Magenta. Weights converted to GGUF by the audio.cpp project; attribution required.\n"
            "JUCE 8 (GPLv3) - Orbitron font (SIL OFL 1.1)\n\n"
            + L ("La musica generada es tuya. Revisa la licencia de cada modelo si vas a publicarla comercialmente:\n"
                 "los modelos se descargan de Hugging Face y cada uno mantiene su propia licencia.",
                 "The music you generate is yours. Check each model's licence before commercial release:\n"
                 "models are downloaded from Hugging Face and each keeps its own licence."),
            p.getX() + 24, p.getY() + 278, p.getWidth() - 48, 250, juce::Justification::topLeft, 14);
    }
private:
    Settings& settings;
    std::function<void()> langChanged, resetFn;
    juce::ComboBox lang, backend;
    juce::TextButton models, outBtn, openOut, resetBtn;
    std::unique_ptr<juce::FileChooser> chooser;
};

// ------------------------------------------------------------------ my prompts / my lyrics (save, load, edit, delete, import, export)
struct PromptItem { juce::String name, prompt, lyrics; };

inline juce::File promptsFile (const Settings& st, int kind = 0) { return st.dataDir().getChildFile (kind == 0 ? "my-prompts.json" : "my-lyrics.json"); }

inline std::vector<PromptItem> parsePromptItems (const juce::var& v)
{
    std::vector<PromptItem> out;
    const juce::var arr = v.hasProperty ("items") ? v["items"] : v;   // a bare array, or {"items": [...]}
    if (auto* a = arr.getArray())
        for (auto& e : *a) out.push_back ({ e["name"].toString(), e["prompt"].toString(), e["lyrics"].toString() });
    return out;
}

inline juce::var promptItemsToVar (const std::vector<PromptItem>& items)
{
    juce::Array<juce::var> arr;
    for (auto& i : items)
    {
        auto* o = new juce::DynamicObject();
        o->setProperty ("name", i.name); o->setProperty ("prompt", i.prompt); o->setProperty ("lyrics", i.lyrics);
        arr.add (juce::var (o));
    }
    return juce::var (arr);
}

inline std::vector<PromptItem> loadPrompts (const Settings& st, int kind = 0) { return parsePromptItems (juce::JSON::parse (promptsFile (st, kind))); }

inline bool savePrompts (const Settings& st, const std::vector<PromptItem>& items, int kind = 0)
{
    promptsFile (st, kind).getParentDirectory().createDirectory();
    return promptsFile (st, kind).replaceWithText (juce::JSON::toString (promptItemsToVar (items)));
}

// kind 0 = prompts (name + prompt + optional lyrics), kind 1 = lyrics (name + big editor + section tags)
class PromptsDialog : public Overlay, private juce::ListBoxModel
{
public:
    PromptsDialog (Settings& s, int k, const PromptItem& current, std::function<void (const PromptItem&)> apply)
        : Overlay (980, 640, k == 0 ? L ("MIS PROMPTS", "MY PROMPTS") : L ("MIS LETRAS", "MY LYRICS")), settings (s), kind (k), applyFn (std::move (apply)), items (loadPrompts (s, k))
    {
        list.setModel (this); list.setRowHeight (30);
        addAndMakeVisible (list);
        for (auto* e : { &nameEd, &lyricsEd }) addAndMakeVisible (*e);
        if (kind == 0) addAndMakeVisible (promptEd);
        promptEd.setMultiLine (true, true); promptEd.setReturnKeyStartsNewLine (true);
        lyricsEd.setMultiLine (true, true); lyricsEd.setReturnKeyStartsNewLine (true);
        lyricsEd.setFont (font (kind == 1 ? 14.0f : 13.0f));
        nameEd.setTextToShowWhenEmpty (kind == 0 ? L ("Nombre del prompt", "Prompt name") : L ("Nombre de la letra", "Lyrics name"), col::textDim);
        lyricsEd.setTextToShowWhenEmpty (L ("Letra (opcional)", "Lyrics (optional)"), col::textDim);
        promptEd.setText (current.prompt, false); lyricsEd.setText (current.lyrics, false);
        loadBtn.setButtonText (L ("Usar en el editor", "Use in the editor"));
        saveNewBtn.setButtonText (L ("Guardar como nuevo", "Save as new"));
        updateBtn.setButtonText (L ("Guardar cambios", "Save changes"));
        deleteBtn.setButtonText (L ("Borrar...", "Delete..."));
        importBtn.setButtonText (L ("Importar...", "Import..."));
        exportBtn.setButtonText (L ("Exportar...", "Export..."));
        deleteBtn.setColour (juce::TextButton::buttonColourId, col::danger.darker (0.5f));
        for (auto* b : { &loadBtn, &saveNewBtn, &updateBtn, &deleteBtn, &importBtn, &exportBtn }) addAndMakeVisible (*b);
        loadBtn.onClick = [this] { if (applyFn) applyFn (fields()); if (onClose) onClose(); };
        saveNewBtn.onClick = [this] { saveAsNew(); };
        updateBtn.onClick = [this] { updateSelected(); };
        deleteBtn.onClick = [this] { deleteSelected(); };
        importBtn.onClick = [this] { importItems(); };
        exportBtn.onClick = [this] { exportItems(); };
        if (kind == 1)
        {
            const char* tags[] = { "[intro]", "[verse]", "[pre-chorus]", "[chorus]", "[bridge]", "[hook]", "[instrumental]", "[outro]" };
            for (auto* t : tags)
            {
                auto b = std::make_unique<juce::TextButton> (t);
                b->getProperties().set ("small", true);
                b->setColour (juce::TextButton::buttonColourId, col::panelHi);
                const juce::String tag = t;
                b->onClick = [this, tag] { insertTag (tag); };
                addAndMakeVisible (*b); tagBtns.push_back (std::move (b));
            }
            structBtn.setButtonText (L ("Estructura tipica", "Typical structure"));
            structBtn.getProperties().set ("small", true);
            structBtn.onClick = [this] { insertTag ("[intro]" + juce::String ("\n\n[verse]\n\n[pre-chorus]\n\n[chorus]\n\n[verse]\n\n[chorus]\n\n[bridge]\n\n[chorus]\n\n[outro]\n"), true); };
            addAndMakeVisible (structBtn);
        }
        refreshButtons();
    }

    void resized() override
    {
        Overlay::resized();
        const auto p = panel();
        list.setBounds (p.getX() + 20, p.getY() + 64, 290, p.getHeight() - 150);
        const int rx = p.getX() + 330, rw = p.getWidth() - 350;
        nameEd.setBounds (rx, p.getY() + 88, rw, 28);
        if (kind == 0)
        {
            promptEd.setBounds (rx, p.getY() + 148, rw, 200);
            lyricsEd.setBounds (rx, p.getY() + 378, rw, 100);
        }
        else
        {
            int x = rx, y = p.getY() + 146;
            for (auto& b : tagBtns)
            {
                const int w = juce::GlyphArrangement::getStringWidthInt (font (11.5f, true), b->getButtonText()) + 24;
                if (x + w > rx + rw) { x = rx; y += 32; }
                b->setBounds (x, y, w, 28); x += w + 6;
            }
            const int sw = juce::GlyphArrangement::getStringWidthInt (font (11.5f, true), structBtn.getButtonText()) + 24;
            if (x + sw > rx + rw) { x = rx; y += 32; }
            structBtn.setBounds (x, y, sw, 28);
            lyricsEd.setBounds (rx, y + 38, rw, p.getBottom() - 110 - (y + 38));
        }
        const int by = p.getBottom() - 70;
        loadBtn.setBounds (rx, by, 150, 32); updateBtn.setBounds (rx + 158, by, 140, 32); saveNewBtn.setBounds (rx + 306, by, 150, 32);
        deleteBtn.setBounds (p.getRight() - 140, by, 120, 32);
        importBtn.setBounds (p.getX() + 20, by, 140, 32); exportBtn.setBounds (p.getX() + 170, by, 140, 32);
    }

    void paint (juce::Graphics& g) override
    {
        Overlay::paint (g);
        const auto p = panel();
        const int rx = p.getX() + 330;
        g.setColour (col::accent); g.setFont (techFont (12.0f));
        g.drawText (L ("GUARDADOS", "SAVED") + " (" + juce::String ((int) items.size()) + ")", p.getX() + 20, p.getY() + 46, 290, 18, juce::Justification::centredLeft);
        g.drawText (L ("NOMBRE", "NAME"), rx, p.getY() + 70, 200, 16, juce::Justification::centredLeft);
        if (kind == 0)
        {
            g.drawText (L ("PROMPT", "PROMPT"), rx, p.getY() + 130, 200, 16, juce::Justification::centredLeft);
            g.drawText (L ("LETRA", "LYRICS"), rx, p.getY() + 360, 200, 16, juce::Justification::centredLeft);
        }
        else g.drawText (L ("ETIQUETAS DE SECCION (insertan en el cursor)", "SECTION TAGS (insert at the cursor)"), rx, p.getY() + 124, 420, 16, juce::Justification::centredLeft);
        g.setColour (status.startsWith ("!") ? col::danger : col::textDim); g.setFont (font (12.0f));
        g.drawText (status.trimCharactersAtStart ("!"), rx, p.getBottom() - 100, p.getWidth() - 350, 20, juce::Justification::centredLeft);
    }

private:
    PromptItem fields() const { return { nameEd.getText().trim(), kind == 0 ? promptEd.getText() : juce::String(), lyricsEd.getText() }; }
    bool hasContent (const PromptItem& i) const { return kind == 0 ? i.prompt.trim().isNotEmpty() : i.lyrics.trim().isNotEmpty(); }
    int indexOfName (const juce::String& n) const { for (size_t i = 0; i < items.size(); ++i) if (items[i].name.equalsIgnoreCase (n)) return (int) i; return -1; }
    void refreshButtons() { const bool sel = list.getSelectedRow() >= 0; updateBtn.setEnabled (sel); deleteBtn.setEnabled (sel); exportBtn.setEnabled (! items.empty()); }
    void persist()
    {
        if (! savePrompts (settings, items, kind)) status = "!" + L ("No se pudo guardar el archivo.", "Could not write the file.");
        list.updateContent(); list.repaint(); refreshButtons(); repaint();
    }
    void insertTag (const juce::String& tag, bool wholeStructure = false)
    {
        auto t = lyricsEd.getText();
        juce::String ins = wholeStructure ? tag : tag + "\n";
        if (! wholeStructure && t.isNotEmpty() && ! t.endsWith ("\n")) ins = "\n" + ins;
        lyricsEd.grabKeyboardFocus();
        lyricsEd.insertTextAtCaret (ins);
    }

    void confirm (const juce::String& msg, std::function<void()> yes)
    {
        juce::Component::SafePointer<PromptsDialog> sp (this);
        juce::AlertWindow::showAsync (juce::MessageBoxOptions().withIconType (juce::MessageBoxIconType::QuestionIcon).withTitle ("Music by DSK").withMessage (msg)
                                          .withButton (L ("Si", "Yes")).withButton ("No").withAssociatedComponent (this),
                                      [sp, yes] (int r) { if (sp != nullptr && r == 1) yes(); });
    }

    void saveAsNew()
    {
        auto f = fields();
        if (f.name.isEmpty()) { status = "!" + L ("Escribe un nombre para guardarlo.", "Type a name to save it."); repaint(); return; }
        if (! hasContent (f)) { status = "!" + (kind == 0 ? L ("El prompt esta vacio.", "The prompt is empty.") : L ("La letra esta vacia.", "The lyrics are empty.")); repaint(); return; }
        const int ex = indexOfName (f.name);
        auto doSave = [this, f, ex]
        {
            if (ex >= 0) items[(size_t) ex] = f; else items.push_back (f);
            status = L ("Guardado: ", "Saved: ") + f.name; persist();
            list.selectRow (ex >= 0 ? ex : (int) items.size() - 1);
        };
        if (ex >= 0) confirm (L ("Ya existe uno llamado \"", "One named \"") + f.name + L ("\". ¿Sobrescribirlo?", "\" already exists. Overwrite it?"), doSave);
        else doSave();
    }

    void updateSelected()
    {
        const int r = list.getSelectedRow();
        if (r < 0 || r >= (int) items.size()) return;
        auto f = fields();
        if (f.name.isEmpty()) { status = "!" + L ("El nombre no puede estar vacio.", "The name cannot be empty."); repaint(); return; }
        const int other = indexOfName (f.name);
        if (other >= 0 && other != r) { status = "!" + L ("Ya hay otro con ese nombre.", "Another one already has that name."); repaint(); return; }
        confirm (L ("¿Guardar los cambios en \"", "Save the changes to \"") + items[(size_t) r].name + "\"?",
                 [this, r, f] { if (r < (int) items.size()) { items[(size_t) r] = f; status = L ("Cambios guardados.", "Changes saved."); persist(); } });
    }

    void deleteSelected()
    {
        const int r = list.getSelectedRow();
        if (r < 0 || r >= (int) items.size()) return;
        const auto name = items[(size_t) r].name;
        confirm (L ("¿Borrar \"", "Delete \"") + name + L ("\"? No se puede deshacer.", "\"? This cannot be undone."),
                 [this, r, name]
                 {
                     if (r < (int) items.size() && items[(size_t) r].name == name) { items.erase (items.begin() + r); list.deselectAllRows(); status = L ("Borrado: ", "Deleted: ") + name; persist(); }
                 });
    }

    void exportItems()
    {
        chooser = std::make_unique<juce::FileChooser> (L ("Exportar a un archivo .json", "Export to a .json file"),
                                                       settings.outputDir().getChildFile (kind == 0 ? "my-prompts.json" : "my-lyrics.json"), "*.json");
        chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting,
                              [this] (const juce::FileChooser& fc)
        {
            const auto f = fc.getResult();
            if (f == juce::File()) return;
            const bool ok = f.replaceWithText (juce::JSON::toString (promptItemsToVar (items)));
            status = ok ? L ("Exportados ", "Exported ") + juce::String ((int) items.size()) + " -> " + f.getFileName() : "!" + L ("No se pudo escribir el archivo.", "Could not write the file.");
            repaint();
        });
    }

    void importItems()
    {
        chooser = std::make_unique<juce::FileChooser> (L ("Importar desde un archivo .json", "Import from a .json file"), settings.outputDir(), "*.json");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [this] (const juce::FileChooser& fc)
        {
            const auto f = fc.getResult();
            if (f == juce::File()) return;
            const auto in = parsePromptItems (juce::JSON::parse (f));
            int added = 0, skipped = 0;
            for (auto it : in)
            {
                if (it.name.isEmpty() || ! hasContent (it)) { ++skipped; continue; }
                const int ex = indexOfName (it.name);
                if (ex >= 0 && items[(size_t) ex].prompt == it.prompt && items[(size_t) ex].lyrics == it.lyrics) { ++skipped; continue; }   // identical: nothing to do
                if (ex >= 0)   // same name, different text: keep both, never overwrite
                {
                    const auto base = it.name + L (" (importado)", " (imported)");
                    juce::String nn = base; int n = 2;
                    while (indexOfName (nn) >= 0) nn = base + " " + juce::String (n++);
                    it.name = nn;
                }
                items.push_back (it); ++added;
            }
            status = in.empty() ? "!" + L ("El archivo no contiene elementos validos.", "The file has no valid items.")
                                : L ("Importados ", "Imported ") + juce::String (added) + (skipped > 0 ? L (" (omitidos ", " (skipped ") + juce::String (skipped) + ")" : juce::String());
            persist();
        });
    }

    int getNumRows() override { return (int) items.size(); }
    void paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool selected) override
    {
        if (row < 0 || row >= (int) items.size()) return;
        if (selected) { g.setColour (col::accent.withAlpha (0.25f)); g.fillRoundedRectangle (2.0f, 1.0f, (float) w - 4.0f, (float) h - 2.0f, 4.0f); }
        g.setColour (col::text); g.setFont (font (13.0f, selected));
        g.drawText (items[(size_t) row].name, 10, 0, w - 20, h, juce::Justification::centredLeft);
    }
    void selectedRowsChanged (int row) override
    {
        if (row >= 0 && row < (int) items.size())
        {
            nameEd.setText (items[(size_t) row].name, false); promptEd.setText (items[(size_t) row].prompt, false); lyricsEd.setText (items[(size_t) row].lyrics, false); status = {};
        }
        refreshButtons(); repaint();
    }
    void deleteKeyPressed (int) override { if (! nameEd.hasKeyboardFocus (true) && ! promptEd.hasKeyboardFocus (true) && ! lyricsEd.hasKeyboardFocus (true)) deleteSelected(); }

    Settings& settings;
    int kind;
    std::function<void (const PromptItem&)> applyFn;
    std::vector<PromptItem> items;
    juce::ListBox list;
    juce::TextEditor nameEd, promptEd, lyricsEd;
    juce::TextButton loadBtn, saveNewBtn, updateBtn, deleteBtn, importBtn, exportBtn, structBtn;
    std::vector<std::unique_ptr<juce::TextButton>> tagBtns;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::String status;
};

// ------------------------------------------------------------------ help
class HelpDialog : public Overlay
{
public:
    HelpDialog() : Overlay (980, 660, L ("AYUDA", "HELP"))
    {
        addAndMakeVisible (view);
        view.setViewedComponent (&content, false);
        view.setScrollBarsShown (true, false);
        content.secs = {
            { L ("EMPEZAR EN 4 PASOS", "QUICK START"),
              L ("1. La primera vez se abre el panel de modelos: elige uno (el ligero va bien en equipos modestos), mira el espacio que ocupa y elige la carpeta de descarga.\n"
                 "2. Escribe un prompt: estilo, ambiente, instrumentos y producción (en inglés funciona mejor). Si no sabes qué escribir, usa Guía de prompts o Sorpréndeme.\n"
                 "3. Elige LOOP / FRASE o PISTA COMPLETA, y cuántos compases quieres. Pulsa GENERAR.\n"
                 "4. Cuando termine, pulsa play (o arranca tu DAW) y arrastra la onda a tu proyecto.",
                 "1. The first time, the models panel opens: pick one (the light one runs well on modest computers), check the space it needs and choose the download folder.\n"
                 "2. Write a prompt: style, mood, instruments and production (English works best). If you are stuck, use Prompt guide or Surprise me.\n"
                 "3. Choose LOOP / PHRASE or FULL TRACK, and how many bars you want. Press GENERATE.\n"
                 "4. When it finishes, press play (or start your DAW) and drag the waveform into your project.") },
            { L ("LOOP O PISTA COMPLETA", "LOOP OR FULL TRACK"),
              L ("LOOP / FRASE: 1 a 16 compases, pensado para tener una línea de bajo, una batería o una idea de arreglo que se repite sin cortes. PISTA COMPLETA: una pieza entera (decenas de compases); tarda más. Todo se mide en compases, no en segundos.",
                 "LOOP / PHRASE: 1 to 16 bars, meant for a bass line, a drum loop or an arrangement idea that repeats seamlessly. FULL TRACK: a whole piece (dozens of bars); it takes longer. Everything is measured in bars, not seconds.") },
            { L ("SFX: EFECTOS DE SONIDO", "SFX: SOUND EFFECTS"),
              L ("SFX crea efectos de sonido (un golpe, pasos, lluvia, un motor, animales, ambientes...) en lugar de música. Necesita su propio modelo, Stable Audio 3 SFX (1,6 GB), que se descarga en MODELO. La duración se elige en segundos y no hay tempo ni compases. Activa «Loop continuo» para sonidos constantes (un motor, la lluvia): el final se mezcla con el principio y se repite sin corte. No sirve para golpes sueltos como un ladrido. Escribe en inglés para mejores resultados.",
                 "SFX makes sound effects (a hit, footsteps, rain, an engine, animals, ambiences...) instead of music. It needs its own model, Stable Audio 3 SFX (1.6 GB), downloaded under MODEL. The length is set in seconds and there is no tempo or bars. Turn on \"Continuous loop\" for steady sounds (an engine, rain): the end is blended into the start so it repeats seamlessly. It does not suit one-off hits such as a bark. Write in English for better results.") },
            { L ("TEMPO Y DAW", "TEMPO AND DAW"),
              L ("Como plugin, el tempo y el compás vienen del DAW (activa «Sync DAW»). En el Standalone eliges el tempo con el control Tempo. Los modelos no siguen el BPM al pie de la letra, así que al terminar la app mide el tempo real, lo ajusta a tu rejilla y recorta a compases exactos. Si la música no tiene un pulso claro (ambiente, pads), solo se recorta. La reproducción va anclada al transporte del DAW; «Inicio (compases)» coloca el clip en la línea de tiempo.",
                 "As a plugin, tempo and time signature come from the DAW (enable \"Host sync\"). In the Standalone you set the tempo with the Tempo control. Models do not follow the BPM exactly, so when it finishes the app measures the real tempo, stretches it onto your grid and trims it to exact bars. If the music has no clear pulse (ambient, pads) it is only trimmed. Playback is locked to the DAW transport; \"Start (bars)\" places the clip on the timeline.") },
            { L ("MODELOS Y VELOCIDAD", "MODELS AND SPEED"),
              L ("Magenta RealTime 2 Small y Stable Audio 3 Small: ligeros, solo instrumentales, muy rápidos incluso en una GTX 1650 (en esa tarjeta genera más rápido que tiempo real). YuE2 3B: canciones completas con voz (necesita letra; en una GTX 1650 se ejecuta en CPU, unas 11 veces la duración). ACE-Step 1.5 Turbo: más calidad, admite voz y letra, pero es pesado: con menos de 8 GB de VRAM se ejecuta en CPU (unas 6 veces la duración de la música). El cómputo es automático: usa la GPU y, si no cabe o falla, pasa a la CPU. Puedes forzarlo en Ajustes. Los modelos se descargan una vez, con reanudación y verificación; los comparten el plugin y el Standalone.",
                 "Magenta RealTime 2 Small and Stable Audio 3 Small: light, instrumental only, very fast even on a GTX 1650 (on that card it renders faster than real time). YuE2 3B: full songs with vocals (needs lyrics; on a GTX 1650 it runs on the CPU, about 11 times the length). ACE-Step 1.5 Turbo: higher quality, supports vocals and lyrics, but heavy: with less than 8 GB of VRAM it runs on the CPU (about 6 times the length of the music). Compute is automatic: it uses the GPU and falls back to the CPU if it does not fit or fails. You can force it in Settings. Models download once, with resume and verification, and are shared by the plugin and the Standalone.") },
            { L ("VOZ Y LETRA", "VOCALS AND LYRICS"),
              L ("Están desactivadas por defecto (instrumental). Solo se pueden activar con ACE-Step 1.5 o YuE2 3B: elige uno de esos modelos arriba, marca «Voz y letra» y escribe la letra (una línea por verso, con [verse], [chorus]...). Elige el idioma de la voz en Avanzado. «Letras / ampliar» abre un editor grande con etiquetas de sección ([intro], [verse], [chorus]...), una estructura típica y tu biblioteca de letras (guardar, cargar, editar, borrar, importar y exportar). Con ACE-Step, la tonalidad «Auto» elige una según la semilla (así el modelo respeta el tempo y va más rápido).",
                 "They are off by default (instrumental). They can only be enabled with ACE-Step 1.5 or YuE2 3B: choose one of those models at the top, tick \"Vocals and lyrics\" and write the lyrics (one line per verse, with [verse], [chorus]...). Choose the vocal language in Advanced. \"Lyrics / expand\" opens a large editor with section tags ([intro], [verse], [chorus]...), a typical structure and your lyrics library (save, load, edit, delete, import and export). With ACE-Step, key \"Auto\" picks one from the seed (that makes the model follow the tempo exactly and run faster).") },
            { L ("CAPA: UNA LÍNEA NUEVA SOBRE TU CLIP", "LAYER: A NEW LINE OVER YOUR CLIP"),
              L ("Con ACE-Step y un clip generado, pulsa CAPA, elige la pista (bajo, batería, guitarra, teclado, sintetizador, cuerdas...) y describe lo que quieres, por ejemplo «warm sub bass, simple root notes». La capa se genera con la misma duración y el mismo tempo que el clip y aparece como otra versión (T1 = original, T2 = capa). Arrástrala al DAW en otra pista. Es una función experimental: unas pistas salen mejor que otras.",
                 "With ACE-Step and a generated clip, press LAYER, choose the track (bass, drums, guitar, keyboard, synth, strings...) and describe what you want, for example \"warm sub bass, simple root notes\". The layer is generated with the same length and tempo as the clip and appears as another take (T1 = original, T2 = layer). Drag it onto another DAW track. It is experimental: some tracks work better than others.") },
            { L ("SAMPLE: LOOPS Y SONIDOS AISLADOS", "SAMPLE: LOOPS AND ISOLATED SOUNDS"),
              L ("SAMPLE genera loops y sonidos cortos y aislados (un loop de batería, un bajo 808, un arpegio, una textura...) para usarlos como material de producción. Funciona con el modelo que tengas seleccionado: Stable Audio 3 da los mejores samples (prompt preciso y tempo exacto), Magenta es muy rápido y ACE-Step da más calidad pero tarda más. Al activar SAMPLE con otro modelo y teniendo Stable Audio 3 instalado, la app te pregunta si quieres cambiar; nunca lo cambia sola. Elige 1-2 compases para algo corto: el modelo genera una duración mínima segura y la app recorta a tus compases. Pide siempre un sonido aislado e indica lo que no quieres: «drum loop, dry, no melody». Sorpréndeme y la Guía de prompts traen ejemplos de samples.",
                 "SAMPLE makes short, isolated loops and sounds (a drum loop, an 808 bass, an arpeggio, a texture...) to use as production material. It works with whichever model is selected: Stable Audio 3 makes the best samples (precise prompt and exact tempo), Magenta is very fast and ACE-Step gives more quality but takes longer. If you turn SAMPLE on with another model while Stable Audio 3 is installed, the app asks whether to switch; it never switches by itself. Pick 1-2 bars for something short: the model renders a safe minimum length and the app trims it to your bars. Always ask for an isolated sound and say what you do not want: \"drum loop, dry, no melody\". Surprise me and the Prompt guide include sample examples.") },
            { L ("STEMS Y MIDI (BETA)", "STEMS AND MIDI (BETA)"),
              L ("STEMS separa el clip en 6 pistas (batería, bajo, voz, otros, guitarra, piano) con un modelo diminuto de 41 MB que se descarga desde el panel de modelos. Al separar, se crea también un archivo MIDI (beta) con tres pistas: el bajo (una nota a la vez), los acordes (tríadas mayores y menores, una decisión por pulso) y la batería (bombo, caja, charles), cuantizado a semicorcheas. Cada chip se arrastra al DAW. No es un transcriptor general: revisa las notas en tu DAW.",
                 "STEMS splits the clip into 6 tracks (drums, bass, vocals, other, guitar, piano) with a tiny 41 MB model that you download from the models panel. Separating also creates a MIDI file (beta) with three tracks: the bass (one note at a time), the chords (major and minor triads, one decision per beat) and the drums (kick, snare, hats), quantised to 16th notes. Each chip can be dragged into the DAW. It is not a general transcriber: check the notes in your DAW.") },
            { L ("PROMPTS", "PROMPTS"),
              L ("Guía de prompts: bloques de estilo, ánimo, instrumentos y producción, y prompts completos. Sorpréndeme: un prompt de ejemplo al azar. Mis prompts: guarda, carga, edita, borra, importa y exporta tus prompts (lo que borra o sobrescribe pide confirmación). Para una línea suelta pide «drums only, no melody» o «bass only».",
                 "Prompt guide: building blocks for style, mood, instruments and production, plus full prompts. Surprise me: a random example prompt. My prompts: save, load, edit, delete, import and export your own prompts (anything that deletes or overwrites asks for confirmation). For a lone line ask for \"drums only, no melody\" or \"bass only\".") },
            { L ("AVANZADO", "ADVANCED"),
              L ("Pasos, semilla (la misma semilla repite el resultado), variaciones (varias versiones seguidas, T1-T4), creatividad, top-p, top-k, repetición, sampler, shift, prompt negativo, idioma de la voz, cómputo, ajuste automático de tempo y crossfade del loop.",
                 "Steps, seed (the same seed repeats the result), variations (several takes in a row, T1-T4), creativity, top-p, top-k, repetition, sampler, shift, negative prompt, vocal language, compute, automatic tempo lock and loop crossfade.") },
            { L ("RESULTADOS", "RESULTS"),
              L ("Arrastra la onda al DAW: es un WAV de 24 bits ya ajustado a tus compases. También se guarda en la carpeta de resultados (Abrir carpeta) y dentro de tu proyecto, así que al reabrirlo sigue ahí. Si cierras la ventana del plugin durante una generación, ésta continúa. La última generación se recuerda: al abrir de nuevo el plugin o el Standalone vuelve a estar cargada.",
                 "Drag the waveform into the DAW: it is a 24-bit WAV already fitted to your bars. It is also saved in the results folder (Open folder) and inside your project, so it is still there when you reopen it. If you close the plugin window during a generation, it keeps running. The last generation is remembered: when you open the plugin or the Standalone again it is loaded back.") },
            { L ("PROBLEMAS FRECUENTES", "TROUBLESHOOTING"),
              L ("• Error del motor: pulsa «Abrir registro» (aparece junto al estado) y comparte el contenido.\n• La descarga se corta: vuelve a pulsar Descargar; se reanuda.\n• No se puede escribir en la carpeta de modelos: elige otra en el panel de modelos.\n• Va lento: usa el modelo ligero o reduce los compases.\n• Windows SmartScreen: «Más información» → «Ejecutar de todas formas» (los binarios no están firmados).\n• Restaurar todo: Ajustes → Restaurar valores por defecto.",
                 "• Engine error: press \"Open log\" (next to the status) and share its contents.\n• The download stops: press Download again; it resumes.\n• Cannot write to the models folder: choose another one in the models panel.\n• It is slow: use the light model or fewer bars.\n• Windows SmartScreen: \"More info\" → \"Run anyway\" (the binaries are not code-signed).\n• Reset everything: Settings → Restore defaults.") },
            { L ("CRÉDITOS", "CREDITS"),
              L ("Music by DSK es software libre (GPLv3) de DSK Music — www.dskmusic.com. Motor: audio.cpp (Apache-2.0). Modelos: ACE-Step 1.5 (MIT) y Magenta RealTime 2 de Google (CC-BY-4.0). Más detalles en Ajustes.",
                 "Music by DSK is free software (GPLv3) by DSK Music — www.dskmusic.com. Engine: audio.cpp (Apache-2.0). Models: ACE-Step 1.5 (MIT) and Google Magenta RealTime 2 (CC-BY-4.0). More details in Settings.") },
            { L ("NOTA SOBRE LICENCIAS DE LOS MODELOS", "NOTE ON MODEL LICENCES"),
              L ("Cada modelo se descarga de Internet y conserva su propia licencia. YuE2 3B tiene licencia CC-BY-NC-4.0: solo permite uso NO comercial. Stable Audio 3 se usa bajo la Stability AI Community License (gratis por debajo de 1 M$ de ingresos anuales). Magenta RealTime 2 es CC-BY-4.0 (exige atribución) y ACE-Step 1.5 es MIT. Revisa la licencia del modelo que uses antes de publicar o vender música generada con él.",
                 "Each model is downloaded from the Internet and keeps its own licence. YuE2 3B is licensed CC-BY-NC-4.0: it only allows NON-commercial use. Stable Audio 3 is used under the Stability AI Community License (free below 1 M$ annual revenue). Magenta RealTime 2 is CC-BY-4.0 (attribution required) and ACE-Step 1.5 is MIT. Check the licence of the model you use before releasing or selling music made with it.") },
        };
    }
    void resized() override { Overlay::resized(); view.setBounds (panel().reduced (24, 0).withTrimmedTop (56).withTrimmedBottom (16)); content.setWidth (juce::jmax (300, view.getMaximumVisibleWidth() - 4)); }

private:
    struct Content : public juce::Component
    {
        std::vector<std::pair<juce::String, juce::String>> secs;
        std::vector<int> heights;
        void layoutOne (const juce::String& body, int w, juce::TextLayout& tl) const
        {
            juce::AttributedString as; as.setLineSpacing (2.5f);
            as.append (body, font (13.0f), col::text.withAlpha (0.92f));
            tl.createLayout (as, (float) w);
        }
        void setWidth (int w)
        {
            heights.clear(); int y = 0;
            for (auto& sc : secs) { juce::TextLayout tl; layoutOne (sc.second, w, tl); heights.push_back ((int) std::ceil (tl.getHeight())); y += 30 + heights.back() + 18; }
            setSize (w, y + 10);
        }
        void paint (juce::Graphics& g) override
        {
            int y = 0; size_t i = 0;
            for (auto& sc : secs)
            {
                g.setColour (col::accent); g.setFont (techFont (14.0f));
                g.drawText (sc.first, 0, y, getWidth(), 22, juce::Justification::centredLeft); y += 30;
                juce::TextLayout tl; layoutOne (sc.second, getWidth(), tl);
                tl.draw (g, juce::Rectangle<float> (0.0f, (float) y, (float) getWidth(), (float) heights[i]));
                y += heights[i] + 18; ++i;
            }
        }
    };
    juce::Viewport view;
    Content content;
};
}
