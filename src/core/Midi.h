#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_audio_formats/juce_audio_formats.h>

// Beta audio-to-MIDI for the separated stems. Deliberately simple and honest: a monophonic pitch tracker for the bass and a
// 3-band onset classifier for the drums, both quantised to a 1/16 grid. Not a general transcriber.
namespace gx::midi
{
struct Note { double startBeat = 0.0, lenBeat = 0.25; int note = 36, vel = 90; };

std::vector<Note> bassLine (const juce::AudioBuffer<float>& stem, double sampleRate, double bpm);
std::vector<Note> drumHits (const juce::AudioBuffer<float>& stem, double sampleRate, double bpm);
std::vector<Note> chords (const juce::AudioBuffer<float>& harmonicMix, double sampleRate, double bpm);   // major/minor triads, one decision per beat
bool writeFile (const juce::File&, const std::vector<Note>& bass, const std::vector<Note>& chords, const std::vector<Note>& drums, double bpm, int num, int den);
// stems folder (bass.wav, drums.wav, other/piano/guitar.wav) -> one .mid with Bass, Chords and Drums tracks
bool midiFromStems (const juce::File& stemsDir, double bpm, int num, int den, const juce::File& out, juce::String* summary = nullptr);
}
