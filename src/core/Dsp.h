#pragma once
#include <juce_audio_basics/juce_audio_basics.h>

// Timing maths + the "fit to the DAW grid" post-process (tempo detection, WSOLA time-stretch, bar trim, loop crossfade).
namespace gx::dsp
{
inline double beatsPerBar (int num, int den) { return num * 4.0 / den; }
inline double barSeconds (double bpm, int num, int den) { return beatsPerBar (num, den) * 60.0 / bpm; }
inline double secondsForBars (int bars, double bpm, int num, int den) { return bars * barSeconds (bpm, num, den); }

// Tempo from an onset-envelope autocorrelation searched only inside [lo, hi] BPM. Returns 0 when the music has no
// clear pulse (ambient pads...). `confidence` (peak / mean score) is ~1 for noise and > 1.6 for a clear beat.
double detectBpm (const juce::AudioBuffer<float>& audio, double sampleRate, double lo, double hi, double* confidence = nullptr);

// WSOLA time-stretch, pitch preserved. ratio = outputLength / inputLength (>1 = slower).
juce::AudioBuffer<float> timeStretch (const juce::AudioBuffer<float>& in, double sampleRate, double ratio);

juce::AudioBuffer<float> resample (const juce::AudioBuffer<float>& in, double srIn, double srOut);

struct FitOptions
{
    double targetBpm = 120.0;
    int num = 4, den = 4;
    int bars = 4;
    bool loop = true;           // loop: wrap the tail into the head so the clip repeats seamlessly
    bool tempoLock = true;      // detect the real tempo and stretch it onto the grid
    double crossfadeMs = 60.0;
};

struct FitResult
{
    juce::AudioBuffer<float> audio;   // exactly `bars` bars long
    double detectedBpm = 0.0;         // 0 = not detected / not used
    double stretchRatio = 1.0;
};

// Seconds the worker must render so that fitToGrid has the material it needs (bars + room for the loop crossfade).
double requestSeconds (const FitOptions&);

FitResult fitToGrid (const juce::AudioBuffer<float>& raw, double sampleRate, const FitOptions&);
}
