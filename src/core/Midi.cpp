#include "Midi.h"
#include "Dsp.h"
#include <cmath>
#include <juce_dsp/juce_dsp.h>

namespace gx::midi
{
static std::vector<float> mono (const juce::AudioBuffer<float>& a)
{
    std::vector<float> m ((size_t) a.getNumSamples(), 0.0f);
    for (int c = 0; c < a.getNumChannels(); ++c)
    {
        const float* p = a.getReadPointer (c);
        for (int i = 0; i < a.getNumSamples(); ++i) m[(size_t) i] += p[i] / (float) a.getNumChannels();
    }
    return m;
}

static double quant (double beats) { return std::round (beats * 4.0) / 4.0; }   // 1/16 note

// YIN on a 4x-decimated copy (about 11 kHz): plenty for a bass (30-300 Hz) and 16x cheaper.
std::vector<Note> bassLine (const juce::AudioBuffer<float>& stem, double sr, double bpm)
{
    std::vector<Note> out;
    const auto x0 = mono (stem);
    const int D = 4, n = (int) x0.size() / D;
    if (n < 4096) return out;
    std::vector<float> x ((size_t) n);
    for (int i = 0; i < n; ++i) { float s = 0; for (int k = 0; k < D; ++k) s += x0[(size_t) (i * D + k)]; x[(size_t) i] = s / D; }   // box low-pass + decimate
    const double fs = sr / D;
    const int W = 1024, hop = 256, tauMin = (int) (fs / 300.0), tauMax = juce::jmin (W - 1, (int) (fs / 30.0));
    std::vector<int> pitch; std::vector<float> level;
    std::vector<float> d ((size_t) tauMax + 2);
    for (int f = 0; (f + 1) * hop + W + tauMax < n; ++f)
    {
        const float* w = &x[(size_t) f * hop];
        double rms = 0; for (int i = 0; i < W; ++i) rms += (double) w[i] * w[i];
        rms = std::sqrt (rms / W);
        int note = -1;
        if (rms > 0.01)
        {
            for (int tau = 1; tau <= tauMax; ++tau) { double s = 0; for (int i = 0; i < W; ++i) { const float df = w[i] - w[i + tau]; s += (double) df * df; } d[(size_t) tau] = (float) s; }
            double run = 0; std::vector<float> cm ((size_t) tauMax + 2, 1.0f);
            for (int tau = 1; tau <= tauMax; ++tau) { run += d[(size_t) tau]; cm[(size_t) tau] = run > 0 ? (float) (d[(size_t) tau] * tau / run) : 1.0f; }
            int best = -1;
            for (int tau = tauMin; tau <= tauMax; ++tau)
                if (cm[(size_t) tau] < 0.18f) { while (tau + 1 <= tauMax && cm[(size_t) tau + 1] < cm[(size_t) tau]) ++tau; best = tau; break; }
            if (best > 0) note = juce::roundToInt (69.0 + 12.0 * std::log2 ((fs / best) / 440.0));
        }
        pitch.push_back (note); level.push_back ((float) rms);
    }
    // median-of-3 then group equal consecutive notes
    for (size_t i = 1; i + 1 < pitch.size(); ++i) { int a = pitch[i - 1], b = pitch[i], c = pitch[i + 1]; if (a == c && b != a) pitch[i] = a; }
    const double secPerBeat = 60.0 / bpm, frameSec = (double) hop * D / sr;
    for (size_t i = 0; i < pitch.size();)
    {
        if (pitch[i] < 0) { ++i; continue; }
        size_t j = i; float peak = 0; while (j < pitch.size() && pitch[j] == pitch[i]) { peak = juce::jmax (peak, level[j]); ++j; }
        const double dur = (double) (j - i) * frameSec;
        if (dur >= 0.07 && pitch[i] >= 20 && pitch[i] <= 72)
        {
            Note nt; nt.note = pitch[i]; nt.startBeat = quant ((double) i * frameSec / secPerBeat);
            nt.lenBeat = juce::jmax (0.25, quant (dur / secPerBeat)); nt.vel = juce::jlimit (50, 120, (int) (50 + peak * 400));
            out.push_back (nt);
        }
        i = j;
    }
    return out;
}

// Drum hits: spectral-energy onsets in 3 bands; the dominant band decides kick / snare / hat.
std::vector<Note> drumHits (const juce::AudioBuffer<float>& stem, double sr, double bpm)
{
    std::vector<Note> out;
    const auto x = mono (stem);
    const int hop = (int) (sr * 0.005), win = (int) (sr * 0.02), frames = ((int) x.size() - win) / hop;
    if (frames < 20) return out;
    // crude 3-band split with one-pole filters: low < ~150 Hz, high > ~4 kHz, mid = rest
    auto lp = [&] (double hz) { return 1.0 - std::exp (-juce::MathConstants<double>::twoPi * hz / sr); };
    const double aL = lp (150.0), aH = lp (4000.0);
    std::vector<float> lo (x.size()), hi (x.size()), mid (x.size());
    double zL = 0, zH = 0;
    for (size_t i = 0; i < x.size(); ++i) { zL += aL * (x[i] - zL); zH += aH * (x[i] - zH); lo[i] = (float) zL; hi[i] = (float) (x[i] - zH); mid[i] = (float) (zH - zL); }
    auto env = [&] (const std::vector<float>& b) { std::vector<float> e ((size_t) frames); for (int f = 0; f < frames; ++f) { double s = 0; for (int i = 0; i < win; ++i) s += (double) b[(size_t) (f * hop + i)] * b[(size_t) (f * hop + i)]; e[(size_t) f] = (float) std::sqrt (s / win); } return e; };
    const auto eL = env (lo), eM = env (mid), eH = env (hi);
    const double secPerBeat = 60.0 / bpm, frameSec = (double) hop / sr;
    auto onsetStrength = [&] (const std::vector<float>& e, int f) { return juce::jmax (0.0f, e[(size_t) f] - e[(size_t) juce::jmax (0, f - 2)]); };
    float mx[3] = { 0, 0, 0 };   // each band is judged against its own loudest hit: hats are far quieter than kicks
    for (int f = 2; f < frames; ++f) { mx[0] = juce::jmax (mx[0], onsetStrength (eL, f)); mx[1] = juce::jmax (mx[1], onsetStrength (eM, f)); mx[2] = juce::jmax (mx[2], onsetStrength (eH, f)); }
    int lastFrame[3] = { -100, -100, -100 };
    for (int f = 3; f + 3 < frames; ++f)
    {
        const float s[3] = { onsetStrength (eL, f), onsetStrength (eM, f), onsetStrength (eH, f) };
        const int gm[3] = { 36, 38, 42 };
        for (int b = 0; b < 3; ++b)
        {
            const auto& e = b == 0 ? eL : b == 1 ? eM : eH;
            const bool peak = mx[b] > 1e-4f && s[b] > 0.25f * mx[b] && s[b] >= onsetStrength (e, f - 1) && s[b] > onsetStrength (e, f + 1);
            if (peak && f - lastFrame[b] > (int) (0.06 / frameSec))
            {
                lastFrame[b] = f;
                Note nt; nt.note = gm[b]; nt.startBeat = quant ((double) f * frameSec / secPerBeat); nt.lenBeat = 0.25; nt.vel = juce::jlimit (55, 120, (int) (55 + 65.0f * s[b] / mx[b]));
                out.push_back (nt);
            }
        }
    }
    return out;
}

// One beat at a time: chroma (pitch-class energy, 110 Hz - 1.8 kHz) matched against the 24 major/minor triads.
std::vector<Note> chords (const juce::AudioBuffer<float>& mix, double sr, double bpm)
{
    std::vector<Note> out;
    const auto x = mono (mix);
    constexpr int order = 13, N = 1 << order;
    const double beatSamples = 60.0 / bpm * sr;
    if ((int) x.size() < N) return out;
    juce::dsp::FFT fft (order);
    std::vector<float> win ((size_t) N), buf ((size_t) N * 2);
    for (int i = 0; i < N; ++i) win[(size_t) i] = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * i / N);
    struct Fr { int root = -1; bool minor = false; bool operator== (const Fr& o) const { return root == o.root && minor == o.minor; } };
    std::vector<Fr> fr;
    const int nBeats = (int) std::floor ((double) x.size() / beatSamples);
    for (int k = 0; k < nBeats; ++k)
    {
        int start = (int) (k * beatSamples + beatSamples * 0.1);
        start = juce::jlimit (0, (int) x.size() - N, start);
        std::fill (buf.begin(), buf.end(), 0.0f);
        for (int i = 0; i < N; ++i) buf[(size_t) i] = x[(size_t) (start + i)] * win[(size_t) i];
        fft.performFrequencyOnlyForwardTransform (buf.data());
        double chroma[12] = {};
        for (int bin = 1; bin < N / 2; ++bin)
        {
            const double f = bin * sr / N;
            if (f < 110.0 || f > 1800.0) continue;
            const int pc = ((int) std::lround (12.0 * std::log2 (f / 440.0)) + 9 + 1200) % 12;   // 0 = C
            chroma[pc] += std::sqrt ((double) buf[(size_t) bin]);
        }
        double norm = 0.0; for (double c : chroma) norm += c * c;
        norm = std::sqrt (norm);
        Fr best; double bestScore = 0.0;
        if (norm > 1e-3)
            for (int root = 0; root < 12; ++root)
                for (int minor = 0; minor < 2; ++minor)
                {
                    const double sc = (chroma[root] + chroma[(root + (minor ? 3 : 4)) % 12] + chroma[(root + 7) % 12]) / (norm * std::sqrt (3.0));
                    if (sc > bestScore) { bestScore = sc; best = { root, minor == 1 }; }
                }
        fr.push_back (bestScore > 0.62 ? best : Fr {});
    }
    for (size_t i = 1; i + 1 < fr.size(); ++i) if (fr[i - 1] == fr[i + 1] && ! (fr[i] == fr[i - 1])) fr[i] = fr[i - 1];   // one-beat glitches
    for (size_t i = 0; i < fr.size();)
    {
        size_t j = i; while (j < fr.size() && fr[j] == fr[i]) ++j;
        if (fr[i].root >= 0)
            for (int off : { 0, fr[i].minor ? 3 : 4, 7 }) { Note n; n.note = 48 + fr[i].root + off; n.startBeat = (double) i; n.lenBeat = (double) (j - i); n.vel = 80; out.push_back (n); }
        i = j;
    }
    return out;
}

bool writeFile (const juce::File& f, const std::vector<Note>& bass, const std::vector<Note>& chordNotes, const std::vector<Note>& drums, double bpm, int num, int den)
{
    constexpr int ppq = 480;
    juce::MidiFile mf; mf.setTicksPerQuarterNote (ppq);
    juce::MidiMessageSequence tempo;
    tempo.addEvent (juce::MidiMessage::tempoMetaEvent ((int) std::llround (60000000.0 / bpm)));
    tempo.addEvent (juce::MidiMessage::timeSignatureMetaEvent (num, den));
    mf.addTrack (tempo);
    auto track = [&] (const std::vector<Note>& notes, int channel, const char* name)
    {
        juce::MidiMessageSequence t;
        t.addEvent (juce::MidiMessage::textMetaEvent (3, name));
        for (auto& n : notes)
        {
            const double on = n.startBeat * ppq, off = (n.startBeat + n.lenBeat) * ppq;
            auto a = juce::MidiMessage::noteOn (channel, n.note, (juce::uint8) n.vel); a.setTimeStamp (on);
            auto b = juce::MidiMessage::noteOff (channel, n.note); b.setTimeStamp (off);
            t.addEvent (a); t.addEvent (b);
        }
        t.updateMatchedPairs();
        mf.addTrack (t);
    };
    if (! bass.empty()) track (bass, 1, "Bass (beta)");
    if (! chordNotes.empty()) track (chordNotes, 2, "Chords (beta)");
    if (! drums.empty()) track (drums, 10, "Drums (beta)");
    f.deleteFile();
    juce::FileOutputStream os (f);
    return os.openedOk() && mf.writeTo (os);
}

bool midiFromStems (const juce::File& dir, double bpm, int num, int den, const juce::File& out, juce::String* summary)
{
    juce::AudioFormatManager fm; fm.registerBasicFormats();
    auto load = [&] (const char* n, juce::AudioBuffer<float>& b, double& sr)
    {
        std::unique_ptr<juce::AudioFormatReader> rd (fm.createReaderFor (dir.getChildFile (juce::String (n) + ".wav")));
        if (rd == nullptr) return false;
        b.setSize ((int) rd->numChannels, (int) rd->lengthInSamples); rd->read (&b, 0, (int) rd->lengthInSamples, 0, true, true); sr = rd->sampleRate; return true;
    };
    juce::AudioBuffer<float> bb, dd, tmp, harm; double sb = 44100.0, sd = 44100.0, sh = 44100.0;
    std::vector<Note> bass, drums, ch;
    if (load ("bass", bb, sb)) bass = bassLine (bb, sb, bpm);
    if (load ("drums", dd, sd)) drums = drumHits (dd, sd, bpm);
    for (const char* n : { "other", "piano", "guitar" })
        if (load (n, tmp, sh))
        {
            if (harm.getNumSamples() == 0) harm.makeCopyOf (tmp);
            else for (int c = 0; c < juce::jmin (harm.getNumChannels(), tmp.getNumChannels()); ++c) harm.addFrom (c, 0, tmp, c, 0, juce::jmin (harm.getNumSamples(), tmp.getNumSamples()));
        }
    if (harm.getNumSamples() > 0) ch = chords (harm, sh, bpm);
    if (summary != nullptr)
        *summary = juce::String ((int) bass.size()) + " bass notes, " + juce::String ((int) ch.size() / 3) + " chords, " + juce::String ((int) drums.size()) + " drum hits";
    if (bass.empty() && ch.empty() && drums.empty()) return false;
    return writeFile (out, bass, ch, drums, bpm, num, den);
}
}
