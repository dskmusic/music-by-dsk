#include "Dsp.h"
#include <cmath>
#include <juce_dsp/juce_dsp.h>

namespace gx::dsp
{
static std::vector<float> monoOf (const juce::AudioBuffer<float>& a)
{
    std::vector<float> m ((size_t) a.getNumSamples(), 0.0f);
    const int nch = a.getNumChannels();
    for (int c = 0; c < nch; ++c)
    {
        const float* p = a.getReadPointer (c);
        for (int i = 0; i < a.getNumSamples(); ++i) m[(size_t) i] += p[i] / (float) nch;
    }
    return m;
}

double detectBpm (const juce::AudioBuffer<float>& audio, double sr, double lo, double hi, double* confidence)
{
    if (confidence != nullptr) *confidence = 0.0;
    const int n = audio.getNumSamples();
    if (n < (int) (sr * 3.0) || lo <= 0.0 || hi <= lo) return 0.0;

    // spectral flux (log-magnitude increase up to ~8 kHz): far more sensitive than an RMS envelope to soft drums and plucks
    constexpr int order = 10, N = 1 << order, hop = 256;
    const int frames = juce::jmin ((n - N) / hop, (int) (60.0 * sr / hop));
    if (frames < 64) return 0.0;
    const auto mono = monoOf (audio);
    juce::dsp::FFT fft (order);
    std::vector<float> win ((size_t) N), buf ((size_t) N * 2), prev ((size_t) N / 2, 0.0f);
    for (int i = 0; i < N; ++i) win[(size_t) i] = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * i / N);
    const int kMax = juce::jmin (N / 2 - 1, (int) (8000.0 / (sr / N)));
    std::vector<float> on ((size_t) frames, 0.0f);
    for (int f = 0; f < frames; ++f)
    {
        std::fill (buf.begin(), buf.end(), 0.0f);
        for (int i = 0; i < N; ++i) buf[(size_t) i] = mono[(size_t) (f * hop + i)] * win[(size_t) i];
        fft.performFrequencyOnlyForwardTransform (buf.data());
        float flux = 0.0f, level = 0.0f;
        for (int k = 1; k <= kMax; ++k)
        {
            const float v = std::log1p (30.0f * buf[(size_t) k] / (float) N * 8.0f);
            flux += juce::jmax (0.0f, v - prev[(size_t) k]);
            prev[(size_t) k] = v;
            level += v;
        }
        // relative to the frame's level and gated: the ripple of a steady tone is not a beat, a drum hit is
        on[(size_t) f] = f == 0 ? 0.0f : juce::jmax (0.0f, flux / (level + 5.0f) - 0.04f);
    }
    double mean = 0.0; for (float v : on) mean += v; mean /= frames;
    for (auto& v : on) v = (float) (v - mean);
    double r0 = 0.0; for (float v : on) r0 += (double) v * v;
    if (r0 < 1e-9) return 0.0;

    auto acf = [&] (double lag)
    {
        const int l = (int) lag; const double fr = lag - l;
        auto r = [&] (int k) { double s = 0.0; for (int i = 0; i + k < frames; ++i) s += (double) on[(size_t) i] * on[(size_t) (i + k)]; return s / (r0 * (frames - k) / frames); };
        return r (l) * (1.0 - fr) + r (l + 1) * fr;
    };

    const double hopSec = (double) hop / sr;
    const int mult[3] = { 1, 2, 4 };
    std::vector<std::pair<double, double>> curve;   // (bpm, score)
    for (double bpm = lo; bpm <= hi; bpm += 0.25)
    {
        const double lagBeat = 60.0 / bpm / hopSec;
        double score = 0.0; int used = 0;
        for (int m : mult) if (lagBeat * m < frames * 0.5) { score += acf (lagBeat * m); ++used; }
        if (used > 0) curve.push_back ({ bpm, score / used });
    }
    if (curve.empty()) return 0.0;
    double best = -1e9, sum = 0.0, bestBpm = 0.0;
    for (auto& c : curve) { sum += c.second; if (c.second > best) { best = c.second; bestBpm = c.first; } }
    if (best < 0.10) return 0.0;   // a real pulse repeats clearly; a pad / texture only has chance correlations (measured: pads < 0.07, drum and groove clips > 0.15)
    // Several peaks can be nearly as strong (3:2 / 4:3 relatives of the true tempo). The asked tempo is the geometric centre of
    // the search window, so among the near-best peaks take the one closest to it: models drift a little, they do not jump.
    const double centre = std::sqrt (lo * hi);
    double pick = bestBpm, pickDist = std::abs (std::log (bestBpm / centre));
    for (size_t i = 1; i + 1 < curve.size(); ++i)
    {
        const auto& c = curve[i];
        if (c.second >= 0.9 * best && c.second >= curve[i - 1].second && c.second >= curve[i + 1].second)   // local maximum
        {
            const double d = std::abs (std::log (c.first / centre));
            if (d < pickDist) { pickDist = d; pick = c.first; }
        }
    }
    bestBpm = pick;
    double meanAbs = 0.0; for (auto& c : curve) meanAbs += std::abs (c.second); meanAbs /= (double) curve.size();   // |score|: the plain mean can be <= 0
    const double conf = meanAbs > 1e-9 ? best / meanAbs : 0.0;
    if (confidence != nullptr) *confidence = conf;
    return bestBpm;
}

juce::AudioBuffer<float> timeStretch (const juce::AudioBuffer<float>& in, double sr, double ratio)
{
    const int nIn = in.getNumSamples(), nch = in.getNumChannels();
    if (std::abs (ratio - 1.0) < 1e-4 || nIn < 4096 || nch == 0) return in;

    const int N = ((int) (sr * 0.04) / 4) * 4, Hs = N / 2, tol = N / 4, D = 4;
    const double Ha = Hs / ratio;
    const int outLen = (int) std::llround (nIn * ratio);

    std::vector<float> win ((size_t) N);
    for (int i = 0; i < N; ++i) win[(size_t) i] = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * i / N);

    const auto mono = monoOf (in);
    std::vector<float> dec ((size_t) (nIn / D + 1));
    for (size_t i = 0; i < dec.size(); ++i) dec[i] = mono[juce::jmin ((size_t) nIn - 1, i * D)];

    juce::AudioBuffer<float> out (nch, outLen + N);
    out.clear();
    std::vector<float> wsum ((size_t) outLen + N, 0.0f);

    auto sampleAt = [&] (int i) { return (i >= 0 && i < nIn) ? mono[(size_t) i] : 0.0f; };
    int prevPos = 0;
    for (int k = 0;; ++k)
    {
        const int outPos = k * Hs;
        if (outPos >= outLen) break;
        int pos = 0;
        if (k > 0)
        {
            const int nominal = (int) std::llround (k * Ha);
            const int natural = prevPos + Hs;
            if (nominal > nIn + N) break;
            const int segL = N / D;
            double bestC = -1e30; int bestPos = juce::jlimit (0, juce::jmax (0, nIn - 1), nominal);
            const int c0 = juce::jmax (0, nominal - tol), c1 = juce::jmin (nIn - N, nominal + tol);
            for (int c = c0; c <= c1; c += D)
            {
                double dot = 0.0, e = 1e-9;
                for (int i = 0; i < segL; i += 2)
                {
                    const int a = natural / D + i, b = c / D + i;
                    const float x = a < (int) dec.size() ? dec[(size_t) a] : 0.0f;
                    const float y = b < (int) dec.size() ? dec[(size_t) b] : 0.0f;
                    dot += (double) x * y; e += (double) y * y;
                }
                const double s = dot / std::sqrt (e);
                if (s > bestC) { bestC = s; bestPos = c; }
            }
            // refine at full rate around the coarse optimum
            double bestF = -1e30; int refined = bestPos;
            for (int c = bestPos - D; c <= bestPos + D; ++c)
            {
                if (c < 0 || c > juce::jmax (0, nIn - N)) continue;
                double dot = 0.0, e = 1e-9;
                for (int i = 0; i < 512; i += 2) { const float x = sampleAt (natural + i), y = sampleAt (c + i); dot += (double) x * y; e += (double) y * y; }
                const double s = dot / std::sqrt (e);
                if (s > bestF) { bestF = s; refined = c; }
            }
            pos = refined;
        }
        for (int ch = 0; ch < nch; ++ch)
        {
            const float* src = in.getReadPointer (ch);
            float* dst = out.getWritePointer (ch);
            for (int i = 0; i < N; ++i)
            {
                const int si = pos + i;
                if (si >= nIn) break;
                dst[outPos + i] += src[si] * win[(size_t) i];
            }
        }
        for (int i = 0; i < N; ++i) wsum[(size_t) (outPos + i)] += win[(size_t) i];
        prevPos = pos;
    }

    juce::AudioBuffer<float> res (nch, outLen);
    for (int ch = 0; ch < nch; ++ch)
    {
        const float* s = out.getReadPointer (ch); float* d = res.getWritePointer (ch);
        for (int i = 0; i < outLen; ++i) d[i] = wsum[(size_t) i] > 0.05f ? s[i] / wsum[(size_t) i] : 0.0f;
    }
    return res;
}

juce::AudioBuffer<float> resample (const juce::AudioBuffer<float>& in, double srIn, double srOut)
{
    if (std::abs (srIn - srOut) < 0.5 || in.getNumSamples() == 0) return in;
    const double ratio = srIn / srOut;
    const int outLen = (int) std::llround (in.getNumSamples() / ratio);
    juce::AudioBuffer<float> out (in.getNumChannels(), outLen);
    for (int c = 0; c < in.getNumChannels(); ++c)
    {
        juce::LagrangeInterpolator li;
        li.process (ratio, in.getReadPointer (c), out.getWritePointer (c), outLen);
    }
    return out;
}

double requestSeconds (const FitOptions& o)
{
    double s = secondsForBars (o.bars, o.targetBpm, o.num, o.den);
    if (o.loop) s += o.crossfadeMs * 0.001 + 0.25;
    if (o.tempoLock) s *= 1.10;
    return s;
}

FitResult fitToGrid (const juce::AudioBuffer<float>& raw, double sr, const FitOptions& o)
{
    FitResult r;
    juce::AudioBuffer<float> work = raw;
    if (o.tempoLock)
    {
        double conf = 0.0;
        const double b = detectBpm (raw, sr, o.targetBpm * 0.80, o.targetBpm * 1.25, &conf);
        if (b > 0.0 && conf > 1.8)
        {
            const double ratio = b / o.targetBpm;   // detected faster than the grid -> lengthen
            r.detectedBpm = b;
            if (std::abs (ratio - 1.0) > 0.004) { work = timeStretch (work, sr, ratio); r.stretchRatio = ratio; }
        }
    }

    const int dur = (int) std::llround (secondsForBars (o.bars, o.targetBpm, o.num, o.den) * sr);
    const int nch = juce::jmax (1, work.getNumChannels());
    {   // stretching a slower-than-asked clip makes it shorter: fill the gap by repeating the last bar (crossfaded) instead of leaving silence
        const int xfRep = (int) (0.03 * sr), barLen = (int) std::llround (barSeconds (o.targetBpm, o.num, o.den) * sr);
        const int needLen = dur + (int) (o.crossfadeMs * 0.001 * sr) + 1;
        if (work.getNumSamples() < needLen && work.getNumSamples() > 2 * barLen)
        {
            juce::AudioBuffer<float> ext (work.getNumChannels(), needLen);
            ext.clear();
            for (int c = 0; c < ext.getNumChannels(); ++c) ext.copyFrom (c, 0, work, c, 0, work.getNumSamples());
            int pos = work.getNumSamples();
            while (pos < needLen)
            {
                const int src = pos - barLen;                       // one bar earlier: same position in the bar
                const int len = juce::jmin (barLen, needLen - pos);
                for (int c = 0; c < ext.getNumChannels(); ++c)
                {
                    float* d = ext.getWritePointer (c);
                    for (int i = 0; i < len; ++i)
                    {
                        const float w = i < xfRep ? (float) i / (float) xfRep : 1.0f;
                        d[pos + i] = d[pos + i] * (1.0f - w) + d[src + i] * w;
                    }
                }
                pos += len;
            }
            work = std::move (ext);
        }
    }
    r.audio.setSize (nch, dur);
    r.audio.clear();
    const int copyN = juce::jmin (dur, work.getNumSamples());
    for (int c = 0; c < nch; ++c) r.audio.copyFrom (c, 0, work, juce::jmin (c, work.getNumChannels() - 1), 0, copyN);

    if (o.loop)
    {
        const int xf = juce::jmin (dur / 4, (int) (o.crossfadeMs * 0.001 * sr));
        for (int c = 0; c < nch; ++c)
        {
            float* d = r.audio.getWritePointer (c);
            const float* w = work.getReadPointer (juce::jmin (c, work.getNumChannels() - 1));
            for (int i = 0; i < xf; ++i)
            {
                const float t = (float) i / (float) juce::jmax (1, xf);
                const float gin = std::sin (t * juce::MathConstants<float>::halfPi), gout = std::cos (t * juce::MathConstants<float>::halfPi);
                const float tail = (dur + i < work.getNumSamples()) ? w[dur + i] : 0.0f;
                d[i] = d[i] * gin + tail * gout;
            }
        }
    }
    else
    {
        const int fo = juce::jmin (dur / 2, (int) (0.025 * sr)), fi = juce::jmin (dur / 2, (int) (0.003 * sr));
        for (int c = 0; c < nch; ++c)
        {
            float* d = r.audio.getWritePointer (c);
            for (int i = 0; i < fo; ++i) d[dur - 1 - i] *= (float) i / fo;
            for (int i = 0; i < fi; ++i) d[i] *= (float) i / fi;
        }
    }
    return r;
}
}
