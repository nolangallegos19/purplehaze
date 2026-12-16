#pragma once

// The full stereo signal path of Purple Haze:
//
//  dry in -> [preamp: op-amp gain + RC/diode clipper, 2x oversampled]
//         -> (+ regeneration) -> [NE570 compressor 2:1]
//         -> [anti-alias filter] -> [bucket chain @ clock] -> [reconstruction filter]
//         -> [NE570 expander 1:2] -> [low cut] -> [tone] -> wet out
//                                                    |
//          regeneration <- [op-amp + diode limiter] <-'
//
// The clock is a VCO swept by wow (slow drift) and flutter (fast jitter), so
// pitch wobble and time-change swoops come from the clock, like the hardware.

#include <array>
#include <atomic>
#include <cmath>
#include <juce_dsp/juce_dsp.h>
#include "BbdLine.h"
#include "Circuit.h"

namespace haze
{

struct EngineSettings
{
    double delayMs = 375.0;
    double feedback = 0.35;   // 0..1.15
    double drive = 0.25;      // 0..1
    double toneHz = 9000.0;
    double lowCutHz = 150.0;
    double wobble = 0.2;      // 0..1
    double flutter = 0.15;    // 0..1
    double age = 0.3;         // 0..1
    int buckets = 4096;
    int mode = 1;             // 0 stereo, 1 wide, 2 ping-pong
    double duck = 0.0;        // 0..1
    double width = 1.0;       // 0..1.5
    double mix = 0.3;         // 0..1
    double outputDb = 0.0;
};

class HazeEngine
{
public:
    static constexpr int snapshotBins = 96;

    void prepare (double sampleRate, int maxBlock)
    {
        fs = sampleRate;
        oversampler = std::make_unique<juce::dsp::Oversampling<float>> (
            2, 1, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, false);
        oversampler->initProcessing ((size_t) maxBlock);

        for (int c = 0; c < 2; ++c)
        {
            auto& ch = chans[(size_t) c];
            ch.preamp.prepare (fs * 2.0);
            ch.bbd.prepare (fs, 0x1234567u + (uint32_t) c * 7919u);
            ch.comp.prepare (fs, 1.0e-6);
            ch.expander.prepare (fs, 1.0e-6);
            ch.lowCut.prepare (fs);
            ch.tone.prepare (fs);
            ch.lowCut2.prepare (fs);
            ch.dcBlock.prepare (fs);
            ch.dcBlock.set (8.0, 0.707);
            ch.drift.seed (0xabcdefu + (uint32_t) c * 104729u);
        }
        wetBuf.setSize (2, maxBlock);
        maxBlockSize = maxBlock;
        reset();
    }

    /** The wet path's extra oversampler latency is folded into the delay time,
        and the dry path is untouched, so the plugin reports zero latency. */
    int getMaxBlockSize() const { return maxBlockSize; }

    void reset()
    {
        for (auto& ch : chans)
        {
            ch.preamp.reset();
            ch.bbd.reset();
            ch.comp.reset();
            ch.expander.reset();
            ch.lowCut.reset();
            ch.lowCut2.reset();
            ch.tone.reset();
            ch.dcBlock.reset();
            ch.limiter.reset();
            ch.fbOut = 0.0;
            ch.driftValue = 0.0;
            ch.driftTarget = 0.0;
            ch.driftCounter = 0;
        }
        if (oversampler) oversampler->reset();
        duckEnv = 0.0;
        duckGain = 1.0;
        smoothedDelay = -1.0;
        wowPhase = 0.0;
        flutPhase1 = flutPhase2 = 0.0;
        first = true;
    }

    void setSettings (const EngineSettings& s) { target = s; }

    /** Process a stereo block in place. */
    void process (float* left, float* right, int n)
    {
        const auto& s = target;

        if (first)
        {
            cur = s;
            first = false;
        }

        // Settings that change component values: update once per block.
        for (int c = 0; c < 2; ++c)
        {
            auto& ch = chans[(size_t) c];
            ch.bbd.setNumBuckets (s.buckets);
            ch.bbd.setAge (s.age);
            // Age also mismatches the compander's two rectifier caps -> audible breathing.
            ch.comp.setCap (1.0e-6);
            ch.expander.setCap (1.0e-6 * (1.0 + 1.2 * s.age));
            ch.tone.set (s.toneHz, 0.62);
            ch.lowCut.set (s.lowCutHz, 0.62);
            ch.lowCut2.set (s.lowCutHz, 0.62);
        }

        // ---- Preamp on the incoming signal (oversampled 2x: the diodes generate harmonics).
        jassert (n <= maxBlockSize);
        float* chansPtr[2] = { left, right };
        for (int c = 0; c < 2; ++c)
            wetBuf.copyFrom (c, 0, chansPtr[c], n);

        {
            juce::dsp::AudioBlock<float> block = juce::dsp::AudioBlock<float> (wetBuf).getSubBlock (0, (size_t) n);
            auto up = oversampler->processSamplesUp (block);
            const double driveDb = 30.0 * s.drive;
            const double g = std::pow (10.0, driveDb / 20.0);
            const double inScale = 0.28 * g;
            const double makeup = 1.0 / (0.28 * std::pow (g, 0.62));
            for (size_t c = 0; c < 2; ++c)
            {
                auto* d = up.getChannelPointer (c);
                for (size_t i = 0; i < up.getNumSamples(); ++i)
                    d[i] = (float) (chans[c].preamp.process (d[i] * inScale) * makeup);
            }
            oversampler->processSamplesDown (block);
        }

        const double smooth = 1.0 - std::exp (-1.0 / (0.02 * fs));
        const double glide = 1.0 - std::exp (-1.0 / (0.12 * fs));
        const double duckAtt = 1.0 - std::exp (-1.0 / (0.004 * fs));
        const double duckRel = 1.0 - std::exp (-1.0 / (0.22 * fs));
        const double outGain = std::pow (10.0, s.outputDb / 20.0);
        const double twoPi = 6.283185307179586;
        const double wowRate = 0.55, flut1 = 6.3, flut2 = 10.7;
        const double driftCoeff = 1.0 - std::exp (-1.0 / (0.45 * fs));

        const float* inL = wetBuf.getReadPointer (0);
        const float* inR = wetBuf.getReadPointer (1);

        if (smoothedDelay < 0.0)
            smoothedDelay = std::log (s.delayMs);

        for (int i = 0; i < n; ++i)
        {
            cur.feedback += smooth * (s.feedback - cur.feedback);
            cur.mix      += smooth * (s.mix - cur.mix);
            cur.width    += smooth * (s.width - cur.width);
            cur.wobble   += smooth * (s.wobble - cur.wobble);
            cur.flutter  += smooth * (s.flutter - cur.flutter);
            cur.duck     += smooth * (s.duck - cur.duck);
            curOut       += smooth * (outGain - curOut);
            smoothedDelay += glide * (std::log (s.delayMs) - smoothedDelay);
            const double baseDelay = std::exp (smoothedDelay) * 0.001;

            // Clock VCO modulation.
            wowPhase += wowRate / fs;   if (wowPhase >= 1.0) wowPhase -= 1.0;
            flutPhase1 += flut1 / fs;   if (flutPhase1 >= 1.0) flutPhase1 -= 1.0;
            flutPhase2 += flut2 / fs;   if (flutPhase2 >= 1.0) flutPhase2 -= 1.0;

            // Ducking detector on the dry signal.
            const double dryL = left[i], dryR = right[i];
            const double lvl = std::max (std::abs (dryL), std::abs (dryR));
            duckEnv += (lvl > duckEnv ? duckAtt : duckRel) * (lvl - duckEnv);
            const double envDb = 20.0 * std::log10 (duckEnv + 1.0e-9);
            const double grDb = cur.duck * 18.0 * std::clamp ((envDb + 42.0) / 30.0, 0.0, 1.0);
            const double targetDuck = std::pow (10.0, -grDb / 20.0);
            duckGain += smooth * 0.5 * (targetDuck - duckGain);

            double wet[2];
            for (int c = 0; c < 2; ++c)
            {
                auto& ch = chans[(size_t) c];

                // Slow random drift of the clock (component warm-up / supply sag).
                if (--ch.driftCounter <= 0)
                {
                    ch.driftCounter = (int) (fs * (0.5 + 0.5 * (ch.drift.uniform() + 1.0)));
                    ch.driftTarget = ch.drift.uniform();
                }
                ch.driftValue += driftCoeff * (ch.driftTarget - ch.driftValue);

                const double phaseOff = (s.mode == 0 ? 0.08 : 0.5) * c;
                const double wow = 0.75 * std::sin (twoPi * (wowPhase + phaseOff)) + 0.45 * ch.driftValue;
                const double flut = 0.6 * std::sin (twoPi * (flutPhase1 + phaseOff * 0.7))
                                  + 0.4 * std::sin (twoPi * (flutPhase2 + phaseOff * 0.3))
                                  + 0.35 * ch.drift.uniform();
                const double mod = 1.0 + cur.wobble * 0.012 * wow + cur.flutter * 0.0022 * flut;

                double d = baseDelay;
                if (s.mode == 1 && c == 1)
                    d = baseDelay * 1.02 + 0.011;  // Wide: right chip clocked a touch slower
                d *= mod;

                // Regeneration routing.
                double in;
                if (s.mode == 2)
                    in = (c == 0 ? 0.5 * (inL[i] + inR[i]) : 0.0) + chans[(size_t) (1 - c)].fbOut;
                else
                    in = (c == 0 ? inL[i] : inR[i]) + ch.fbOut;

                const double x = ch.comp.compress (in);
                const double y = ch.bbd.process (x, std::clamp (d, 0.015, 2.8));
                double e = ch.expander.expand (y);
                e = ch.lowCut2.highpass (ch.lowCut.highpass (e));
                e = ch.tone.lowpass (e);
                e = ch.dcBlock.highpass (e);

                constexpr double kVolts = 0.35;   // sample units -> volts at the limiter
                ch.fbOut = ch.limiter.process (e * kVolts, cur.feedback) / kVolts;
                if (! std::isfinite (ch.fbOut)) { ch.fbOut = 0.0; ch.limiter.reset(); }
                wet[c] = std::isfinite (e) ? e : 0.0;
            }

            // Width (M/S) on the wet signal, then duck and mix.
            const double mid = 0.5 * (wet[0] + wet[1]);
            const double side = 0.5 * (wet[0] - wet[1]) * cur.width;
            const double wetGain = std::min (1.0, 2.0 * cur.mix) * duckGain;
            const double dryGain = std::min (1.0, 2.0 * (1.0 - cur.mix));

            left[i]  = (float) ((dryL * dryGain + (mid + side) * wetGain) * curOut);
            right[i] = (float) ((dryR * dryGain + (mid - side) * wetGain) * curOut);
        }

        tickRate.store ((float) chans[0].bbd.getTickRate());
        currentDelayMs.store ((float) (std::exp (smoothedDelay)));
        duckDb.store ((float) (20.0 * std::log10 (std::max (duckGain, 1.0e-6))));
        std::array<float, snapshotBins> snap {};
        chans[0].bbd.snapshot (snap, snapshotBins);
        std::array<float, snapshotBins> snapR {};
        chans[1].bbd.snapshot (snapR, snapshotBins);
        for (int b = 0; b < snapshotBins; ++b)
            chainPicture[(size_t) b].store (std::max (snap[(size_t) b], snapR[(size_t) b]));
    }

    // UI telemetry (written on the audio thread).
    std::atomic<float> tickRate { 10000.0f }, currentDelayMs { 375.0f }, duckDb { 0.0f };
    std::array<std::atomic<float>, snapshotBins> chainPicture {};

private:
    struct Channel
    {
        circuit::DiodeClipper preamp;
        BbdLine bbd;
        circuit::CompanderCell comp, expander;
        circuit::AnalogSvf lowCut, lowCut2, tone, dcBlock;
        circuit::DiodeLimiter limiter;
        circuit::Noise drift;
        double fbOut = 0.0, driftValue = 0.0, driftTarget = 0.0;
        int driftCounter = 0;
    };

    std::array<Channel, 2> chans;
    std::unique_ptr<juce::dsp::Oversampling<float>> oversampler;
    juce::AudioBuffer<float> wetBuf;
    int maxBlockSize = 512;

    EngineSettings target, cur;
    double fs = 48000.0, smoothedDelay = -1.0, curOut = 1.0;
    double wowPhase = 0.0, flutPhase1 = 0.0, flutPhase2 = 0.0;
    double duckEnv = 0.0, duckGain = 1.0;
    bool first = true;
};

} // namespace haze
