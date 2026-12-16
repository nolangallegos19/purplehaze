#pragma once

// Component-level models of the analog stages in a bucket-brigade delay.
// Each block is solved from its circuit equation (Kirchhoff + the Shockley
// diode law) rather than approximated with a "sounds like" curve.

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace haze::circuit
{

/** Silicon small-signal diode (1N4148-like). */
struct Diode
{
    static constexpr double Is = 2.52e-9;            // saturation current (A)
    static constexpr double nVt = 1.752 * 0.02585;   // ideality * thermal voltage (V)
};

//==============================================================================
/** Input preamp clipper: series resistor into a capacitor shunted by two
    antiparallel diodes.

        vin --R--+-- v
                 |
                 C   D1 (fwd) D2 (rev)
                 |
                GND

    KCL at v:  C dv/dt = (vin - v)/R - 2 Is sinh(v / nVt)
    Discretised with the trapezoidal rule and solved per sample with damped
    Newton-Raphson. */
class DiodeClipper
{
public:
    void prepare (double sampleRate)
    {
        h = 1.0 / sampleRate;
        reset();
    }

    void reset() { v = 0.0; fPrev = 0.0; vinPrev = 0.0; }

    /** R and C set the corner of the RC (default 2.2k / 10n = 7.2 kHz). */
    void setComponents (double resistance, double capacitance) { R = resistance; C = capacitance; }

    double process (double vin)
    {
        const double a = 1.0 / (R * C);
        const double b = 2.0 * Diode::Is / C;
        const double inv = 1.0 / Diode::nVt;
        const double k = 0.5 * h;

        // f(v) = a (vin - v) - b sinh(v / nVt)
        const double rhs = v + k * fPrev;   // known part of the trapezoid
        double x = v;                       // initial guess: last solution

        for (int it = 0; it < 12; ++it)
        {
            const double arg = std::clamp (x * inv, -40.0, 40.0);
            const double sh = std::sinh (arg), ch = std::cosh (arg);
            const double f = a * (vin - x) - b * sh;
            const double F = x - k * f - rhs;
            const double dF = 1.0 + k * (a + b * ch * inv);
            double step = F / dF;
            step = std::clamp (step, -0.1, 0.1);   // damping keeps sinh() from overshooting
            x -= step;
            if (std::abs (step) < 1.0e-9)
                break;
        }

        v = x;
        const double arg = std::clamp (v * inv, -40.0, 40.0);
        fPrev = a * (vin - v) - b * std::sinh (arg);
        vinPrev = vin;
        return v;
    }

private:
    double R = 2200.0, C = 10.0e-9, h = 1.0 / 96000.0;
    double v = 0.0, fPrev = 0.0, vinPrev = 0.0;
};

//==============================================================================
/** Feedback-loop limiter: an inverting op-amp stage whose feedback resistor
    is shunted by antiparallel diodes (memoryless).

        vin/Rin = vout/Rf + 2 Is sinh(vout / nVt)      (magnitudes)

    Rf/Rin is the regeneration gain. Below ~0.3 V the diodes are off and the
    stage is a clean gain; above that the diodes take over, which is what lets
    the delay self-oscillate without blowing up. */
class DiodeLimiter
{
public:
    void reset() { last = 0.0; }

    double process (double vin, double gain)
    {
        constexpr double Rin = 10000.0;
        if (gain <= 1.0e-6)
        {
            last = 0.0;
            return 0.0;
        }

        const double Rf = gain * Rin;
        const double i = vin / Rin;
        const double inv = 1.0 / Diode::nVt;
        double x = last;

        for (int it = 0; it < 16; ++it)
        {
            const double arg = std::clamp (x * inv, -40.0, 40.0);
            const double g = x / Rf + 2.0 * Diode::Is * std::sinh (arg) - i;
            const double dg = 1.0 / Rf + 2.0 * Diode::Is * inv * std::cosh (arg);
            double step = g / dg;
            step = std::clamp (step, -0.2, 0.2);
            x -= step;
            if (std::abs (step) < 1.0e-10)
                break;
        }

        last = x;
        return x;
    }

private:
    double last = 0.0;
};

//==============================================================================
/** One half of an NE570-style compander. The detector is a full-wave
    rectifier into an RC (10k internal resistor * external Crect), which is
    what gives analog delays their slow "breathing" on transients.

    Compressor (2:1): the gain cell sits in the op-amp feedback path, so the
    rectifier senses the *output*: G = Vref / avg|out|.
    Expander (1:2): the rectifier senses the input: G = avg|in| / Vref. */
class CompanderCell
{
public:
    void prepare (double sampleRate, double rectifierCap)
    {
        fs = sampleRate;
        setCap (rectifierCap);
        reset();
    }

    void setCap (double rectifierCap)
    {
        const double tau = 10000.0 * rectifierCap;
        coeff = 1.0 - std::exp (-1.0 / (tau * fs));
    }

    void reset() { env = vref * 0.6366; }

    double compress (double x)
    {
        const double g = vref / std::max (env, vref * 0.01);   // max +40 dB
        const double y = x * g;
        env += coeff * (std::abs (y) - env);
        return y;
    }

    double expand (double x)
    {
        env += coeff * (std::abs (x) - env);
        return x * (env / vref);
    }

    /** 0 dB point, in rectified-average volts. */
    double vref = 0.2;

private:
    double fs = 48000.0, coeff = 0.002, env = 0.1;
};

//==============================================================================
/** Topology-preserving transform of an analog state-variable filter
    (bilinear integrators), used for the op-amp tone and low-cut stages. */
class AnalogSvf
{
public:
    void prepare (double sampleRate) { fs = sampleRate; reset(); }
    void reset() { s1 = s2 = 0.0; }

    void set (double cutoffHz, double q)
    {
        cutoffHz = std::clamp (cutoffHz, 5.0, 0.45 * fs);
        g = std::tan (3.14159265358979323846 * cutoffHz / fs);
        k = 1.0 / q;
        a1 = 1.0 / (1.0 + g * (g + k));
    }

    /** Returns low-pass; band and high are available through the refs. */
    double process (double x, double& band, double& high)
    {
        const double v3 = x - s2;
        const double v1 = a1 * (s1 + g * v3);
        const double v2 = s2 + g * v1;
        s1 = 2.0 * v1 - s1;
        s2 = 2.0 * v2 - s2;
        band = v1;
        high = x - k * v1 - v2;
        return v2;
    }

    double lowpass (double x) { double b, h; return process (x, b, h); }
    double highpass (double x) { double b, h; process (x, b, h); return h; }

private:
    double fs = 48000.0, g = 0.1, k = 1.4, a1 = 1.0, s1 = 0.0, s2 = 0.0;
};

//==============================================================================
/** Tiny fast PRNG (xorshift32) for hiss and drift. */
struct Noise
{
    uint32_t state = 0x9e3779b9u;
    void seed (uint32_t s) { state = s ? s : 0x9e3779b9u; }
    float uniform() // [-1, 1)
    {
        state ^= state << 13; state ^= state >> 17; state ^= state << 5;
        return (float) ((int32_t) state) * (1.0f / 2147483648.0f);
    }
    float gaussian() { return (uniform() + uniform() + uniform()) * 0.577f; }
};

} // namespace haze::circuit
