#pragma once
#include "Theme.h"
#include "../PluginProcessor.h"

namespace gx::ui
{
// The big screen: idle hint, a cheap CPU-drawn "composing" animation while generating, and the result with a bar grid,
// playhead and drag-to-DAW. No OpenGL on purpose: the GPU (and its 4 GB) belong to the model while it renders.
class Stage : public juce::Component, private juce::Timer
{
public:
    explicit Stage (MusicProcessor& p) : proc (p)
    {
        addChildComponent (cancel);
        cancel.setButtonText (L ("Cancelar", "Cancel"));
        cancel.onClick = [this] { if (onCancel) onCancel(); };
        startTimerHz (30);
    }

    std::function<float()> progressFn;
    std::function<juce::String()> phaseFn;
    std::function<void()> onCancel;

    void refreshTexts() { cancel.setButtonText (L ("Cancelar", "Cancel")); }   // the language is known only after the editor starts
    void setBusy (bool b) { busy = b; busyStart = nowSeconds(); cancel.setVisible (b); resized(); repaint(); }
    void setClip (std::shared_ptr<Clip> c)
    {
        clip = c; peaks.clear();
        if (c != nullptr && c->audio.getNumSamples() > 0)
        {
            const int bins = 1200, n = c->audio.getNumSamples(), nch = c->audio.getNumChannels();
            peaks.resize ((size_t) bins);
            for (int b = 0; b < bins; ++b)
            {
                const int s0 = (int) ((juce::int64) n * b / bins), s1 = juce::jmax (s0 + 1, (int) ((juce::int64) n * (b + 1) / bins));
                float mn = 0.0f, mx = 0.0f;
                for (int ch = 0; ch < nch; ++ch)
                {
                    const float* d = c->audio.getReadPointer (ch);
                    for (int i = s0; i < s1; i += 3) { mn = juce::jmin (mn, d[i]); mx = juce::jmax (mx, d[i]); }
                }
                peaks[(size_t) b] = { mn, mx };
            }
        }
        repaint();
    }

    void resized() override { cancel.setBounds (getWidth() / 2 - 60, getHeight() - 46, 120, 30); }

    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat();
        drawScreen (g, r);
        const auto area = r.reduced (14.0f);
        if (busy) paintBusy (g, area);
        else if (clip != nullptr) paintClip (g, area);
        else paintIdle (g, area);
    }

    void mouseDown (const juce::MouseEvent&) override { dragging = false; }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (busy || clip == nullptr || ! clip->file.existsAsFile() || e.getDistanceFromDragStart() < 6 || dragging) return;
        dragging = true;
        juce::DragAndDropContainer::performExternalDragDropOfFiles ({ clip->file.getFullPathName() }, false, this, [this] { dragging = false; });
    }
    void mouseUp (const juce::MouseEvent& e) override
    {
        if (! dragging && ! busy && clip != nullptr && e.getDistanceFromDragStart() < 6 && ! e.mods.isPopupMenu())
        {
            const auto a = getLocalBounds().toFloat().reduced (14.0f);
            const float frac = juce::jlimit (0.0f, 0.9999f, (e.position.x - a.getX()) / juce::jmax (1.0f, a.getWidth()));
            const double off = proc.apvts.getRawParameterValue (ids::offset)->load() * clip->num * 4.0 / clip->den;
            proc.seekBeat = off + (double) frac * clip->lengthBeats();   // plays from that point (host transport still wins while it runs)
        }
        dragging = false;
    }

private:
    void timerCallback() override
    {
        const bool playing = proc.hostIsPlaying.load();
        if (busy || (clip != nullptr && playing) || (++idleTick % 3 == 0)) repaint();
    }

    void paintIdle (juce::Graphics& g, juce::Rectangle<float> a)
    {
        const double t = nowSeconds();
        const float cy = a.getCentreY(), w = a.getWidth();
        for (int k = 0; k < 3; ++k)   // three slow sine ribbons: quiet, almost static
        {
            juce::Path p;
            for (int x = 0; x <= 120; ++x)
            {
                const float u = (float) x / 120.0f, X = a.getX() + u * w;
                const float y = cy + std::sin (u * 9.0f + (float) t * (0.35f + 0.1f * k) + k) * 16.0f * std::sin (u * juce::MathConstants<float>::pi) * (1.0f + 0.4f * k);
                if (x == 0) p.startNewSubPath (X, y); else p.lineTo (X, y);
            }
            g.setColour ((k == 0 ? col::accent : k == 1 ? col::accent2 : col::accent3).withAlpha (0.22f));
            g.strokePath (p, juce::PathStrokeType (1.6f));
        }
        g.setColour (col::textDim);
        g.setFont (techFont (16.0f));
        g.drawText (L ("ESCRIBE UN PROMPT Y PULSA GENERAR", "WRITE A PROMPT AND PRESS GENERATE"), a.withTrimmedBottom (40).toNearestInt(), juce::Justification::centred);
        g.setFont (font (12.5f));
        g.drawText (L ("El resultado aparecera aqui y podras arrastrarlo a tu DAW.", "Your result will appear here, ready to drag into your DAW."),
                    a.withTrimmedTop (40).toNearestInt(), juce::Justification::centred);
    }

    void paintBusy (juce::Graphics& g, juce::Rectangle<float> a)
    {
        const double t = nowSeconds() - busyStart;
        const float prog = progressFn ? juce::jlimit (0.0f, 1.0f, progressFn()) : 0.0f;
        const int N = 56;
        const float gap = 4.0f, bw = (a.getWidth() - gap * (N - 1)) / N, maxH = (a.getHeight() - 140.0f) * 0.9f, mid = a.getY() + (a.getHeight() - 130.0f) * 0.5f;
        for (int i = 0; i < N; ++i)
        {
            const float u = (float) i / (N - 1);
            const float wob = std::abs (std::sin ((float) t * 1.7f + i * 0.43f) * std::sin ((float) t * 0.9f + i * 0.17f + 1.3f));
            const float shape = 0.35f + 0.65f * std::sin (u * juce::MathConstants<float>::pi);
            const float h = juce::jmax (4.0f, maxH * shape * (0.18f + 0.82f * wob));
            const bool lit = u <= prog;
            const auto c = (u < 0.5f ? col::accent.interpolatedWith (col::accent2, u * 2.0f) : col::accent2.interpolatedWith (col::accent3, (u - 0.5f) * 2.0f));
            const juce::Rectangle<float> bar (a.getX() + i * (bw + gap), mid - h * 0.5f, bw, h);
            if (lit) { g.setColour (c.withAlpha (0.22f)); g.fillRoundedRectangle (bar.expanded (3.0f, 3.0f), 4.0f); }
            g.setColour (lit ? c : c.withAlpha (0.16f));
            g.fillRoundedRectangle (bar, 2.5f);
        }
        // the "scan" head
        const float sx = a.getX() + prog * a.getWidth();
        g.setColour (col::phosphor.withAlpha (0.55f));
        g.fillRect (sx - 1.0f, mid - maxH * 0.55f, 2.0f, maxH * 1.1f);

        g.setColour (col::text);
        g.setFont (techFont (20.0f));
        g.drawText (juce::String (juce::roundToInt (prog * 100.0f)) + " %", a.withTrimmedTop (a.getHeight() - 112.0f).withHeight (30.0f).toNearestInt(), juce::Justification::centred);
        g.setColour (col::textDim);
        g.setFont (font (13.0f));
        g.drawText (phaseFn ? phaseFn() : juce::String(), a.withTrimmedTop (a.getHeight() - 80.0f).withHeight (22.0f).toNearestInt(), juce::Justification::centred);
    }

    void paintClip (juce::Graphics& g, juce::Rectangle<float> a)
    {
        auto head = a.removeFromTop (22.0f);
        g.setColour (col::text); g.setFont (font (13.0f, true));
        g.drawText (clip->name, head.toNearestInt(), juce::Justification::centredLeft);
        g.setColour (col::textDim); g.setFont (font (12.0f));
        g.drawText (clip->sfx ? "SFX  -  " + juce::String ((double) clip->audio.getNumSamples() / juce::jmax (1.0, clip->sampleRate), 1) + " s" + (clip->loop ? "  -  loop" : "")
                              : juce::String (clip->bars) + L (" compases", " bars") + "  -  " + juce::String (clip->bpm, 1) + " BPM  -  " + juce::String (clip->num) + "/" + juce::String (clip->den)
                                + (clip->loop ? "  -  loop" : ""), head.toNearestInt(), juce::Justification::centredRight);
        a.removeFromTop (6.0f);
        const float cy = a.getCentreY(), hh = a.getHeight() * 0.5f - 2.0f;
        // grid: one line per beat, strong per bar
        const int bpb = juce::jmax (1, (int) std::round (clip->lengthBeats() / juce::jmax (1, clip->bars)));
        const int beats = clip->bars * bpb;
        for (int b = 0; ! clip->sfx && b <= beats; ++b)
        {
            const float x = a.getX() + a.getWidth() * (float) b / (float) beats;
            const bool bar = (b % bpb) == 0;
            if (! bar && beats > 96) continue;
            g.setColour (bar ? col::bevelHi.withAlpha (0.35f) : col::bevelHi.withAlpha (0.10f));
            g.drawVerticalLine ((int) x, a.getY(), a.getBottom());
            if (bar && b < beats && (clip->bars <= 32 || (b / bpb) % 4 == 0))
            {
                g.setColour (col::textDim); g.setFont (font (10.0f));
                g.drawText (juce::String (b / bpb + 1), (int) x + 3, (int) a.getY(), 30, 12, juce::Justification::topLeft);
            }
        }
        g.setColour (col::textDim.withAlpha (0.25f)); g.drawHorizontalLine ((int) cy, a.getX(), a.getRight());
        if (! peaks.empty())
        {
            juce::Path p;
            const int n = (int) peaks.size();
            for (int i = 0; i < n; ++i) { const float x = a.getX() + a.getWidth() * (float) i / n; p.addRectangle (x, cy - peaks[(size_t) i].second * hh, juce::jmax (1.0f, a.getWidth() / n), juce::jmax (1.0f, (peaks[(size_t) i].second - peaks[(size_t) i].first) * hh)); }
            g.setGradientFill (juce::ColourGradient (col::accent, a.getX(), 0.0f, col::accent3, a.getRight(), 0.0f, false));
            g.fillPath (p);
        }
        if (proc.hostIsPlaying.load())
        {
            const double off = proc.apvts.getRawParameterValue (ids::offset)->load() * clip->num * 4.0 / clip->den;
            double rel = proc.playBeat.load() - off;
            if (rel >= 0.0)
            {
                const double L_ = clip->lengthBeats();
                if (clip->loop && proc.apvts.getRawParameterValue (ids::loop)->load() > 0.5f) rel = std::fmod (rel, L_);
                if (rel < L_) { const float x = a.getX() + a.getWidth() * (float) (rel / L_); g.setColour (col::phosphor); g.fillRect (x - 1.0f, a.getY(), 2.0f, a.getHeight()); }
            }
        }
        g.setColour (col::textDim); g.setFont (font (11.0f));
        g.drawText (L ("Clic: reproducir desde ahi  -  Arrastra la onda a tu DAW (WAV)", "Click: play from there  -  Drag the waveform into your DAW (WAV)"), a.toNearestInt().removeFromBottom (14), juce::Justification::centredRight);
    }

    MusicProcessor& proc;
    std::shared_ptr<Clip> clip;
    std::vector<std::pair<float, float>> peaks;
    juce::TextButton cancel;
    bool busy = false, dragging = false;
    double busyStart = 0.0;
    int idleTick = 0;
};
}
