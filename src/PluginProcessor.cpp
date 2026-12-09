#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace gx;

juce::AudioProcessorValueTreeState::ParameterLayout MusicProcessor::layout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { ids::gain, 1 }, "Output", NormalisableRange<float> (-24.0f, 12.0f, 0.1f), 0.0f));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { ids::bpm, 1 }, "Tempo (standalone / no sync)", NormalisableRange<float> (40.0f, 240.0f, 0.1f), 120.0f));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { ids::sync, 1 }, "Sync to host", true));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { ids::loop, 1 }, "Loop playback", true));
    l.add (std::make_unique<AudioParameterInt> (ParameterID { ids::offset, 1 }, "Start (bars)", 0, 256, 0));
    return l;
}

static juce::MemoryBlock encodeFlac (const juce::AudioBuffer<float>& b, double sr);

MusicProcessor::MusicProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "Music", layout())
{
    apvts.state.getOrCreateChildWithName ("ui", nullptr);
    loadLastClip();   // a project state restored later replaces this
}

bool MusicProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

juce::ValueTree MusicProcessor::ui() { return apvts.state.getOrCreateChildWithName ("ui", nullptr); }

void MusicProcessor::prepareToPlay (double sr, int)
{
    const bool changed = std::abs (sr - hostSr) > 0.5;
    hostSr = sr;
    gainSm.reset (sr, 0.03);
    gainSm.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (apvts.getRawParameterValue (ids::gain)->load()));
    env = 0.0;
    if (changed || uiClip != nullptr) pushPlayClip();
}

void MusicProcessor::pushPlayClip()
{
    std::shared_ptr<PlayClip> pc;
    if (uiClip != nullptr)
    {
        pc = std::make_shared<PlayClip>();
        pc->audio = dsp::resample (uiClip->audio, uiClip->sampleRate, hostSr);
        pc->bpm = uiClip->bpm; pc->lengthBeats = uiClip->lengthBeats(); pc->loop = uiClip->loop;
    }
    {
        juce::SpinLock::ScopedLockType l (lock);
        if (pending != nullptr) retired.push_back (pending);
        if (playing != nullptr) retired.push_back (playing);   // keep a message-thread reference: the audio thread must never free memory
        pending = pc;
        hasPending = true;
    }
}

void MusicProcessor::setClip (std::shared_ptr<gx::Clip> c, bool persist)
{
    standalonePlaying = false; rewindRequest = true;   // generating or switching takes: back to the start, stopped
    uiClip = std::move (c);
    pushPlayClip();
    if (persist) persistClip (uiClip);
}

// The last clip is also kept in the app-data folder (FLAC + a small JSON), so it comes back when the plugin or the Standalone is
// opened again, with or without a saved DAW project.
void MusicProcessor::persistClip (const std::shared_ptr<gx::Clip>& c)
{
    if (c == nullptr) return;
    const auto dir = settings.dataDir();
    juce::Thread::launch ([c, dir]
    {
        dir.createDirectory();
        const auto mb = encodeFlac (c->audio, c->sampleRate);
        dir.getChildFile ("last-clip.flac").replaceWithData (mb.getData(), mb.getSize());
        auto* o = new juce::DynamicObject();
        o->setProperty ("bpm", c->bpm); o->setProperty ("bars", c->bars); o->setProperty ("num", c->num); o->setProperty ("den", c->den);
        o->setProperty ("loop", c->loop); o->setProperty ("sfx", c->sfx); o->setProperty ("seed", c->seed); o->setProperty ("sr", c->sampleRate);
        o->setProperty ("prompt", c->prompt); o->setProperty ("name", c->name); o->setProperty ("wav", c->file.getFullPathName());
        dir.getChildFile ("last-clip.json").replaceWithText (juce::JSON::toString (juce::var (o)));
    });
}

void MusicProcessor::loadLastClip()
{
    const auto dir = settings.dataDir();
    const auto json = dir.getChildFile ("last-clip.json"), flac = dir.getChildFile ("last-clip.flac");
    if (! json.existsAsFile() || ! flac.existsAsFile()) return;
    const auto v = juce::JSON::parse (json);
    if (! v.isObject()) return;
    juce::FlacAudioFormat f;
    auto in = std::make_unique<juce::FileInputStream> (flac);
    if (! in->openedOk()) return;
    std::unique_ptr<juce::AudioFormatReader> rd (f.createReaderFor (in.release(), true));
    if (rd == nullptr || rd->lengthInSamples < 16) return;
    auto clip = std::make_shared<gx::Clip>();
    clip->audio.setSize ((int) rd->numChannels, (int) rd->lengthInSamples);
    rd->read (&clip->audio, 0, (int) rd->lengthInSamples, 0, true, true);
    clip->sampleRate = rd->sampleRate;
    clip->bpm = v["bpm"]; clip->bars = v["bars"]; clip->num = v["num"]; clip->den = v["den"]; clip->loop = v["loop"]; clip->sfx = (bool) v["sfx"]; clip->seed = v["seed"];
    clip->prompt = v["prompt"].toString(); clip->name = v["name"].toString();
    const juce::File wav (v["wav"].toString());
    if (wav.existsAsFile()) clip->file = wav;   // keeps the drag-to-DAW source if it is still there
    setClip (clip, false);
}

void MusicProcessor::purgeRetired()
{
    juce::SpinLock::ScopedLockType l (lock);
    retired.erase (std::remove_if (retired.begin(), retired.end(), [] (auto& p) { return p.use_count() <= 1; }), retired.end());
}

void MusicProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals nd;
    const int n = buffer.getNumSamples();
    buffer.clear();

    if (hasPending.load())
    {
        juce::SpinLock::ScopedTryLockType l (lock);
        if (l.isLocked()) { playing = pending; hasPending = false; }
    }

    double bpm = apvts.getRawParameterValue (ids::bpm)->load();
    const bool sync = apvts.getRawParameterValue (ids::sync)->load() > 0.5f;
    const bool loopParam = apvts.getRawParameterValue (ids::loop)->load() > 0.5f;
    const double offsetBars = apvts.getRawParameterValue (ids::offset)->load();
    gainSm.setTargetValue (juce::Decibels::decibelsToGain (apvts.getRawParameterValue (ids::gain)->load()));

    bool havePos = false, isPlaying = false;
    double ppq = 0.0; int num = 4, den = 4;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
            if (auto p = pos->getPpqPosition())
            {
                havePos = true; ppq = *p; isPlaying = pos->getIsPlaying();
                if (sync) if (auto b = pos->getBpm()) bpm = *b;
                if (auto ts = pos->getTimeSignature()) { num = ts->numerator; den = ts->denominator; }
            }
    hostHasTransport = havePos;
    if (rewindRequest.exchange (false)) internalBeat = 0.0;
    const double seek = seekBeat.exchange (-1.0);
    if (seek >= 0.0) { internalBeat = seek; standalonePlaying = true; }
    if (havePos && isPlaying) standalonePlaying = false;                 // the host's transport wins while it plays
    const bool useInternal = ! havePos || (! isPlaying && standalonePlaying.load());
    if (useInternal)
    {
        isPlaying = standalonePlaying.load();
        ppq = internalBeat;
    }
    hostBpm = bpm; hostNumerator = num; hostDenominator = den; hostIsPlaying = isPlaying;

    const double beatPerSample = bpm / (60.0 * hostSr);
    const double coef = 1.0 - std::exp (-1.0 / (0.004 * hostSr));
    double beat = isPlaying ? ppq : lastBeat;
    if (isPlaying && ! wasPlaying) env = 0.0;
    wasPlaying = isPlaying;

    auto pc = playing;                       // local copy (message thread keeps another reference)
    float pk = 0.0f;
    bool endHit = false;
    if (pc != nullptr && pc->audio.getNumSamples() > 8 && (isPlaying || env > 1e-4))
    {
        const int len = pc->audio.getNumSamples(), nch = pc->audio.getNumChannels();
        const double offBeats = offsetBars * (double) num * 4.0 / (double) den;
        const double beatsToSamples = 60.0 / pc->bpm * hostSr;
        const bool doLoop = pc->loop && loopParam;
        const float* l0 = pc->audio.getReadPointer (0);
        const float* l1 = pc->audio.getReadPointer (nch > 1 ? 1 : 0);
        float* o0 = buffer.getWritePointer (0);
        float* o1 = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : nullptr;
        for (int i = 0; i < n; ++i)
        {
            env += ((isPlaying ? 1.0 : 0.0) - env) * coef;
            double rel = beat - offBeats;
            float a = 0.0f, b = 0.0f;
            if (rel >= 0.0)
            {
                if (doLoop) rel = std::fmod (rel, pc->lengthBeats);
                const double sp = rel * beatsToSamples;
                if (sp < (double) len - 1.0)
                {
                    const int i0 = (int) sp; const float fr = (float) (sp - i0);
                    a = l0[i0] + (l0[i0 + 1] - l0[i0]) * fr;
                    b = l1[i0] + (l1[i0 + 1] - l1[i0]) * fr;
                }
            }
            const float g = gainSm.getNextValue() * (float) env;
            o0[i] = a * g; if (o1 != nullptr) o1[i] = b * g;
            pk = juce::jmax (pk, std::abs (o0[i]), o1 != nullptr ? std::abs (o1[i]) : 0.0f);
            beat += beatPerSample;
        }
        if (useInternal && isPlaying && ! doLoop && (beat - offBeats) >= pc->lengthBeats) endHit = true;
    }
    else
        beat += n * beatPerSample * (isPlaying ? 1.0 : 0.0);
    if (isPlaying) lastBeat = beat;
    if (useInternal && isPlaying) internalBeat += n * beatPerSample;
    if (endHit) { standalonePlaying = false; rewindRequest = true; }
    playBeat = isPlaying ? ppq : lastBeat;
    const float old = peak.load();
    peak = juce::jmax (pk, old * 0.92f);
}

// ---- state: parameters + UI values + the clip (as 24-bit FLAC, so a saved project keeps what was generated) ----
static juce::MemoryBlock encodeFlac (const juce::AudioBuffer<float>& b, double sr)
{
    juce::MemoryBlock mb;
    juce::FlacAudioFormat f;
    {
        std::unique_ptr<juce::OutputStream> os = std::make_unique<juce::MemoryOutputStream> (mb, false);
        auto w = f.createWriterFor (os, juce::AudioFormatWriterOptions {}.withSampleRate (sr).withNumChannels (b.getNumChannels()).withBitsPerSample (24));
        if (w != nullptr) w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
    }
    return mb;
}

void MusicProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    state.removeChild (state.getChildWithName ("clip"), nullptr);
    if (uiClip != nullptr)
    {
        juce::ValueTree c ("clip");
        c.setProperty ("bpm", uiClip->bpm, nullptr).setProperty ("bars", uiClip->bars, nullptr).setProperty ("num", uiClip->num, nullptr)
         .setProperty ("den", uiClip->den, nullptr).setProperty ("loop", uiClip->loop, nullptr).setProperty ("sfx", uiClip->sfx, nullptr).setProperty ("seed", uiClip->seed, nullptr)
         .setProperty ("sr", uiClip->sampleRate, nullptr).setProperty ("prompt", uiClip->prompt, nullptr).setProperty ("name", uiClip->name, nullptr)
         .setProperty ("flac", juce::var (encodeFlac (uiClip->audio, uiClip->sampleRate)), nullptr);
        state.addChild (c, -1, nullptr);
    }
    juce::MemoryOutputStream mos (dest, false);
    state.writeToStream (mos);
}

void MusicProcessor::setStateInformation (const void* data, int size)
{
    auto vt = juce::ValueTree::readFromData (data, (size_t) size);
    if (! vt.isValid() || ! vt.hasType (apvts.state.getType())) return;
    auto c = vt.getChildWithName ("clip");
    vt.removeChild (c, nullptr);
    apvts.replaceState (vt);
    apvts.state.getOrCreateChildWithName ("ui", nullptr);
    if (c.isValid())
        if (auto* mb = c.getProperty ("flac").getBinaryData())
        {
            juce::FlacAudioFormat f;
            std::unique_ptr<juce::AudioFormatReader> rd (f.createReaderFor (new juce::MemoryInputStream (mb->getData(), mb->getSize(), true), true));
            if (rd != nullptr)
            {
                auto clip = std::make_shared<Clip>();
                clip->audio.setSize ((int) rd->numChannels, (int) rd->lengthInSamples);
                rd->read (&clip->audio, 0, (int) rd->lengthInSamples, 0, true, true);
                clip->sampleRate = rd->sampleRate;
                clip->bpm = c.getProperty ("bpm", 120.0); clip->bars = c.getProperty ("bars", 4); clip->num = c.getProperty ("num", 4);
                clip->den = c.getProperty ("den", 4); clip->loop = c.getProperty ("loop", true); clip->sfx = c.getProperty ("sfx", false); clip->seed = c.getProperty ("seed", 0);
                clip->prompt = c.getProperty ("prompt").toString(); clip->name = c.getProperty ("name").toString();
                setClip (clip, false);
            }
        }
}

juce::AudioProcessorEditor* MusicProcessor::createEditor() { return new MusicEditor (*this); }
