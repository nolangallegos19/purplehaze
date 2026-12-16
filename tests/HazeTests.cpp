// Offline tests for Purple Haze. Run: HazeTests [--only circuit|engine|presets|ui|bench] [--screenshot path]
#include <chrono>
#include <cmath>
#include <cstdio>
#include <juce_audio_formats/juce_audio_formats.h>
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Presets.h"

namespace
{
int failures = 0, checks = 0;

void check (bool ok, const juce::String& what)
{
    ++checks;
    if (! ok) { ++failures; std::printf ("  FAIL: %s\n", what.toRawUTF8()); }
    else       std::printf ("  ok:   %s\n", what.toRawUTF8());
}

bool allFinite (const juce::AudioBuffer<float>& b)
{
    for (int c = 0; c < b.getNumChannels(); ++c)
        for (int i = 0; i < b.getNumSamples(); ++i)
            if (! std::isfinite (b.getSample (c, i))) return false;
    return true;
}

float peak (const juce::AudioBuffer<float>& b, int start = 0, int len = -1)
{
    if (len < 0) len = b.getNumSamples() - start;
    float p = 0.0f;
    for (int c = 0; c < b.getNumChannels(); ++c) p = juce::jmax (p, b.getMagnitude (c, start, len));
    return p;
}

float rms (const juce::AudioBuffer<float>& b, int start, int len)
{
    double s = 0.0;
    for (int c = 0; c < b.getNumChannels(); ++c) s += std::pow (b.getRMSLevel (c, start, len), 2.0);
    return (float) std::sqrt (s / b.getNumChannels());
}

float db (float x) { return 20.0f * std::log10 (juce::jmax (x, 1.0e-9f)); }

void setParam (PurpleHazeAudioProcessor& p, const juce::String& id, float value)
{
    auto* rp = p.apvts.getParameter (id);
    rp->setValueNotifyingHost (rp->convertTo0to1 (value));
}

/** "Clean measuring" setup: no modulation, no age, wet only, no feedback. */
void measuringSetup (PurpleHazeAudioProcessor& p)
{
    haze::applyPreset (p.apvts, haze::factoryPresets()[0]);
    setParam (p, haze::IDs::sync, 0);
    setParam (p, haze::IDs::wobble, 0);
    setParam (p, haze::IDs::flutter, 0);
    setParam (p, haze::IDs::age, 0);
    setParam (p, haze::IDs::feedback, 0);
    setParam (p, haze::IDs::mix, 100);
    setParam (p, haze::IDs::drive, 0);
    setParam (p, haze::IDs::lowCut, 20);
    setParam (p, haze::IDs::tone, 16000);
    setParam (p, haze::IDs::mode, 0);
}

using Gen = std::function<float (int ch, int i, double sr)>;

juce::AudioBuffer<float> render (PurpleHazeAudioProcessor& p, const Gen& gen, double seconds,
                                 double sr = 48000.0, int block = 512)
{
    p.setPlayConfigDetails (2, 2, sr, block);
    p.prepareToPlay (sr, block);
    const int total = (int) (seconds * sr);
    juce::AudioBuffer<float> out (2, total), buf (2, block);
    juce::MidiBuffer midi;
    for (int pos = 0; pos < total; pos += block)
    {
        const int n = juce::jmin (block, total - pos);
        buf.setSize (2, n, false, false, true);
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < n; ++i)
                buf.setSample (c, i, gen (c, pos + i, sr));
        p.processBlock (buf, midi);
        for (int c = 0; c < 2; ++c) out.copyFrom (c, pos, buf, c, 0, n);
    }
    return out;
}

/** A vocal-ish test signal: a gliding sawtooth through two formants, with phrasing gaps. */
Gen vocalish()
{
    return [] (int ch, int i, double sr) -> float
    {
        juce::ignoreUnused (ch);
        const double t = i / sr;
        const double phrase = std::fmod (t, 1.6);
        if (phrase > 0.9) return 0.0f;
        const double env = std::min (1.0, phrase / 0.02) * std::min (1.0, (0.9 - phrase) / 0.05);
        const double f0 = 180.0 + 40.0 * std::sin (t * 2.1);
        double s = 0.0;
        for (int h = 1; h < 25; ++h)
        {
            const double f = f0 * h;
            if (f > sr * 0.45) break;
            const double formant = 1.0 / (1.0 + std::pow ((f - 700.0) / 250.0, 2.0))
                                 + 0.6 / (1.0 + std::pow ((f - 2200.0) / 400.0, 2.0));
            s += std::sin (6.283185307 * f * t) * formant / h;
        }
        return (float) (0.35 * env * s);
    };
}

//==============================================================================
std::complex<double> evalFilter (const haze::PoleFilter& f, double hz)
{
    const std::complex<double> s (0.0, 6.283185307179586 * hz);
    std::complex<double> h (0.0, 0.0);
    for (int k = 0; k < f.numPoles; ++k)
    {
        const auto i = (size_t) k;
        const std::complex<double> p (f.pole[i].re, f.pole[i].im), r (f.residue[i].re, f.residue[i].im);
        h += r / (s - p);
        if (f.weight[i] > 1.5)
            h += std::conj (r) / (s - std::conj (p));
    }
    return h;
}

void circuitTests()
{
    std::printf ("\n[circuit]\n");

    for (auto* f : { &haze::inputFilterPrototype(), &haze::outputFilterPrototype() })
    {
        const double dc = std::abs (evalFilter (*f, 1.0));
        const double at1k = std::abs (evalFilter (*f, 1000.0));
        double corner = 0.0;
        for (double hz = 1000.0; hz < 30000.0; hz += 25.0)
            if (std::abs (evalFilter (*f, hz)) < 0.7071) { corner = hz; break; }
        const double at20k = 20.0 * std::log10 (std::abs (evalFilter (*f, 20000.0)));
        check (std::abs (dc - 1.0) < 1.0e-3, "Sallen-Key filter has unity DC gain (" + juce::String (dc, 4) + ")");
        check (std::abs (at1k - 1.0) < 0.03, "filter is flat at 1 kHz (" + juce::String (at1k, 3) + ")");
        check (corner > 6500.0 && corner < 10500.0, "-3 dB corner " + juce::String (corner, 0) + " Hz");
        check (at20k < -24.0, "strong stopband at 20 kHz (" + juce::String (at20k, 1) + " dB)");
    }

    {
        haze::circuit::DiodeClipper clip;
        clip.prepare (96000.0);
        double maxOut = 0.0, smallGain = 0.0;
        for (int i = 0; i < 96000; ++i)
        {
            const double x = 0.05 * std::sin (6.283185307 * 200.0 * i / 96000.0);
            const double y = clip.process (x);
            if (i > 48000) smallGain = std::max (smallGain, std::abs (y));
        }
        clip.reset();
        for (int i = 0; i < 96000; ++i)
            maxOut = std::max (maxOut, std::abs (clip.process (8.0 * std::sin (6.283185307 * 200.0 * i / 96000.0))));
        check (std::abs (smallGain / 0.05 - 1.0) < 0.05, "diode clipper is linear for small signals (gain "
                   + juce::String (smallGain / 0.05, 3) + ")");
        check (maxOut > 0.5 && maxOut < 1.0, "diode clipper limits an 8 V input to a diode drop ("
                   + juce::String (maxOut, 3) + " V)");
    }

    {
        haze::circuit::DiodeLimiter lim;
        const double y = lim.process (0.05, 0.6);
        lim.reset();
        double big = 0.0;
        for (int i = 0; i < 100; ++i) big = lim.process (5.0, 1.15);
        check (std::abs (y - 0.03) < 0.002, "feedback stage is a clean gain at low level (" + juce::String (y, 4) + ")");
        check (big < 0.8, "feedback diodes cap regeneration (" + juce::String (big, 3) + " V)");
    }

    {
        // 2:1 compressor and compressor->expander round trip.
        haze::circuit::CompanderCell comp, exp;
        comp.prepare (48000.0, 1.0e-6);
        exp.prepare (48000.0, 1.0e-6);
        auto level = [&] (double amp)
        {
            comp.reset(); exp.reset();
            double pc = 0.0, pe = 0.0;
            for (int i = 0; i < 48000; ++i)
            {
                const double x = amp * std::sin (6.283185307 * 300.0 * i / 48000.0);
                const double c = comp.compress (x);
                const double e = exp.expand (c);
                if (i > 24000) { pc = std::max (pc, std::abs (c)); pe = std::max (pe, std::abs (e)); }
            }
            return std::pair<double, double> (pc, pe);
        };
        const auto lo = level (0.01), hi = level (0.1);
        const double ratio = 20.0 / (20.0 * std::log10 (hi.first / lo.first));
        check (std::abs (ratio - 2.0) < 0.15, "compressor ratio is 2:1 (" + juce::String (ratio, 2) + ")");
        check (std::abs (hi.second / 0.1 - 1.0) < 0.05 && std::abs (lo.second / 0.01 - 1.0) < 0.05,
               "compressor + expander round-trips to unity");
    }
}

//==============================================================================
int findWetPeak (const juce::AudioBuffer<float>& b, int from)
{
    int best = from; float bv = 0.0f;
    for (int i = from; i < b.getNumSamples(); ++i)
        if (std::abs (b.getSample (0, i)) > bv) { bv = std::abs (b.getSample (0, i)); best = i; }
    return best;
}

void engineTests()
{
    std::printf ("\n[engine]\n");
    const auto click = [] (int, int i, double) { return i == 100 ? 0.8f : 0.0f; };

    for (double sr : { 44100.0, 48000.0, 96000.0 })
        for (int bucketsIdx : { 0, 2, 3 })
            for (float ms : { 60.0f, 375.0f, 1200.0f })
            {
                PurpleHazeAudioProcessor p;
                measuringSetup (p);
                setParam (p, haze::IDs::time, ms);
                setParam (p, haze::IDs::buckets, (float) bucketsIdx);
                auto out = render (p, click, ms / 1000.0 + 0.3, sr);
                const int pk = findWetPeak (out, 101);
                const double measured = (pk - 100) / sr * 1000.0;
                check (std::abs (measured - ms) < 1.5 + ms * 0.004,
                       juce::String (sr / 1000.0, 1) + " kHz, " + haze::bucketNames()[bucketsIdx] + " buckets: "
                           + juce::String (ms, 0) + " ms echo lands at " + juce::String (measured, 2) + " ms");
            }

    {
        PurpleHazeAudioProcessor p;
        measuringSetup (p);
        setParam (p, haze::IDs::sync, 1);
        setParam (p, haze::IDs::division, 6); // 1/8D
        p.hostBpm.store (140.0);
        const double expect = 60000.0 / 140.0 * 0.75;
        check (std::abs (p.resolveDelayMs() - expect) < 0.01, "tempo sync: 1/8D at 140 BPM = " + juce::String (expect, 1) + " ms");
    }

    {
        // Repeats decay with feedback at 50%, and keep coming.
        PurpleHazeAudioProcessor p;
        measuringSetup (p);
        setParam (p, haze::IDs::time, 200);
        setParam (p, haze::IDs::feedback, 50);
        const auto tone = [] (int, int i, double sr) { return i < 2400 ? (float) (0.3 * std::sin (6.2831853 * 440.0 * i / sr)) : 0.0f; };
        auto out = render (p, tone, 1.2);
        const float e1 = peak (out, 9600, 2400), e2 = peak (out, 19200, 2400), e3 = peak (out, 28800, 2400);
        check (e1 > 0.1f && e2 < e1 && e3 < e2 && e3 > 0.01f,
               "50% feedback: repeats decay " + juce::String (db (e1), 1) + " / " + juce::String (db (e2), 1)
                   + " / " + juce::String (db (e3), 1) + " dB");
        check (std::abs (db (e2) - db (e1) + 6.0f) < 2.5f, "second repeat ~6 dB down");
    }

    {
        // Self-oscillation is held by the feedback diodes.
        PurpleHazeAudioProcessor p;
        measuringSetup (p);
        setParam (p, haze::IDs::feedback, 115);
        setParam (p, haze::IDs::time, 150);
        setParam (p, haze::IDs::drive, 100);
        setParam (p, haze::IDs::wobble, 100);
        setParam (p, haze::IDs::age, 100);
        juce::Random rng (3);
        auto out = render (p, [&] (int, int i, double) { return i < 4800 ? rng.nextFloat() * 1.6f - 0.8f : 0.0f; }, 20.0);
        const float late = peak (out, out.getNumSamples() - 48000, 48000);
        check (allFinite (out), "115% feedback stays finite for 20 s");
        check (late < 2.5f && late > 0.05f, "115% feedback self-oscillates but is held by the diodes (peak "
                   + juce::String (db (late), 1) + " dBFS)");
    }

    {
        // Ping-pong: first repeat on the left, second on the right.
        PurpleHazeAudioProcessor p;
        measuringSetup (p);
        setParam (p, haze::IDs::mode, 2);
        setParam (p, haze::IDs::time, 200);
        setParam (p, haze::IDs::feedback, 60);
        setParam (p, haze::IDs::width, 100);
        auto out = render (p, click, 0.7);
        const float l1 = out.getMagnitude (0, 9000, 2000), r1 = out.getMagnitude (1, 9000, 2000);
        const float l2 = out.getMagnitude (0, 18600, 2000), r2 = out.getMagnitude (1, 18600, 2000);
        check (l1 > 4.0f * r1 && r2 > 4.0f * l2, "ping-pong alternates left / right");
    }

    {
        // Hiss floor with no input, worst case age.
        PurpleHazeAudioProcessor p;
        measuringSetup (p);
        setParam (p, haze::IDs::age, 100);
        auto out = render (p, [] (int, int, double) { return 0.0f; }, 3.0);
        const float floor = rms (out, 48000, 96000);
        check (db (floor) < -60.0f, "idle noise floor at max Age " + juce::String (db (floor), 1) + " dBFS (compander keeps it quiet)");
    }

    {
        // Duck: wet is quieter while the dry vocal plays.
        auto wetDuring = [] (float duckAmt)
        {
            PurpleHazeAudioProcessor p;
            measuringSetup (p);
            setParam (p, haze::IDs::time, 300);
            setParam (p, haze::IDs::feedback, 70);
            setParam (p, haze::IDs::duck, duckAmt);
            auto noDry = render (p, vocalish(), 4.0);
            return rms (noDry, (int) (3.2 * 48000), 24000);
        };
        check (db (wetDuring (100.0f)) < db (wetDuring (0.0f)) - 4.0f, "Duck pushes repeats down under the vocal");
    }

    {
        // Wobble actually moves the pitch (clock modulation).
        auto pitchSpread = [] (float wob)
        {
            PurpleHazeAudioProcessor p;
            measuringSetup (p);
            setParam (p, haze::IDs::time, 300);
            setParam (p, haze::IDs::feedback, 0);
            setParam (p, haze::IDs::wobble, wob);
            auto out = render (p, [] (int, int i, double sr) { return (float) (0.3 * std::sin (6.2831853 * 1000.0 * i / sr)); }, 4.0);
            // Zero-crossing period spread over 2 s of wet signal.
            double minP = 1e9, maxP = 0.0; int last = -1;
            for (int i = 96000; i < 192000; ++i)
                if (out.getSample (0, i - 1) < 0.0f && out.getSample (0, i) >= 0.0f)
                {
                    if (last > 0) { minP = std::min (minP, (double) (i - last)); maxP = std::max (maxP, (double) (i - last)); }
                    last = i;
                }
            return maxP - minP;
        };
        check (pitchSpread (100.0f) > pitchSpread (0.0f), "Wobble modulates the clock (pitch drifts)");
    }

    {
        // Extreme settings and odd host buffers.
        PurpleHazeAudioProcessor p;
        for (auto* prm : p.getParameters()) prm->setValueNotifyingHost (1.0f);
        auto out = render (p, vocalish(), 3.0, 192000.0, 37);
        check (allFinite (out) && peak (out) < 4.0f, "all-max params at 192 kHz, block 37: finite and bounded");
        for (auto* prm : p.getParameters()) prm->setValueNotifyingHost (0.0f);
        out = render (p, vocalish(), 2.0, 22050.0, 1);
        check (allFinite (out), "all-min params at 22.05 kHz, block 1: finite");
    }

    {
        PurpleHazeAudioProcessor a, b;
        a.setCurrentProgram (5);
        setParam (a, haze::IDs::drive, 77.0f);
        juce::MemoryBlock mb;
        a.getStateInformation (mb);
        b.setStateInformation (mb.getData(), (int) mb.getSize());
        bool same = true;
        for (int i = 0; i < a.getParameters().size(); ++i)
            same = same && std::abs (a.getParameters()[i]->getValue() - b.getParameters()[i]->getValue()) < 1.0e-6f;
        check (same && b.getCurrentProgram() == 5, "state save / restore round trip");
    }
}

void presetTests()
{
    std::printf ("\n[presets]\n");
    const auto& presets = haze::factoryPresets();
    check (presets.size() >= 25, juce::String ((int) presets.size()) + " factory presets");

    juce::StringArray names;
    for (int i = 0; i < (int) presets.size(); ++i)
    {
        PurpleHazeAudioProcessor p;
        p.hostBpm.store (140.0);
        p.setCurrentProgram (i);
        names.addIfNotAlreadyThere (presets[(size_t) i].name);

        for (const auto& [id, v] : presets[(size_t) i].values)
            if (p.apvts.getParameter (id) == nullptr)
                check (false, presets[(size_t) i].name + ": unknown parameter " + id);

        auto out = render (p, vocalish(), 6.0);
        const float pk = peak (out);
        // Wet energy in the gap after the second phrase (dry is silent there),
        // long enough to catch the first echo even at 1 bar.
        const double d = p.resolveDelayMs() / 1000.0;
        const float tail = rms (out, (int) (2.5 * 48000), (int) (std::max (0.4, d + 0.3) * 48000));
        check (allFinite (out) && pk < 1.4f && tail > 0.003f,
               presets[(size_t) i].name + ": peak " + juce::String (db (pk), 1) + " dBFS, echo tail "
                   + juce::String (db (tail), 1) + " dBFS");
    }
    check (names.size() == (int) presets.size(), "preset names are unique");
}

void uiTests (const juce::String& screenshotPath)
{
    std::printf ("\n[ui]\n");
    PurpleHazeAudioProcessor p;
    p.setCurrentProgram (1);
    render (p, vocalish(), 1.3);
    std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
    check (ed != nullptr && ed->getWidth() == 880, "editor opens at 880x560");
    ed->setSize (1100, 700);
    check (ed->getHeight() == 700, "editor is resizable");
    ed->setSize (880, 560);

    if (screenshotPath.isNotEmpty())
    {
        auto* e = dynamic_cast<PurpleHazeAudioProcessorEditor*> (ed.get());
        for (int i = 0; i < 4; ++i) { e->getChildComponent (0)->repaint(); }
        // Let the chain display read the engine snapshot.
        if (auto* chainComp = dynamic_cast<haze::ui::ChainDisplay*> (ed->getChildComponent (0)))
            for (int i = 0; i < 3; ++i) chainComp->tick();
        const auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
        juce::File f (screenshotPath);
        f.deleteFile();
        juce::FileOutputStream os (f);
        juce::PNGImageFormat png;
        check (os.openedOk() && png.writeImageToStream (img, os), "screenshot written to " + screenshotPath);
    }
}

void bench()
{
    std::printf ("\n[bench]\n");
    PurpleHazeAudioProcessor p;
    p.setCurrentProgram (1);
    setParam (p, haze::IDs::sync, 0);
    setParam (p, haze::IDs::time, 40); // shortest = most clock ticks per sample
    setParam (p, haze::IDs::buckets, 3);
    const auto t0 = std::chrono::steady_clock::now();
    render (p, vocalish(), 10.0);
    const double secs = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
    std::printf ("  10 s of audio (worst case: 8192 buckets @ 40 ms) in %.3f s = %.1f%% of one core\n", secs, secs * 10.0);
    check (secs < 3.0, "runs comfortably in real time");
}
} // namespace

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    juce::String only, shot;
    for (int i = 1; i < argc; ++i)
    {
        const juce::String a (argv[i]);
        if (a == "--only" && i + 1 < argc) only = argv[++i];
        else if (a == "--screenshot" && i + 1 < argc) shot = argv[++i];
    }

    if (only.isEmpty() || only == "circuit") circuitTests();
    if (only.isEmpty() || only == "engine")  engineTests();
    if (only.isEmpty() || only == "presets") presetTests();
    if (only.isEmpty() || only == "ui")      uiTests (shot);
    if (only.isEmpty() || only == "bench")   bench();

    std::printf ("\n%d checks, %d failed\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
