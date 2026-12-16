#pragma once

// Bucket-brigade delay line with its anti-alias and reconstruction filters.
//
// A BBD is a discrete-time device: on every clock tick each bucket (a MOS
// capacitor) hands its charge to the next one. So the chip is simulated at its
// own clock rate, not at the host rate. The analog filters either side of it
// are continuous-time, and are solved exactly at the (non-uniform, modulated)
// clock instants using their pole/residue form, following the method of
// Holters & Parker, "A combined model for a bucket brigade device and its
// input and output filters" (DAFx-18).
//
// The filters' poles come from actual Sallen-Key component values (see
// makeFilter below), and slide down with the clock like a clock-tracking
// filter so long delays stay alias-free.

#include <array>
#include <cmath>
#include <complex>
#include <vector>
#include "Circuit.h"

namespace haze
{

/** Minimal complex type (std::complex multiply has slow NaN handling). */
struct Cx
{
    double re = 0.0, im = 0.0;
    Cx() = default;
    Cx (double r, double i) : re (r), im (i) {}
    Cx operator* (Cx o) const { return { re * o.re - im * o.im, re * o.im + im * o.re }; }
    Cx operator* (double s) const { return { re * s, im * s }; }
    Cx operator+ (Cx o) const { return { re + o.re, im + o.im }; }
    Cx operator- (Cx o) const { return { re - o.re, im - o.im }; }
    Cx operator/ (Cx o) const
    {
        const double d = o.re * o.re + o.im * o.im;
        return { (re * o.re + im * o.im) / d, (im * o.re - re * o.im) / d };
    }
    static Cx expOf (Cx z)
    {
        const double m = std::exp (z.re);
        return { m * std::cos (z.im), m * std::sin (z.im) };
    }
};

/** An analog low-pass in partial-fraction form: H(s) = sum_k r_k / (s - p_k).
    Conjugate pairs are stored once with weight 2 (output = sum w Re(state)). */
struct PoleFilter
{
    static constexpr int maxPoles = 3;
    int numPoles = 0;
    std::array<Cx, maxPoles> pole {}, residue {};
    std::array<double, maxPoles> weight {};
};

/** Sallen-Key unity-gain low-pass section values (feedback cap C1, ground cap C2). */
struct SallenKey { double R1, R2, C1, C2; };

/** Builds the 5th-order filter: two Sallen-Key sections plus a passive RC. */
inline PoleFilter makeFilter (SallenKey a, SallenKey b, double rcR, double rcC)
{
    std::vector<std::complex<double>> all;
    auto addSection = [&all] (SallenKey s)
    {
        const double w0 = 1.0 / std::sqrt (s.R1 * s.R2 * s.C1 * s.C2);
        const double q = std::sqrt (s.R1 * s.R2 * s.C1 * s.C2) / (s.C2 * (s.R1 + s.R2));
        const double re = -w0 / (2.0 * q);
        const double im = w0 * std::sqrt (std::max (0.0, 1.0 - 1.0 / (4.0 * q * q)));
        all.emplace_back (re, im);
        all.emplace_back (re, -im);
    };
    addSection (a);
    addSection (b);
    all.emplace_back (-1.0 / (rcR * rcC), 0.0);

    // Unity DC gain: numerator = prod(-p)
    std::complex<double> gain (1.0, 0.0);
    for (auto p : all) gain *= -p;

    PoleFilter f;
    for (size_t k = 0; k < all.size(); ++k)
    {
        if (all[k].imag() < 0.0)
            continue; // conjugate partner of a stored pole

        std::complex<double> den (1.0, 0.0);
        for (size_t j = 0; j < all.size(); ++j)
            if (j != k)
                den *= (all[k] - all[j]);

        const auto r = gain / den;
        f.pole[(size_t) f.numPoles] = { all[k].real(), all[k].imag() };
        f.residue[(size_t) f.numPoles] = { r.real(), r.imag() };
        f.weight[(size_t) f.numPoles] = all[k].imag() > 0.0 ? 2.0 : 1.0;
        ++f.numPoles;
    }
    return f;
}

/** The input (anti-alias) and output (reconstruction) filters, ~9 kHz and
    ~8 kHz at full clock: 10k resistors with E-series caps. */
inline const PoleFilter& inputFilterPrototype()
{
    static const PoleFilter f = makeFilter ({ 10.0e3, 10.0e3, 5.6e-9, 560.0e-12 },
                                            { 10.0e3, 10.0e3, 2.2e-9, 1.5e-9 },
                                            10.0e3, 1.8e-9);
    return f;
}

inline const PoleFilter& outputFilterPrototype()
{
    static const PoleFilter f = makeFilter ({ 11.0e3, 11.0e3, 5.6e-9, 560.0e-12 },
                                            { 11.0e3, 11.0e3, 2.2e-9, 1.5e-9 },
                                            11.0e3, 1.8e-9);
    return f;
}

/** Nominal corner of the prototypes, used for clock tracking. */
constexpr double kFilterCornerHz = 9000.0;

//==============================================================================
class BbdLine
{
public:
    static constexpr int maxBuckets = 8192;

    void prepare (double sampleRate, uint32_t seed)
    {
        fs = sampleRate;
        T = 1.0 / fs;
        buckets.assign ((size_t) maxBuckets, 0.0f);
        noise.seed (seed);
        cachedScale = -1.0;
        cachedDelta = -1.0;
        reset();
    }

    void reset()
    {
        std::fill (buckets.begin(), buckets.end(), 0.0f);
        writeIndex = 0;
        inState.fill ({});
        outState.fill ({});
        heldOut = 0.0;
        leakState = 0.0;
        timeToTick = 0.0;
        tickParity = false;
    }

    void setNumBuckets (int n)
    {
        n = std::clamp (n, 256, maxBuckets);
        if (n != numBuckets)
        {
            numBuckets = n;
            writeIndex %= numBuckets;
        }
    }

    int getNumBuckets() const { return numBuckets; }

    /** Clock-imperfection controls, all 0..1. */
    void setAge (double age)
    {
        noiseLevel = 0.2 * std::pow (10.0, (-72.0 + 24.0 * age) / 20.0);
        transferLoss = 0.05 + 0.35 * age;   // charge-transfer inefficiency
        clockBleed = 0.0004 + 0.004 * age;
        headroom = 0.9 - 0.3 * age;
    }

    /** Bucket tick rate in Hz (delay = numBuckets / tickRate). */
    double getTickRate() const { return tickRate; }

    /** Runs one host sample. delaySeconds may change every sample (clock modulation). */
    double process (double input, double delaySeconds)
    {
        // The analog filters add their own group delay (more when they track a slow
        // clock down); shorten the bucket delay by that much so echoes land on time.
        const double bucketDelay = std::max (delaySeconds - filterDelay, 0.5 * delaySeconds);
        tickRate = std::clamp ((double) numBuckets / std::max (bucketDelay, 1.0e-3), 100.0, fs * 16.0);
        const double delta = 1.0 / tickRate;
        updateCoefficients (delta);

        const auto& inF = inScaled;
        const auto& outF = outScaled;
        const int np = inF.numPoles;

        // Times are measured from the start of this host sample (0..T).
        double t = timeToTick;
        double lastEventTime = 0.0;
        int guard = 0;

        if (t < T)
        {
            // State propagators to the first tick.
            std::array<Cx, PoleFilter::maxPoles> eIn {}, eOut {};
            for (int k = 0; k < np; ++k)
            {
                eIn[(size_t) k] = Cx::expOf (inF.pole[(size_t) k] * t);
                eOut[(size_t) k] = Cx::expOf (outF.pole[(size_t) k] * t);
            }

            while (t < T && guard++ < 32)
            {
                // 1. Sample the anti-alias filter at the tick instant.
                double sampled = 0.0;
                for (int k = 0; k < np; ++k)
                {
                    const size_t i = (size_t) k;
                    const Cx y = eIn[i] * inState[i] + inC[i] * ((eIn[i] - Cx (1.0, 0.0)) * input);
                    sampled += inF.weight[i] * y.re;
                }

                // 2. Clock the bucket chain.
                const double outValue = clockBuckets (sampled);

                // 3. Advance the reconstruction filter to this instant with the old held value,
                //    then latch the new bucket value (sample-and-hold output).
                for (int k = 0; k < np; ++k)
                {
                    const size_t i = (size_t) k;
                    const Cx e = (guard == 1) ? eOut[i] : eOutDelta[i];
                    outState[i] = e * outState[i] + outC[i] * ((e - Cx (1.0, 0.0)) * heldOut);
                }
                heldOut = outValue;
                lastEventTime = t;

                for (int k = 0; k < np; ++k)
                    eIn[(size_t) k] = eIn[(size_t) k] * eInDelta[(size_t) k];

                t += delta;
            }
        }

        // Finish the host sample for both filters.
        double out = 0.0;
        const double rem = T - lastEventTime;
        for (int k = 0; k < np; ++k)
        {
            const size_t i = (size_t) k;
            inState[i] = eInT[i] * inState[i] + inC[i] * ((eInT[i] - Cx (1.0, 0.0)) * input);

            const Cx e = guard > 0 ? Cx::expOf (outF.pole[i] * rem) : eOutT[i];
            outState[i] = e * outState[i] + outC[i] * ((e - Cx (1.0, 0.0)) * heldOut);
            out += outF.weight[i] * outState[i].re;
        }

        timeToTick = t - T;
        return out;
    }

    /** Copies a decimated |level| picture of the chain, newest first, for the UI. */
    template <typename Dest>
    void snapshot (Dest& dest, int bins) const
    {
        const int stride = std::max (1, numBuckets / bins);
        for (int b = 0; b < bins; ++b)
        {
            float m = 0.0f;
            for (int j = 0; j < stride; j += std::max (1, stride / 8))
            {
                int idx = writeIndex - 1 - (b * stride + j);
                while (idx < 0) idx += numBuckets;
                m = std::max (m, std::abs (buckets[(size_t) idx]));
            }
            dest[(size_t) b] = m;
        }
    }

private:
    double clockBuckets (double in)
    {
        // Bucket capacitor: soft MOS charge limit with a little even-order bend.
        const double bent = in + 0.08 * in * in / headroom;
        double v = headroom * std::tanh (bent / headroom);
        v += noiseLevel * noise.gaussian();

        const double oldest = buckets[(size_t) writeIndex];
        buckets[(size_t) writeIndex] = (float) v;
        if (++writeIndex >= numBuckets)
            writeIndex = 0;

        // Charge-transfer inefficiency across the chain behaves like a gentle
        // one-pole smear at the clock rate.
        leakState += (1.0 - transferLoss) * (oldest - leakState);

        // Clock feed-through: a small square wave at half the tick rate.
        tickParity = ! tickParity;
        return leakState + (tickParity ? clockBleed : -clockBleed) * 0.25;
    }

    void updateCoefficients (double delta)
    {
        // Clock-tracking corner: keep the filters below ~0.4 of the tick rate.
        double scale = std::min (1.0, 0.4 * tickRate / kFilterCornerHz);
        scale = std::min (scale, 0.42 * fs / kFilterCornerHz);

        const bool scaleChanged = std::abs (scale - cachedScale) > 1.0e-4 * cachedScale || cachedScale < 0.0;
        if (scaleChanged)
        {
            cachedScale = scale;
            scaleFilter (inputFilterPrototype(), scale, inScaled, inC);
            scaleFilter (outputFilterPrototype(), scale, outScaled, outC);
            for (int k = 0; k < inScaled.numPoles; ++k)
            {
                eInT[(size_t) k] = Cx::expOf (inScaled.pole[(size_t) k] * T);
                eOutT[(size_t) k] = Cx::expOf (outScaled.pole[(size_t) k] * T);
            }
            cachedDelta = -1.0;
            filterDelay = groupDelay (inScaled) + groupDelay (outScaled) + 0.5 / std::max (tickRate, 1.0);
        }

        if (std::abs (delta - cachedDelta) > 1.0e-7 * delta)
        {
            cachedDelta = delta;
            for (int k = 0; k < inScaled.numPoles; ++k)
            {
                eInDelta[(size_t) k] = Cx::expOf (inScaled.pole[(size_t) k] * delta);
                eOutDelta[(size_t) k] = Cx::expOf (outScaled.pole[(size_t) k] * delta);
            }
        }
    }

    /** Low-frequency group delay of an all-pole low-pass: sum of -1/p over all poles. */
    static double groupDelay (const PoleFilter& f)
    {
        double tau = 0.0;
        for (int k = 0; k < f.numPoles; ++k)
        {
            const auto p = f.pole[(size_t) k];
            const double mag2 = p.re * p.re + p.im * p.im;
            tau += f.weight[(size_t) k] * (-p.re / mag2);
        }
        return tau;
    }

    static void scaleFilter (const PoleFilter& proto, double s, PoleFilter& dst,
                             std::array<Cx, PoleFilter::maxPoles>& c)
    {
        dst = proto;
        for (int k = 0; k < proto.numPoles; ++k)
        {
            const size_t i = (size_t) k;
            dst.pole[i] = proto.pole[i] * s;      // H(s/k): poles and residues scale by k
            dst.residue[i] = proto.residue[i] * s;
            c[i] = dst.residue[i] / dst.pole[i];  // step-response constant r/p
        }
    }

    double fs = 48000.0, T = 1.0 / 48000.0;
    std::vector<float> buckets;
    int numBuckets = 4096, writeIndex = 0;

    PoleFilter inScaled, outScaled;
    std::array<Cx, PoleFilter::maxPoles> inState {}, outState {}, inC {}, outC {};
    std::array<Cx, PoleFilter::maxPoles> eInT {}, eOutT {}, eInDelta {}, eOutDelta {};
    double cachedScale = -1.0, cachedDelta = -1.0;

    double filterDelay = 0.0;
    double tickRate = 10000.0, timeToTick = 0.0, heldOut = 0.0, leakState = 0.0;
    bool tickParity = false;

    double noiseLevel = 0.0, transferLoss = 0.05, clockBleed = 0.0004, headroom = 0.9;
    circuit::Noise noise;
};

} // namespace haze
