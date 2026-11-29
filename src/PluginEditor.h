#pragma once
#include "PluginProcessor.h"
#include "core/Jobs.h"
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

    // used by MusicTool screenshots
    void setDemoState (const juce::String& prompt, std::shared_ptr<gx::Clip> clip);
    gx::ui::Stage& getStage() { return stage; }
    void openOverlay (int which);   // 1 guide, 2 models, 3 settings, 4 advanced

private:
    struct Root : public juce::Component { std::function<void (juce::Graphics&)> painter; void paint (juce::Graphics& g) override { if (painter) painter (g); } };
    void timerCallback() override;
    void applyLanguage();
    void layout();
    void loadUi();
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
    juce::TextButton modelBtn, settingsBtn;
    // prompt card
    juce::TextEditor prompt, lyrics;
    juce::TextButton guideBtn, surpriseBtn, advBtn, fullBtn, loopBtn, layerBtn;
    // timing card
    juce::Slider barsSlider, bpmSlider, gainSlider, offsetSlider;
    juce::ComboBox sigBox, keyBox;
    juce::ToggleButton syncToggle, loopToggle, vocalsToggle;
    juce::TextButton generateBtn, logBtn, playBtn, stopBtn, rewindBtn, folderBtn, midiBtn, stemsBtn;
    std::array<juce::TextButton, 4> takeBtns;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> bpmAtt, gainAtt, offsetAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> syncAtt, loopAtt;

    std::unique_ptr<juce::Component> overlay;
    std::unique_ptr<gx::Installer> installer;
    std::unique_ptr<gx::Generator> generator;
    std::vector<std::shared_ptr<gx::Clip>> takes;
    int takeIdx = 0, tick = 0, barsLoop = 4, barsFull = 32;
    double genStart = 0.0;
    juce::String pendingModel;
    bool lastFailed = false;
    bool generating = false, dirty = false, loadingUi = false;
    juce::String info, toastText;
    double toastUntil = 0.0;
    juce::ComponentBoundsConstrainer constrainer;
    std::unique_ptr<juce::TooltipWindow> tooltips;
    juce::Rectangle<int> cardPrompt, cardTiming, cardVoice, cardTransport, cardInfo;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MusicEditor)
};
