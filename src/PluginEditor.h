#pragma once
#include "PluginProcessor.h"
#include "core/Jobs.h"
#include "core/Midi.h"
#include "ui/Theme.h"
#include "ui/Stage.h"
#include "ui/Dialogs.h"

constexpr int kDesignW = 1180, kDesignH = 740;

class MusicEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit MusicEditor (MusicProcessor&);
    ~MusicEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void parentHierarchyChanged() override;
    bool keyPressed (const juce::KeyPress&) override;
    void mouseDown (const juce::MouseEvent&) override;   // also receives every click inside the editor (global listener): leaves a text box when you click elsewhere

    // used by MusicTool screenshots
    void setDemoState (const juce::String& prompt, std::shared_ptr<gx::Clip> clip);
    gx::ui::Stage& getStage() { return stage; }
    // Used only by MusicTool to render the demo video / trailer from the real editor
    struct DemoState
    {
        juce::String prompt, lyricsText, phase, toastText;
        int mode = 1, bars = 4, overlay = 0;           // mode: 0 full, 1 loop, 2 layer, 3 sample, 4 sfx
        double bpm = 100.0, playBeat = 0.0;
        float progress = 0.0f;
        bool busy = false, playing = false, voice = false;
        juce::File stemsDir;
    };
    void setDemo (const DemoState&, std::shared_ptr<gx::Clip>);
    void openOverlay (int which);   // 1 guide, 2 models, 3 settings, 4 advanced, 5 my prompts, 6 help, 7 my lyrics

private:
    struct LinkArea : public juce::Component, public juce::SettableTooltipClient
    {
        std::function<void (bool)> onHover;
        LinkArea() { setMouseCursor (juce::MouseCursor::PointingHandCursor); setTooltip ("www.dskmusic.com"); }
        void mouseUp (const juce::MouseEvent& e) override { if (contains (e.getPosition())) juce::URL ("https://www.dskmusic.com").launchInDefaultBrowser(); }
        void mouseEnter (const juce::MouseEvent&) override { if (onHover) onHover (true); }
        void mouseExit (const juce::MouseEvent&) override { if (onHover) onHover (false); }
    };
    struct StemChip : public juce::Component
    {
        juce::String name; juce::File file; juce::Colour colour; bool dragging = false;
        void paint (juce::Graphics& g) override
        {
            const auto r = getLocalBounds().toFloat().reduced (1.0f);
            g.setColour (file.existsAsFile() ? colour.withAlpha (0.22f) : gx::ui::col::panelLo); g.fillRoundedRectangle (r, 6.0f);
            g.setColour (file.existsAsFile() ? colour : gx::ui::col::textDim.withAlpha (0.5f)); g.drawRoundedRectangle (r, 6.0f, 1.2f);
            g.setColour (file.existsAsFile() ? gx::ui::col::text : gx::ui::col::textDim); g.setFont (gx::ui::font (11.5f, true));
            g.drawText (name.toUpperCase(), getLocalBounds(), juce::Justification::centred);
        }
        void mouseDrag (const juce::MouseEvent& e) override
        {
            if (! file.existsAsFile() || dragging || e.getDistanceFromDragStart() < 6) return;
            dragging = true;
            juce::DragAndDropContainer::performExternalDragDropOfFiles ({ file.getFullPathName() }, false, this, [this] { dragging = false; });
        }
        void mouseUp (const juce::MouseEvent&) override { dragging = false; }
    };
    struct Root : public juce::Component { std::function<void (juce::Graphics&)> painter; void paint (juce::Graphics& g) override { if (painter) painter (g); } };
    void timerCallback() override;
    void applyLanguage();
    void layout();
    void loadUi();
    void resetToDefaults();
    void saveUi();
    void startGenerate();
    void startTake();
    void onTakeDone();
    void finishBatch();
    void toast (const juce::String&);
    void showOverlay (std::unique_ptr<juce::Component>);
    void closeOverlay();
    void startInstall (const juce::String& id);
    void useModel (const juce::String& id);
    void updateEnabled();
    void setMode (bool loop);
void setSfxMode (bool on);   // SFX mode: the bars slider becomes seconds
    const gx::ModelSpec* sampleModel() const;   // first installed model that makes samples/loops well (Stable Audio 3)
    double effectiveBpm() const;
    void effectiveSig (int& num, int& den) const;
    juce::File clipFileFor (const gx::GenParams&, int seed) const;

    void paintHeader (juce::Graphics&);
    void paintCards (juce::Graphics&);

    MusicProcessor& proc;
    gx::Settings& settings;
    gx::ui::LookAndFeel lnf;
    Root root;
    gx::ui::Stage stage;
    gx::GenParams gp;

    // header
    juce::TextButton modelBtn, helpBtn, settingsBtn;
    // prompt card
    juce::TextEditor prompt, lyrics;
    juce::TextButton guideBtn, surpriseBtn, advBtn, promptsBtn, lyricsBtn, sampleBtn, fullBtn, loopBtn, layerBtn, sfxBtn;
    // timing card
    juce::Slider barsSlider, bpmSlider, gainSlider, offsetSlider;
    juce::ComboBox sigBox, keyBox, trackBox;
    juce::ToggleButton syncToggle, loopToggle, vocalsToggle, sfxLoopToggle;
    juce::TextButton generateBtn, logBtn, playBtn, stopBtn, rewindBtn, folderBtn, stemsBtn;
    std::array<juce::TextButton, 4> takeBtns;
    std::array<StemChip, 7> stemChips;   // 6 stems + the MIDI file
    juce::Rectangle<int> cardStems;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> bpmAtt, gainAtt, offsetAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> syncAtt, loopAtt;

    std::unique_ptr<juce::Component> overlay;
    int tick = 0, barsLoop = 4, barsFull = 32, sfxSecs = 4;
    double genStart = 0.0;
    juce::String pendingModel;
    int demoOverlay = 0;
    bool demoBusy = false;
    bool lastFailed = false, layerMode = false, sampleMode = false, sfxMode = false;
    bool generating = false, dirty = false, loadingUi = false;
    LinkArea logoLink;
    bool logoHover = false;
    juce::Label toastLabel;
    bool sizedInWindow = false;
    juce::String info, toastText;
    double toastUntil = 0.0;
    juce::ComponentBoundsConstrainer constrainer;
    std::unique_ptr<juce::TooltipWindow> tooltips;
    juce::Rectangle<int> cardPrompt, cardTiming, cardVoice, cardTransport, cardInfo;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MusicEditor)
};
