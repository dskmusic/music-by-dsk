#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include "core/Catalog.h"
#include "core/Dsp.h"
#include "core/Jobs.h"

namespace gx
{
// A generated clip, already fitted to a whole number of bars at `bpm`.
struct Clip
{
    juce::AudioBuffer<float> audio;     // at `sampleRate`
    double sampleRate = 48000.0, bpm = 120.0;
    int bars = 4, num = 4, den = 4, seed = 0;
    bool loop = true;
    bool sfx = false;                                       // SFX clip: its length is the audio length, not a whole number of bars
    juce::String prompt, name;
    juce::File file;                    // WAV on disk (drag & drop source)
    double lengthBeats() const { return sfx && sampleRate > 0.0 ? (double) audio.getNumSamples() / sampleRate * bpm / 60.0 : bars * dsp::beatsPerBar (num, den); }
};

namespace ids { inline const juce::String gain = "gain", bpm = "bpm", sync = "sync", loop = "loop", offset = "offset"; }
}

class MusicProcessor : public juce::AudioProcessor
{
public:
    MusicProcessor();
    ~MusicProcessor() override = default;

    void prepareToPlay (double sampleRate, int blockSize) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Music by DSK"; }
    bool acceptsMidi() const override { return true; }   // required by AU instruments; the events are ignored
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // ---- message-thread API ----
    void setClip (std::shared_ptr<gx::Clip>, bool persist = true);   // persist: also remembered for the next time the plugin or app opens
    std::shared_ptr<gx::Clip> getClip() const { return uiClip; }
    void purgeRetired();
    juce::ValueTree ui();                       // free-form editor state (prompt, parameters...), saved with the project
    bool isStandalone() const { return wrapperType == wrapperType_Standalone; }

    gx::Settings settings;
    juce::AudioProcessorValueTreeState apvts;

    // ---- shared with the audio thread ----
    std::atomic<bool> standalonePlaying { false };
    std::atomic<bool> rewindRequest { false };
    std::atomic<double> seekBeat { -1.0 };   // >= 0: jump the preview transport here (in quarter notes) and play
    std::atomic<double> hostBpm { 0.0 }, playBeat { 0.0 }, hostNumerator { 4.0 }, hostDenominator { 4.0 };
    std::atomic<bool> hostHasTransport { false }, hostIsPlaying { false };
    std::atomic<float> peak { 0.0f };
    double currentSampleRate() const { return hostSr; }

    // Long jobs live here, not in the editor: closing the plugin window must not lose a generation or a download.
    gx::GenParams genParams;
    int genTakeIdx = 0;
    std::vector<std::shared_ptr<gx::Clip>> genTakes;
    std::vector<std::pair<juce::String, juce::File>> stems;   // result of the last separation
    std::shared_ptr<gx::Clip> stemsOf;
    std::unique_ptr<gx::Installer> installer;
    std::unique_ptr<gx::StemJob> stemJob;
    std::unique_ptr<gx::Generator> generator;   // declared last: destroyed (and the engine killed) before everything it references

private:
    struct PlayClip { juce::AudioBuffer<float> audio; double bpm = 120.0, lengthBeats = 16.0; bool loop = true; };
    void pushPlayClip();
    void persistClip (const std::shared_ptr<gx::Clip>&);
    void loadLastClip();
    static juce::AudioProcessorValueTreeState::ParameterLayout layout();

    std::shared_ptr<gx::Clip> uiClip;
    std::vector<std::shared_ptr<PlayClip>> retired;
    std::shared_ptr<PlayClip> pending, playing;
    juce::SpinLock lock;
    std::atomic<bool> hasPending { false };
    double hostSr = 44100.0;
    double internalBeat = 0.0, lastBeat = 0.0, env = 0.0;
    bool wasPlaying = false;
    juce::LinearSmoothedValue<float> gainSm;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MusicProcessor)
};
