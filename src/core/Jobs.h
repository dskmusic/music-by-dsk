#pragma once
#include "Catalog.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include <mutex>

namespace gx
{
// ---- Download + verify + unpack (worker, then optionally a model). Uses the system curl for resume support. ----
class Installer : public juce::Thread
{
public:
    struct State { juce::String phase; double progress = 0.0; bool done = false, failed = false; juce::String error; };

    Installer (Settings& s, const juce::String& modelId) : juce::Thread ("MBD installer"), settings (s), model (modelId) {}
    ~Installer() override { signalThreadShouldExit(); stopThread (8000); }
    State state() const { std::lock_guard<std::mutex> l (m); return st; }
    void run() override;

private:
    struct Item { juce::String label, url, sha; juce::int64 size; juce::File dest; bool unpack; };
    void set (const State&);
    bool fetch (const Item&, double base, double span);
    Settings& settings;
    juce::String model;
    mutable std::mutex m;
    State st;
};

// ---- One generation request ----
struct GenParams
{
    juce::String modelId, prompt, lyrics, negative, key, language = "en", sampler = "euler", backend = "auto";
    bool vocals = false, loop = true, tempoLock = true;
    int bars = 4, num = 4, den = 4, seed = -1, steps = 8, topK = 0, takes = 1;
    double bpm = 120.0, guidance = 1.0, lmTemp = 0.85, topP = 0.9, lmRep = 1.0, shift = 1.0, temperature = 1.0, crossfadeMs = 60.0;
};

struct GenResult
{
    bool ok = false, cancelled = false;
    juce::String error, backendUsed;
    juce::AudioBuffer<float> raw;     // as rendered by the worker
    juce::AudioBuffer<float> fitted;  // raw fitted to the DAW grid (exact bars)
    double detectedBpm = 0.0, stretch = 1.0;
    double sampleRate = 48000.0, seconds = 0.0;
    int seed = 0;
};

// Runs audio.cpp's CLI, tails its --log for progress and falls back from GPU to CPU on out-of-memory.
class Generator : public juce::Thread
{
public:
    Generator (Settings& s, const GenParams& p) : juce::Thread ("MBD generator"), settings (s), params (p) {}
    ~Generator() override { cancel(); stopThread (8000); }   // kills the engine process too
    void run() override;
    void cancel();   // thread-safe: also kills the engine process, because a silent engine blocks the reader
    float progress() const;
    juce::String phase() const;
    const GenResult& result() const { return res; }
    std::function<void()> onFinished;     // called on the message thread

    static juce::StringArray buildArgs (const ModelSpec&, const GenParams&, const juce::File& modelPath, const juce::String& backend, double seconds, int seed, const juce::File& out);
    static double requestedSeconds (const ModelSpec&, const GenParams&);

private:
    bool runOnce (const juce::String& backend, int seed, GenResult&, bool& oom);
    Settings& settings;
    GenParams params;
    GenResult res;
    mutable std::mutex m;
    juce::String phaseText;
    float floor_ = 0.0f, ceil_ = 0.05f;
    double phaseStart = 0.0, estTotal = 60.0;
    bool hasMarkers = false, phaseFixed = false;
    juce::ChildProcess* active = nullptr;
};
}
