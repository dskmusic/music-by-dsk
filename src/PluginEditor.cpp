#include "PluginEditor.h"

using namespace gx;
using namespace gx::ui;

namespace
{
const char* kKeys[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
const char* kSigs[] = { "4/4", "3/4", "6/8", "2/4", "5/4", "7/8", "12/8" };

bool writeWav (const juce::File& f, const juce::AudioBuffer<float>& b, double sr)
{
    f.getParentDirectory().createDirectory();
    f.deleteFile();
    std::unique_ptr<juce::OutputStream> os = f.createOutputStream();
    if (os == nullptr) return false;
    juce::WavAudioFormat w;
    auto wr = w.createWriterFor (os, juce::AudioFormatWriterOptions {}.withSampleRate (sr).withNumChannels (b.getNumChannels()).withBitsPerSample (24));
    return wr != nullptr && wr->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
}

juce::String slug (const juce::String& s)
{
    juce::String o;
    for (auto c : s.toLowerCase().substring (0, 28)) o << (juce::CharacterFunctions::isLetterOrDigit (c) ? juce::String::charToString (c) : juce::String ("-"));
    while (o.contains ("--")) o = o.replace ("--", "-");
    return o.trimCharactersAtStart ("-").trimCharactersAtEnd ("-");
}
}

MusicEditor::MusicEditor (MusicProcessor& p)
    : AudioProcessorEditor (p), proc (p), settings (p.settings), stage (p)
{
    gx::uiEnglish() = forcedLanguage().isNotEmpty() ? forcedLanguage() == "en" : settings.english();
    setLookAndFeel (&lnf);
    addAndMakeVisible (root);
    for (auto* c : std::initializer_list<juce::Component*> { &stage, &modelBtn, &helpBtn, &settingsBtn, &prompt, &lyrics, &guideBtn, &surpriseBtn, &advBtn, &promptsBtn, &fullBtn, &loopBtn, &layerBtn,
                                                              &barsSlider, &bpmSlider, &gainSlider, &offsetSlider, &sigBox, &keyBox, &trackBox, &syncToggle, &loopToggle, &vocalsToggle,
                                                              &generateBtn, &logBtn, &playBtn, &stopBtn, &rewindBtn, &folderBtn, &midiBtn, &stemsBtn })
        root.addAndMakeVisible (*c);
    for (auto& t : takeBtns) root.addChildComponent (t);
    {
        const char* names[] = { "drums", "bass", "vocals", "other", "guitar", "piano", "midi" };
        const juce::Colour cols[] = { col::accent, col::accent3, col::accent2, juce::Colour (0xff9fb7c9), juce::Colour (0xffffcf6e), juce::Colour (0xff4fe3c1), juce::Colour (0xffffffff) };
        for (size_t i = 0; i < stemChips.size(); ++i) { stemChips[i].name = names[i]; stemChips[i].colour = cols[i]; root.addAndMakeVisible (stemChips[i]); }
    }
    root.addChildComponent (toastLabel);
    toastLabel.setInterceptsMouseClicks (false, false);
    toastLabel.setJustificationType (juce::Justification::centred);
    toastLabel.setFont (font (13.0f, true));
    toastLabel.setColour (juce::Label::backgroundColourId, col::bgDeep.withAlpha (0.96f));
    toastLabel.setColour (juce::Label::outlineColourId, col::accent);
    toastLabel.setColour (juce::Label::textColourId, col::text);

    prompt.setMultiLine (true, true); prompt.setReturnKeyStartsNewLine (true); prompt.setFont (font (14.0f));
    lyrics.setMultiLine (true, true); lyrics.setReturnKeyStartsNewLine (true); lyrics.setFont (font (13.0f));
    prompt.onTextChange = lyrics.onTextChange = [this] { dirty = true; };

    fullBtn.setClickingTogglesState (true); loopBtn.setClickingTogglesState (true);
    fullBtn.setRadioGroupId (11); loopBtn.setRadioGroupId (11);
    fullBtn.onClick = [this] { if (fullBtn.getToggleState()) { layerMode = false; setMode (false); } };
    loopBtn.onClick = [this] { if (loopBtn.getToggleState()) { layerMode = false; setMode (true); } };
    midiBtn.onClick = [this]
    {
        auto clip = proc.getClip();
        if (clip == nullptr || proc.stemsOf != clip || proc.stems.empty()) { toast (L ("Primero separa los stems del clip.", "Separate the clip's stems first.")); return; }
        juce::AudioFormatManager fm; fm.registerBasicFormats();
        auto load = [&] (const juce::String& n, juce::AudioBuffer<float>& b, double& sr)
        {
            for (auto& pr : proc.stems)
                if (pr.first == n)
                {
                    std::unique_ptr<juce::AudioFormatReader> rd (fm.createReaderFor (pr.second));
                    if (rd == nullptr) return false;
                    b.setSize ((int) rd->numChannels, (int) rd->lengthInSamples); rd->read (&b, 0, (int) rd->lengthInSamples, 0, true, true); sr = rd->sampleRate; return true;
                }
            return false;
        };
        juce::AudioBuffer<float> bb, dd; double sb = 44100.0, sd = 44100.0;
        std::vector<midi::Note> bass, drums;
        if (load ("bass", bb, sb)) bass = midi::bassLine (bb, sb, clip->bpm);
        if (load ("drums", dd, sd)) drums = midi::drumHits (dd, sd, clip->bpm);
        if (bass.empty() && drums.empty()) { toast (L ("No se han encontrado notas en el bajo ni en la bateria.", "No notes were found in the bass or drums.")); return; }
        const auto dir = proc.stems.front().second.getParentDirectory();
        const auto f = dir.getChildFile (dir.getFileName().replace ("-stems", "") + ".mid");
        if (! midi::writeFile (f, bass, drums, clip->bpm, clip->num, clip->den)) { toast (L ("No se pudo escribir el MIDI.", "Could not write the MIDI file.")); return; }
        proc.stems.erase (std::remove_if (proc.stems.begin(), proc.stems.end(), [] (auto& pr) { return pr.first == "midi"; }), proc.stems.end());
        proc.stems.push_back ({ "midi", f });
        toast (L ("MIDI (beta): ", "MIDI (beta): ") + juce::String ((int) bass.size()) + L (" notas de bajo, ", " bass notes, ") + juce::String ((int) drums.size()) + L (" golpes de bateria. Arrastra el chip MIDI.", " drum hits. Drag the MIDI chip."));
    };
    layerBtn.setClickingTogglesState (true); layerBtn.setRadioGroupId (11);
    layerBtn.onClick = [this] { layerMode = layerBtn.getToggleState(); if (! layerMode) fullBtn.setToggleState (! gp.loop, juce::dontSendNotification), loopBtn.setToggleState (gp.loop, juce::dontSendNotification); updateEnabled(); repaint(); };
    { const char* tr[] = { "bass", "drums", "guitar", "keyboard", "synth", "strings", "brass", "woodwinds", "percussion", "fx" }; for (int i = 0; i < 10; ++i) trackBox.addItem (tr[i], i + 1); trackBox.setSelectedId (1, juce::dontSendNotification); }
    for (auto* b : { &guideBtn, &surpriseBtn, &advBtn, &promptsBtn }) b->getProperties().set ("small", true);
    root.addAndMakeVisible (logoLink);
    logoLink.onHover = [this] (bool h) { logoHover = h; root.repaint (0, 0, 460, 64); };
    generateBtn.getProperties().set ("big", true);
    generateBtn.setColour (juce::TextButton::buttonColourId, col::accent);
    generateBtn.setColour (juce::TextButton::textColourOffId, juce::Colours::black);

    barsSlider.setSliderStyle (juce::Slider::IncDecButtons);
    barsSlider.setRange (1, 256, 1);
    barsSlider.setTextBoxStyle (juce::Slider::TextBoxLeft, false, 70, 26);
    barsSlider.onValueChange = [this] { dirty = true; repaint(); };
    for (auto* s : { &bpmSlider, &gainSlider, &offsetSlider }) { s->setSliderStyle (juce::Slider::LinearHorizontal); s->setTextBoxStyle (juce::Slider::TextBoxRight, false, 58, 22); }
    bpmSlider.setTextValueSuffix (" BPM"); gainSlider.setTextValueSuffix (" dB");
    bpmAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, ids::bpm, bpmSlider);
    gainAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, ids::gain, gainSlider);
    offsetAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, ids::offset, offsetSlider);
    syncAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, ids::sync, syncToggle);
    loopAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, ids::loop, loopToggle);
    bpmSlider.onValueChange = [this] { repaint(); };

    for (int i = 0; i < 7; ++i) sigBox.addItem (kSigs[i], i + 1);
    keyBox.addItem ("Auto", 1);
    for (int i = 0; i < 12; ++i) { keyBox.addItem (juce::String (kKeys[i]) + " major", 2 + i); keyBox.addItem (juce::String (kKeys[i]) + " minor", 14 + i); }
    sigBox.onChange = keyBox.onChange = [this] { dirty = true; repaint(); };
    vocalsToggle.onClick = [this] { dirty = true; updateEnabled(); };

    modelBtn.onClick = [this] { openOverlay (2); };
    settingsBtn.onClick = [this] { openOverlay (3); };
    helpBtn.onClick = [this] { openOverlay (6); };
    guideBtn.onClick = [this] { openOverlay (1); };
    advBtn.onClick = [this] { openOverlay (4); };
    promptsBtn.onClick = [this] { openOverlay (5); };
    surpriseBtn.onClick = [this]
    {
        const auto& ex = guideExamples();
        prompt.setText (juce::String::fromUTF8 (ex[(size_t) juce::Random::getSystemRandom().nextInt ((int) ex.size())]), true);
    };
    logBtn.getProperties().set ("small", true);
    logBtn.onClick = [this] { auto f = settings.dataDir().getChildFile ("last-generation.log"); if (f.existsAsFile()) f.startAsProcess(); };
    generateBtn.onClick = [this] { if (generating) return; startGenerate(); };
    playBtn.onClick = [this] { proc.standalonePlaying = ! proc.standalonePlaying.load(); };
    stopBtn.onClick = [this] { proc.standalonePlaying = false; proc.rewindRequest = true; };
    rewindBtn.onClick = [this] { proc.rewindRequest = true; };
    stemsBtn.onClick = [this]
    {
        auto clip = proc.getClip();
        const auto* sp = findModel ("stems6");
        if (clip == nullptr) { toast (L ("Genera o carga un clip primero.", "Generate or load a clip first.")); return; }
        if (sp == nullptr || ! isModelInstalled (settings, *sp) || ! isWorkerInstalled (settings)) { toast (L ("Descarga el separador de stems (41 MB) en MODELO.", "Download the stem separator (41 MB) under MODEL.")); openOverlay (2); return; }
        if (proc.stemJob != nullptr && ! proc.stemJob->state().done) return;
        proc.stems.clear(); proc.stemsOf = clip;
        proc.stemJob = std::make_unique<StemJob> (settings, clip->audio, clip->sampleRate, clip->file != juce::File() ? clip->file.getFileNameWithoutExtension() : juce::String ("clip"));
        proc.stemJob->startThread();
    };
    folderBtn.onClick = [this] { settings.outputDir().createDirectory(); settings.outputDir().revealToUser(); };
    for (size_t i = 0; i < takeBtns.size(); ++i)
    {
        takeBtns[i].setClickingTogglesState (true); takeBtns[i].setRadioGroupId (12);
        takeBtns[i].onClick = [this, i] { if (i < proc.genTakes.size()) { proc.setClip (proc.genTakes[i]); stage.setClip (proc.genTakes[i]); } };
    }
    stage.progressFn = [this] { return proc.generator ? (float) (proc.genTakeIdx + proc.generator->progress()) / (float) juce::jmax (1, gp.takes) : 0.0f; };
    stage.phaseFn = [this]
    {
        const auto ph = proc.generator ? proc.generator->phase() : juce::String();
        return gp.takes > 1 ? L ("Version ", "Take ") + juce::String (proc.genTakeIdx + 1) + "/" + juce::String (gp.takes) + "  -  " + ph : ph;
    };
    stage.onCancel = [this] { if (proc.generator) proc.generator->cancel(); };

    root.painter = [this] (juce::Graphics& g) { g.fillAll (col::bg); paintHeader (g); paintCards (g); };
    tooltips = std::make_unique<juce::TooltipWindow> (&root, 600);
    setWantsKeyboardFocus (true);
    for (auto* c : root.getChildren()) if (dynamic_cast<juce::Button*> (c) != nullptr) c->setWantsKeyboardFocus (false);
    for (auto& t : takeBtns) t.setWantsKeyboardFocus (false);
    loadUi();
    applyLanguage();
    stage.setClip (proc.getClip());
    if (auto c = proc.getClip()) { proc.genTakes = { c }; }
    if (! proc.isStandalone()) constrainer.setFixedAspectRatio ((double) kDesignW / kDesignH);   // the Standalone window proc.genTakes any shape and can be maximised
    constrainer.setSizeLimits (kDesignW / 2, kDesignH / 2, 4096, 2400);
    setConstrainer (&constrainer);
    setResizable (true, true);
    setSize (kDesignW, kDesignH);
    updateEnabled();
    if (proc.generator != nullptr)   // the window was closed during a generation: pick it up again
    {
        gp = proc.genParams; generating = true; stage.setBusy (true);
        juce::Component::SafePointer<MusicEditor> sp (this);
        proc.generator->onFinished = [sp] { if (sp != nullptr) sp->onTakeDone(); };
        if (! proc.generator->isThreadRunning()) juce::MessageManager::callAsync ([sp] { if (sp != nullptr) sp->onTakeDone(); });
        updateEnabled();
    }
    startTimerHz (30);
}

MusicEditor::~MusicEditor()
{
    stopTimer();
    saveUi();
    if (proc.generator != nullptr) proc.generator->onFinished = nullptr;   // jobs keep running without a window
    setLookAndFeel (nullptr);
}

void MusicEditor::resized()
{
    const float sc = juce::jmin ((float) getWidth() / (float) kDesignW, (float) getHeight() / (float) kDesignH);
    root.setBounds (0, 0, kDesignW, kDesignH);   // any extra room (maximised Standalone) becomes side/top margins
    root.setTransform (juce::AffineTransform::scale (sc).translated (((float) getWidth() - kDesignW * sc) * 0.5f, ((float) getHeight() - kDesignH * sc) * 0.5f));
    layout();
}

void MusicEditor::layout()
{
    modelBtn.setBounds (590, 16, 310, 32);
    helpBtn.setBounds (910, 16, 110, 32);
    settingsBtn.setBounds (1030, 16, 134, 32);
    cardPrompt = { 16, 76, 456, 226 };
    prompt.setBounds (32, 104, 424, 118);
    guideBtn.setBounds (32, 232, 100, 30); surpriseBtn.setBounds (140, 232, 100, 30); promptsBtn.setBounds (248, 232, 100, 30); advBtn.setBounds (356, 232, 100, 30);
    logoLink.setBounds (16, 6, 330, 56);
    cardTiming = { 16, 310, 456, 204 };
    fullBtn.setBounds (32, 338, 140, 32); loopBtn.setBounds (178, 338, 140, 32); layerBtn.setBounds (324, 338, 132, 32);
    barsSlider.setBounds (112, 380, 160, 28);
    sigBox.setBounds (360, 380, 96, 28);
    keyBox.setBounds (112, 416, 160, 28); trackBox.setBounds (112, 416, 160, 28);
    syncToggle.setBounds (360, 416, 100, 28);
    bpmSlider.setBounds (112, 452, 344, 28);
    cardVoice = { 16, 522, 456, 104 };
    vocalsToggle.setBounds (28, 546, 300, 24);
    lyrics.setBounds (32, 574, 424, 44);
    generateBtn.setBounds (16, 636, 456, 66);

    stage.setBounds (488, 76, 676, 340);
    cardTransport = { 488, 426, 676, 70 };
    rewindBtn.setBounds (504, 456, 44, 34); playBtn.setBounds (552, 456, 72, 34); stopBtn.setBounds (628, 456, 60, 34);
    loopToggle.setBounds (704, 459, 100, 28);
    offsetSlider.setBounds (820, 460, 150, 24);
    gainSlider.setBounds (990, 460, 160, 24);
    for (size_t i = 0; i < takeBtns.size(); ++i) takeBtns[i].setBounds (504 + (int) i * 66, 506, 60, 32);
    folderBtn.setBounds (790, 506, 130, 32); midiBtn.setBounds (930, 506, 104, 32); stemsBtn.setBounds (1044, 506, 106, 32);
    cardStems = { 488, 548, 676, 58 };
    for (size_t i = 0; i < stemChips.size(); ++i) stemChips[i].setBounds (cardStems.getX() + 80 + (int) i * 84, cardStems.getY() + 15, 78, 30);
    cardInfo = { 488, 614, 676, 90 };
    logBtn.setBounds (1040, 620, 112, 24);
    toastLabel.setBounds (290, 566, 600, 40);
    if (overlay != nullptr) overlay->setBounds (root.getLocalBounds());
}

void MusicEditor::applyLanguage()
{
    prompt.setTextToShowWhenEmpty (L ("Describe la musica: estilo, ambiente, instrumentos... (mejor en ingles)", "Describe the music: style, mood, instruments... (English works best)"), col::textDim);
    lyrics.setTextToShowWhenEmpty (L ("Letra (opcional). Usa [verse], [chorus]... una linea por verso.", "Lyrics (optional). Use [verse], [chorus]... one line per verse."), col::textDim);
    guideBtn.setButtonText (L ("Guia de prompts", "Prompt guide"));
    surpriseBtn.setButtonText (L ("Sorprendeme", "Surprise me"));
    advBtn.setButtonText (L ("Avanzado...", "Advanced..."));
    promptsBtn.setButtonText (L ("Mis prompts", "My prompts"));
    fullBtn.setButtonText (L ("PISTA COMPLETA", "FULL TRACK")); loopBtn.setButtonText (L ("LOOP / FRASE", "LOOP / PHRASE")); layerBtn.setButtonText (L ("CAPA", "LAYER"));
    syncToggle.setButtonText (L ("Sync DAW", "Host sync")); loopToggle.setButtonText (L ("Loop", "Loop"));
    vocalsToggle.setButtonText (L ("Voz y letra (desactivada = instrumental)", "Vocals and lyrics (off = instrumental)"));
    generateBtn.setButtonText (generating ? L ("GENERANDO...", "GENERATING...") : L ("GENERAR", "GENERATE"));
    playBtn.setButtonText (proc.isStandalone() ? L ("PLAY", "PLAY") : L ("PREESC.", "PREVIEW")); stopBtn.setButtonText ("STOP"); rewindBtn.setButtonText ("|<");
    logBtn.setButtonText (L ("Abrir registro", "Open log"));
    folderBtn.setButtonText (L ("Abrir carpeta", "Open folder")); midiBtn.setButtonText ("MIDI (beta)"); stemsBtn.setButtonText ("Stems");
    settingsBtn.setButtonText (L ("AJUSTES", "SETTINGS"));
    helpBtn.setButtonText (L ("AYUDA", "HELP"));
    for (size_t i = 0; i < takeBtns.size(); ++i) takeBtns[i].setButtonText ("T" + juce::String ((int) i + 1));
    stage.repaint(); repaint();
}

void MusicEditor::setMode (bool loop)
{
    gp.loop = loop;
    barsSlider.setValue (loop ? barsLoop : barsFull, juce::dontSendNotification);
    dirty = true; updateEnabled(); repaint();
}

double MusicEditor::effectiveBpm() const
{
    const bool sync = proc.apvts.getRawParameterValue (ids::sync)->load() > 0.5f;
    return (sync && proc.hostHasTransport.load() && proc.hostBpm.load() > 1.0) ? proc.hostBpm.load() : (double) proc.apvts.getRawParameterValue (ids::bpm)->load();
}

void MusicEditor::effectiveSig (int& num, int& den) const
{
    const bool sync = proc.apvts.getRawParameterValue (ids::sync)->load() > 0.5f;
    if (sync && proc.hostHasTransport.load()) { num = (int) proc.hostNumerator.load(); den = (int) proc.hostDenominator.load(); return; }
    const auto t = juce::String (kSigs[juce::jlimit (0, 6, sigBox.getSelectedId() - 1)]);
    num = t.upToFirstOccurrenceOf ("/", false, false).getIntValue(); den = t.fromFirstOccurrenceOf ("/", false, false).getIntValue();
}

void MusicEditor::updateEnabled()
{
    const auto* spec = findModel (settings.activeModel());
    const bool installed = spec != nullptr && isModelInstalled (settings, *spec) && isWorkerInstalled (settings);
    const bool canVoice = spec != nullptr && spec->vocals;
    vocalsToggle.setEnabled (canVoice && ! generating);
    lyrics.setEnabled (canVoice && vocalsToggle.getToggleState());
    lyrics.setAlpha (lyrics.isEnabled() ? 1.0f : 0.45f);
    if (! canVoice && vocalsToggle.getToggleState()) vocalsToggle.setToggleState (false, juce::dontSendNotification);
    const bool standalone = proc.isStandalone();
    syncToggle.setVisible (! standalone);
    for (auto* b : { &playBtn, &stopBtn, &rewindBtn }) b->setVisible (true);   // in a plugin they preview the clip when the host is stopped
    const bool hostLive = ! standalone && proc.hostHasTransport.load() && syncToggle.getToggleState();
    bpmSlider.setEnabled (! hostLive && ! layerMode); sigBox.setEnabled (! hostLive && ! layerMode);
    const bool canLayer = spec != nullptr && spec->family == "ace_step" && installed && proc.getClip() != nullptr && ! generating;
    if (layerMode && ! canLayer && ! generating) layerMode = false;
    layerBtn.setEnabled (canLayer);
    fullBtn.setToggleState (! layerMode && ! gp.loop, juce::dontSendNotification); loopBtn.setToggleState (! layerMode && gp.loop, juce::dontSendNotification); layerBtn.setToggleState (layerMode, juce::dontSendNotification);
    trackBox.setVisible (layerMode); keyBox.setVisible (! layerMode);
    barsSlider.setEnabled (! layerMode);
    logBtn.setVisible (lastFailed);
    generateBtn.setEnabled (! generating);
    generateBtn.setButtonText (generating ? L ("GENERANDO...", "GENERATING...") : (installed ? (layerMode ? L ("GENERAR CAPA", "GENERATE LAYER") : L ("GENERAR", "GENERATE")) : L ("ELEGIR MODELO", "GET A MODEL")));
    modelBtn.setButtonText (spec != nullptr && installed ? L ("MODELO: ", "MODEL: ") + juce::String::fromUTF8 (settings.english() ? spec->nameEn : spec->nameEs) : L ("DESCARGAR UN MODELO", "DOWNLOAD A MODEL"));
    for (size_t i = 0; i < takeBtns.size(); ++i) { takeBtns[i].setVisible (i < proc.genTakes.size() && proc.genTakes.size() > 1); }
    stemsBtn.setEnabled (proc.getClip() != nullptr && ! (proc.stemJob != nullptr));
    midiBtn.setEnabled (proc.stemsOf != nullptr && proc.stemsOf == proc.getClip() && ! proc.stems.empty());
}

juce::File MusicEditor::clipFileFor (const GenParams& p, int seed) const
{
    return settings.outputDir().getChildFile (juce::Time::getCurrentTime().formatted ("%Y%m%d-%H%M%S") + "-" + slug (p.prompt.isEmpty() ? "music" : p.prompt) + "-s" + juce::String (seed) + ".wav");
}

void MusicEditor::startGenerate()
{
    const auto* spec = findModel (settings.activeModel());
    if (spec == nullptr || ! isModelInstalled (settings, *spec) || ! isWorkerInstalled (settings)) { openOverlay (2); return; }
    saveUi();
    gp.modelId = spec->id;
    gp.prompt = prompt.getText();
    gp.vocals = vocalsToggle.getToggleState() && spec->vocals;
    gp.lyrics = lyrics.getText();
    const int ki = keyBox.getSelectedId();
    gp.key = ki <= 1 ? juce::String() : keyBox.getText();
    gp.bars = (int) barsSlider.getValue();
    gp.bpm = effectiveBpm();
    effectiveSig (gp.num, gp.den);
    const auto b = settings.backendPref();
    gp.backend = b;
    const double maxBars = std::floor (spec->maxSeconds / dsp::barSeconds (gp.bpm, gp.num, gp.den) / 1.12);
    if (gp.bars > maxBars)
    {
        gp.bars = juce::jmax (1, (int) maxBars); barsSlider.setValue (gp.bars, juce::dontSendNotification);
        toast (L ("Este modelo admite como maximo ", "This model supports at most ") + juce::String (gp.bars) + L (" compases a este tempo.", " bars at this tempo."));
    }
    if (layerMode)
    {
        auto src = proc.getClip();
        if (src == nullptr || spec->family != "ace_step") { toast (L ("La capa necesita un clip y ACE-Step.", "A layer needs a clip and ACE-Step.")); return; }
        gp.route = "lego"; gp.trackName = trackBox.getText(); gp.source = std::make_shared<juce::AudioBuffer<float>> (src->audio); gp.sourceRate = src->sampleRate;
        gp.bars = src->bars; gp.bpm = src->bpm; gp.num = src->num; gp.den = src->den; gp.loop = src->loop; gp.takes = 1;
        if (proc.genTakes.empty()) proc.genTakes.push_back (src);   // keep the original next to its layer (T1 / T2)
        proc.genTakeIdx = 0; generating = true; proc.genParams = gp;
    }
    else
    {
        gp.route = "text2music"; gp.source = nullptr;
        proc.genTakes.clear(); proc.genTakeIdx = 0; generating = true; proc.genParams = gp;
    }
    updateEnabled();
    startTake();
}

void MusicEditor::startTake()
{
    GenParams p = gp;
    if (p.seed >= 0) p.seed += proc.genTakeIdx;
    proc.generator = std::make_unique<Generator> (settings, p);
    proc.generator->onFinished = [sp = juce::Component::SafePointer<MusicEditor> (this)] { if (sp != nullptr) sp->onTakeDone(); };
    stage.setBusy (true);
    genStart = juce::Time::getMillisecondCounterHiRes() * 0.001;
    proc.generator->startThread();
}

void MusicEditor::onTakeDone()
{
    if (proc.generator == nullptr) return;
    const auto& r = proc.generator->result();
    if (! r.ok)
    {
        lastFailed = ! r.cancelled;
        info = r.cancelled ? L ("Generacion cancelada.", "Generation cancelled.")
                           : L ("Error del motor (detalles en el registro): ", "Engine error (details in the log): ") + r.error.replaceCharacters ("\r\n", "  ").trim().substring (0, 150);
        proc.generator.reset(); generating = false; stage.setBusy (false); updateEnabled(); repaint();
        return;
    }
    auto clip = std::make_shared<Clip>();
    clip->audio = r.fitted; clip->sampleRate = r.sampleRate; clip->bpm = gp.bpm; clip->bars = gp.bars; clip->num = gp.num; clip->den = gp.den;
    clip->loop = gp.loop; clip->seed = r.seed; clip->prompt = gp.prompt;
    clip->name = (gp.route == "lego" ? "[" + gp.trackName.toUpperCase() + "] " : juce::String()) + (gp.prompt.isEmpty() ? juce::String ("Music") : gp.prompt.substring (0, 48)) + "  (seed " + juce::String (r.seed) + ")";
    clip->file = clipFileFor (gp, r.seed);
    if (! writeWav (clip->file, clip->audio, clip->sampleRate)) clip->file = juce::File();
    const double secs = juce::Time::getMillisecondCounterHiRes() * 0.001 - genStart;
    info = L ("Generado en ", "Generated in ") + juce::String (secs, 0) + " s (" + (r.backendUsed == "cpu" ? "CPU" : "GPU: " + r.backendUsed) + ")  -  "
         + (r.detectedBpm > 0 ? L ("tempo detectado ", "detected tempo ") + juce::String (r.detectedBpm, 1) + " BPM, " + L ("ajustado x", "stretched x") + juce::String (r.stretch, 3)
                              : L ("sin pulso claro: sin ajuste de tempo (solo recorte a compases)", "no clear pulse: tempo not adjusted (trimmed to bars only)"));
    lastFailed = false;
    proc.genTakes.push_back (clip);
    proc.setClip (clip); stage.setClip (clip);
    for (size_t i = 0; i < takeBtns.size(); ++i) takeBtns[i].setToggleState (i + 1 == proc.genTakes.size(), juce::dontSendNotification);
    proc.generator.reset();
    if (++proc.genTakeIdx < gp.takes) { startTake(); updateEnabled(); return; }
    finishBatch();
}

void MusicEditor::finishBatch()
{
    generating = false; stage.setBusy (false); updateEnabled(); repaint();
    toast (L ("Listo: arrastra la onda a tu DAW o pulsa play.", "Done: drag the waveform to your DAW or press play."));
}

void MusicEditor::toast (const juce::String& s)
{
    toastText = s; toastUntil = juce::Time::getMillisecondCounterHiRes() * 0.001 + 4.0;
    toastLabel.setText (s, juce::dontSendNotification); toastLabel.setVisible (true); toastLabel.toFront (false);
}

void MusicEditor::startInstall (const juce::String& id)
{
    proc.installer = std::make_unique<Installer> (settings, id);
    proc.installer->startThread();
    pendingModel = id;
}

void MusicEditor::useModel (const juce::String& id)
{
    settings.setActiveModel (id);
    closeOverlay();
    updateEnabled(); repaint();
}

void MusicEditor::showOverlay (std::unique_ptr<juce::Component> o)
{
    overlay = std::move (o);
    root.addAndMakeVisible (*overlay);
    overlay->setBounds (root.getLocalBounds());
    overlay->toFront (true);
    if (auto* ov = dynamic_cast<Overlay*> (overlay.get())) ov->onClose = [this] { closeOverlay(); };
}

void MusicEditor::closeOverlay()
{
    juce::MessageManager::callAsync ([sp = juce::Component::SafePointer<MusicEditor> (this)] { if (sp != nullptr) { sp->overlay.reset(); sp->updateEnabled(); sp->repaint(); } });
}

void MusicEditor::openOverlay (int which)
{
    if (which == 1)
        showOverlay (std::make_unique<GuideDialog> ([this] (const juce::String& t, bool replace)
        {
            if (replace || prompt.getText().isEmpty()) prompt.setText (t, true);
            else prompt.setText (prompt.getText().trimEnd() + ", " + t, true);
            if (replace) closeOverlay();
        }));
    else if (which == 2)
        showOverlay (std::make_unique<ModelDialog> (settings,
            [this] { return proc.installer ? proc.installer->state() : Installer::State {}; },
            [this] { return proc.installer != nullptr && ! proc.installer->state().done; },
            [this] (const juce::String& id) { startInstall (id); },
            [this] { if (proc.installer) proc.installer->signalThreadShouldExit(); },
            [this] (const juce::String& id) { useModel (id); }));
    else if (which == 3)
        showOverlay (std::make_unique<SettingsDialog> (settings,
            [this]
            {
                gx::uiEnglish() = settings.english(); applyLanguage(); updateEnabled();
                juce::MessageManager::callAsync ([sp = juce::Component::SafePointer<MusicEditor> (this)] { if (sp != nullptr) sp->openOverlay (3); });
            },
            [this] { juce::MessageManager::callAsync ([sp = juce::Component::SafePointer<MusicEditor> (this)] { if (sp != nullptr) sp->openOverlay (2); }); },
            [this] { juce::MessageManager::callAsync ([sp = juce::Component::SafePointer<MusicEditor> (this)] { if (sp != nullptr) sp->resetToDefaults(); }); }));
    else if (which == 4)
        showOverlay (std::make_unique<AdvancedDialog> (gp, [this] { dirty = true; }));
    else if (which == 6)
        showOverlay (std::make_unique<HelpDialog>());
    else if (which == 5)
        showOverlay (std::make_unique<PromptsDialog> (settings, PromptItem { juce::String(), prompt.getText(), lyrics.getText() },
            [this] (const PromptItem& it) { prompt.setText (it.prompt, true); lyrics.setText (it.lyrics, true); dirty = true; }));
}

void MusicEditor::loadUi()
{
    loadingUi = true;
    auto t = proc.ui();
    prompt.setText (t.getProperty ("prompt", "").toString(), false);
    lyrics.setText (t.getProperty ("lyrics", "").toString(), false);
    gp.loop = (bool) t.getProperty ("loop", true);
    barsLoop = t.getProperty ("barsLoop", 4); barsFull = t.getProperty ("barsFull", 32);
    barsSlider.setValue (gp.loop ? barsLoop : barsFull, juce::dontSendNotification);
    sigBox.setSelectedId (t.getProperty ("sig", 1), juce::dontSendNotification);
    keyBox.setSelectedId (t.getProperty ("key", 1), juce::dontSendNotification);
    vocalsToggle.setToggleState ((bool) t.getProperty ("vocals", false), juce::dontSendNotification);
    gp.steps = t.getProperty ("steps", 8); gp.takes = t.getProperty ("takes", 1); gp.lmTemp = t.getProperty ("lmTemp", 0.85); gp.topP = t.getProperty ("topP", 0.9);
    gp.topK = t.getProperty ("topK", 0); gp.lmRep = t.getProperty ("lmRep", 1.0); gp.shift = t.getProperty ("shift", 1.0); gp.temperature = t.getProperty ("temperature", 1.0);
    gp.crossfadeMs = t.getProperty ("crossfade", 60.0); gp.sampler = t.getProperty ("sampler", "euler").toString(); gp.language = t.getProperty ("language", "en").toString();
    gp.tempoLock = (bool) t.getProperty ("tempoLock", true); gp.negative = t.getProperty ("negative", "").toString(); gp.seed = t.getProperty ("seed", -1);
    gp.backend = settings.backendPref();
    if (settings.activeModel().isEmpty() || findModel (settings.activeModel()) == nullptr || ! isModelInstalled (settings, *findModel (settings.activeModel())))
        for (auto& m : catalog()) if (m.tier != "tool" && isModelInstalled (settings, m)) { settings.setActiveModel (m.id); break; }
    loadingUi = false;
}

void MusicEditor::resetToDefaults()
{
    if (generating) { toast (L ("Espera a que termine la generacion.", "Wait for the generation to finish.")); return; }
    settings.resetAll();
    for (auto* prm : proc.getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (prm)) rp->setValueNotifyingHost (rp->getDefaultValue());
    proc.ui().removeAllProperties (nullptr);
    gp = GenParams();
    barsLoop = 4; barsFull = 32;
    gx::uiEnglish() = settings.english();
    loadUi();
    applyLanguage();
    updateEnabled();
    info = {};
    overlay.reset();
    toast (L ("Valores por defecto restaurados.", "Defaults restored."));
    repaint();
}

void MusicEditor::saveUi()
{
    if (loadingUi) return;
    auto t = proc.ui();
    if (gp.loop) barsLoop = (int) barsSlider.getValue(); else barsFull = (int) barsSlider.getValue();
    t.setProperty ("prompt", prompt.getText(), nullptr); t.setProperty ("lyrics", lyrics.getText(), nullptr);
    t.setProperty ("loop", gp.loop, nullptr); t.setProperty ("barsLoop", barsLoop, nullptr); t.setProperty ("barsFull", barsFull, nullptr);
    t.setProperty ("sig", sigBox.getSelectedId(), nullptr); t.setProperty ("key", keyBox.getSelectedId(), nullptr); t.setProperty ("vocals", vocalsToggle.getToggleState(), nullptr);
    t.setProperty ("steps", gp.steps, nullptr); t.setProperty ("takes", gp.takes, nullptr); t.setProperty ("lmTemp", gp.lmTemp, nullptr); t.setProperty ("topP", gp.topP, nullptr);
    t.setProperty ("topK", gp.topK, nullptr); t.setProperty ("lmRep", gp.lmRep, nullptr); t.setProperty ("shift", gp.shift, nullptr); t.setProperty ("temperature", gp.temperature, nullptr);
    t.setProperty ("crossfade", gp.crossfadeMs, nullptr); t.setProperty ("sampler", gp.sampler, nullptr); t.setProperty ("language", gp.language, nullptr);
    t.setProperty ("tempoLock", gp.tempoLock, nullptr); t.setProperty ("negative", gp.negative, nullptr); t.setProperty ("seed", gp.seed, nullptr);
}

void MusicEditor::setDemoState (const juce::String& text, std::shared_ptr<Clip> clip)
{
    prompt.setText (text, false);
    if (clip) { proc.genTakes = { clip }; proc.setClip (clip); stage.setClip (clip); }
    updateEnabled();
}

void MusicEditor::timerCallback()
{
    ++tick;
    if (dirty && tick % 15 == 0) { dirty = false; saveUi(); }
    if (tick % 60 == 0) proc.purgeRetired();
    if (proc.installer && proc.installer->state().done)
    {
        const auto st = proc.installer->state();
        if (! st.failed)
        {
            if (pendingModel.isNotEmpty() && (settings.activeModel().isEmpty() || ! isModelInstalled (settings, *findModel (settings.activeModel())))) settings.setActiveModel (pendingModel);
            pendingModel = {};
            if (tick % 2 == 0) { proc.installer.reset(); updateEnabled(); repaint(); }
        }
    }
    if (tick == 8 && ! forcedLanguage().isNotEmpty())
    {
        const auto* s = findModel (settings.activeModel());
        if (s == nullptr || ! isModelInstalled (settings, *s) || ! isWorkerInstalled (settings)) openOverlay (2);   // first run: offer the models
    }
    if (proc.stemJob != nullptr)
    {
        const auto st = proc.stemJob->state();
        if (st.done)
        {
            if (st.failed) { info = L ("Error al separar stems: ", "Stem separation failed: ") + st.error.replaceCharacters ("\r\n", "  ").substring (0, 140); lastFailed = false; }
            else { proc.stems = st.stems; toast (L ("Stems listos: arrastra cada pista a tu DAW.", "Stems ready: drag each track into your DAW.")); }
            proc.stemJob.reset();
        }
    }
    {
        const bool mine = proc.stemsOf != nullptr && proc.stemsOf == proc.getClip();
        for (auto& c : stemChips)
        {
            juce::File f;
            if (mine) for (auto& pr : proc.stems) if (pr.first == c.name) f = pr.second;
            if (c.file != f) { c.file = f; c.repaint(); }
        }
    }
    if (tick % 6 == 0) { updateEnabled(); }
    if (tick % 10 == 0 && overlay == nullptr && juce::Component::getCurrentlyFocusedComponent() == nullptr && isShowing()) grabKeyboardFocus();
    if (tick % 3 == 0 || generating) root.repaint (cardInfo.getUnion (cardTransport)); // info + meter
    if (toastUntil > 0.0 && juce::Time::getMillisecondCounterHiRes() * 0.001 > toastUntil) { toastUntil = 0.0; toastText = {}; toastLabel.setVisible (false); }
}

void MusicEditor::paintHeader (juce::Graphics& g)
{
    // mark: seven symmetric bars = a waveform (the middle one is the loudest); gradient coral -> violet -> cyan
    const float x0 = 18.0f, base = 56.0f, pitch = 9.0f;
    const float hs[7] = { 12.0f, 22.0f, 34.0f, 44.0f, 34.0f, 22.0f, 12.0f };
    const double t = nowSeconds();
    for (int i = 0; i < 7; ++i)
    {
        const float pulse = 1.0f + 0.10f * (float) std::sin (t * 2.0 + i * 0.8) * (generating ? 1.6f : 0.6f);
        const float u = (float) i / 6.0f;
        const juce::Colour c = u < 0.5f ? col::accent.interpolatedWith (col::accent2, u * 2.0f) : col::accent2.interpolatedWith (col::accent3, (u - 0.5f) * 2.0f);
        const float h = hs[i] * pulse, y = base - 24.0f - h * 0.5f;
        g.setColour (c.withAlpha (0.22f)); g.fillRoundedRectangle (x0 + i * pitch - 2, y - 2, 10.0f, h + 4, 4.0f);
        g.setColour (c); g.fillRoundedRectangle (x0 + i * pitch, y, 6.0f, h, 3.0f);
    }
    juce::ColourGradient grad (juce::Colours::white, 92.0f, 0.0f, col::accent, 260.0f, 0.0f, false);
    g.setGradientFill (grad);
    g.setFont (techFont (30.0f));
    g.drawText ("MUSIC", 92, 10, 200, 40, juce::Justification::centredLeft);
    const int nameW = juce::GlyphArrangement::getStringWidthInt (techFont (30.0f), "MUSIC");
    g.setColour (logoHover ? col::accent : col::textDim); g.setFont (font (13.0f, logoHover));
    g.drawText ("by DSK", 92 + nameW + 4, 22, 70, 24, juce::Justification::centredLeft);
    g.setColour (col::textDim.withAlpha (0.8f)); g.setFont (font (11.5f));
    g.drawText (L ("generador de musica con IA, local", "local AI music generator"), 92, 44, 360, 16, juce::Justification::centredLeft);
}

void MusicEditor::paintCards (juce::Graphics& g)
{
    for (auto r : { cardPrompt, cardTiming, cardVoice, cardTransport, cardInfo, cardStems }) drawPanel (g, r.toFloat(), 8.0f);
    auto head = [&g] (const juce::String& t, juce::Rectangle<int> r) { g.setColour (col::accent); g.setFont (techFont (12.5f)); g.drawText (t, r.getX() + 16, r.getY() + 8, 300, 20, juce::Justification::centredLeft); };
    head ("PROMPT", cardPrompt); head (L ("FORMA Y TIEMPO", "SHAPE AND TIMING"), cardTiming); head (L ("VOZ (OPCIONAL)", "VOICE (OPTIONAL)"), cardVoice);
    head (L ("REPRODUCCION", "PLAYBACK"), cardTransport);
    head ("STEMS", cardStems); head (L ("ESTADO", "STATUS"), cardInfo);
    g.setColour (col::textDim); g.setFont (font (11.5f));
    g.drawText (L ("Consejo: describe estilo, ambiente e instrumentos; en ingles funciona mejor.", "Tip: describe style, mood and instruments; English works best."), 32, 270, 424, 20, juce::Justification::centredLeft);
    g.setColour (col::text); g.setFont (font (12.5f));
    g.drawText (L ("Compases", "Bars"), 32, 380, 80, 28, juce::Justification::centredLeft);
    g.drawText (L ("Compas", "Time sig."), 284, 380, 74, 28, juce::Justification::centredLeft);
    g.drawText (layerMode ? L ("Pista", "Track") : L ("Tonalidad", "Key"), 32, 416, 80, 28, juce::Justification::centredLeft);
    g.drawText ("Tempo", 32, 452, 80, 28, juce::Justification::centredLeft);
    int num, den; effectiveSig (num, den);
    const double bpm = effectiveBpm();
    const double secs = dsp::secondsForBars ((int) barsSlider.getValue(), bpm, num, den);
    const bool hostLive = ! proc.isStandalone() && proc.hostHasTransport.load() && syncToggle.getToggleState();
    g.setColour (col::textDim); g.setFont (font (12.0f));
    g.drawText ((hostLive ? L ("Sincronizado con el DAW: ", "Synced to the DAW: ") : L ("Tempo manual: ", "Manual tempo: ")) + juce::String (bpm, 1) + " BPM, " + juce::String (num) + "/" + juce::String (den)
                + "   -   " + L ("duracion ", "length ") + juce::String ((int) secs / 60) + ":" + juce::String ((int) secs % 60).paddedLeft ('0', 2) + (gp.loop ? "  (loop)" : ""),
                32, 484, 424, 20, juce::Justification::centredLeft);
    g.setFont (font (11.0f)); g.setColour (col::textDim);
    g.drawText (L ("Inicio (compases)", "Start (bars)"), 820, 442, 150, 16, juce::Justification::centredLeft);
    g.drawText (L ("Salida", "Output"), 990, 442, 150, 16, juce::Justification::centredLeft);
    {
        g.setFont (font (11.0f));
        g.drawText (proc.hostIsPlaying.load() ? L ("Sonando", "Playing") : L ("Espacio = play/pausa", "Space = play/pause"), 700, 496, 200, 14, juce::Justification::centredLeft);
    }
    // meter
    const float pk = juce::jlimit (0.0f, 1.0f, proc.peak.load() * 1.0f);
    g.setColour (col::bgDeep); g.fillRoundedRectangle (990.0f, 489.0f, 160.0f, 4.0f, 2.0f);
    g.setColour (pk > 0.9f ? col::danger : col::accent3); g.fillRoundedRectangle (990.0f, 489.0f, 160.0f * pk, 4.0f, 2.0f);

    const auto* spec = findModel (settings.activeModel());
    if (spec != nullptr && ! spec->vocals)
    {
        g.setColour (col::accent); g.setFont (font (11.5f));
        g.drawText (L ("No disponible con este modelo: elige ACE-Step 1.5 en MODELO", "Not available with this model: choose ACE-Step 1.5 under MODEL"), 120, 530, 340, 18, juce::Justification::centredRight);
    }
    g.setColour (col::text); g.setFont (font (12.5f));
    juce::String line1;
    if (spec == nullptr || ! isModelInstalled (settings, *spec)) line1 = L ("Aun no hay ningun modelo instalado: pulsa DESCARGAR UN MODELO.", "No model installed yet: press DOWNLOAD A MODEL.");
    else line1 = juce::String::fromUTF8 (settings.english() ? spec->nameEn : spec->nameEs) + (isWorkerInstalled (settings) ? "" : "  -  " + L ("falta el motor", "engine missing"));
    g.drawFittedText (line1, cardInfo.getX() + 16, cardInfo.getY() + 30, cardInfo.getWidth() - 32, 20, juce::Justification::centredLeft, 1);
    if (proc.stemJob != nullptr && ! proc.stemJob->state().done) { g.setColour (col::accent); g.drawFittedText (proc.stemJob->state().phase + "  " + juce::String (juce::roundToInt (proc.stemJob->state().progress * 100.0f)) + " %", cardInfo.getX() + 16, cardInfo.getY() + 70, cardInfo.getWidth() - 32, 18, juce::Justification::centredLeft, 1); }
    g.setColour (col::textDim); g.setFont (font (12.0f));
    g.drawFittedText (info.isEmpty() ? L ("Todo se genera en tu equipo: sin nube, sin suscripcion.", "Everything is generated on your computer: no cloud, no subscription.") : info,
                      cardInfo.getX() + 16, cardInfo.getY() + 52, cardInfo.getWidth() - 32, 34, juce::Justification::topLeft, 2);
}

void MusicEditor::paint (juce::Graphics& g) { g.fillAll (col::bg); }   // same colour as the panel: the margins of a maximised window look seamless

// Standalone: JUCE's window only shows minimise + close; add the maximise button and open at a size that fits the screen.
void MusicEditor::parentHierarchyChanged()
{
    if (! proc.isStandalone()) return;
    if (auto* w = findParentComponentOfClass<juce::DocumentWindow>())
    {
        w->setTitleBarButtonsRequired (juce::DocumentWindow::allButtons, false);
        w->setBackgroundColour (col::bg);
        if (! sizedInWindow)
        {
            sizedInWindow = true;
            float sc = 1.0f;
            if (auto* d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
                sc = juce::jmin (1.0f, (float) (d->userArea.getWidth() - 40) / kDesignW, (float) (d->userArea.getHeight() - 90) / kDesignH);
            juce::Component::SafePointer<MusicEditor> sp (this);
            juce::MessageManager::callAsync ([sp, sc]
            {
                if (sp == nullptr) return;
                sp->setSize ((int) (kDesignW * sc), (int) (kDesignH * sc));
                if (auto* win = sp->findParentComponentOfClass<juce::DocumentWindow>()) win->centreWithSize (win->getWidth(), win->getHeight());
            });
        }
    }
}

// Space = play/pause of the clip preview, unless a text field has the keyboard (then it types a space).
bool MusicEditor::keyPressed (const juce::KeyPress& k)
{
    if (k == juce::KeyPress::spaceKey && overlay == nullptr)
    {
        if (auto* f = juce::Component::getCurrentlyFocusedComponent())
            if (dynamic_cast<juce::TextEditor*> (f) != nullptr || f->findParentComponentOfClass<juce::TextEditor>() != nullptr) return false;
        playBtn.triggerClick();
        return true;
    }
    return false;
}
