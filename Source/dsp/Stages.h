// The analogue stages around the BBD, following the pedal's block diagram:
//
//   IN ─┬─────────────────────────────────────────────── dry ──► MIX ─► VOLUME ─► OUT
//       └─► (+) ─► COMPRESSOR ─► TONE ─► BBD ─► VCF ─┬── wet ──►
//            ▲                                       │
//            └────────────── FEEDBACK ◄──────────────┘
#pragma once

#include "Svf.h"
#include <cmath>

namespace maudlin
{

// Discrete JFET feedback compressor. Feedback topology: the gain cell is driven
// by the envelope of its own output, which gives the soft, program-dependent
// knee of a JFET leveller. The JFET also adds a little even-order colour as it
// is pinched off. Switch C: 0 = light, 1 = heavy.
class JfetCompressor
{
public:
    void prepare (double sampleRate) noexcept
    {
        fs = sampleRate;
        env = 0.0;
        gain = 1.0;
        setHeavy (false);
    }

    void setHeavy (bool heavy) noexcept
    {
        if (heavy)
        {
            threshold = 0.04; ratioK = 14.0; makeup = 1.35;
            att = onePoleCoeff (0.002, fs); rel = onePoleCoeff (0.25, fs);
        }
        else
        {
            threshold = 0.12; ratioK = 3.0; makeup = 1.05;
            att = onePoleCoeff (0.004, fs); rel = onePoleCoeff (0.15, fs);
        }
    }

    inline double process (double x) noexcept
    {
        double y = x * gain;
        // JFET channel non-linearity grows with gain reduction.
        y += 0.12 * (1.0 - gain) * y * std::abs (y);

        const double rect = std::abs (y);
        env = rect > env ? att * env + (1.0 - att) * rect
                         : rel * env + (1.0 - rel) * rect;

        const double over = env - threshold;
        gain = over > 0.0 ? 1.0 / (1.0 + ratioK * over) : 1.0;
        return y * makeup;
    }

    double getGainReduction() const noexcept { return gain; }

private:
    double fs = 48000.0, env = 0.0, gain = 1.0;
    double threshold = 0.1, ratioK = 3.0, makeup = 1.0, att = 0.0, rel = 0.0;
};

// Tone: bass/treble balance. Counter-clockwise accentuates lows, clockwise
// accentuates highs; at the centre there is a slight dip in the low mids.
// Because the stage sits inside the feedback loop, moving away from centre
// raises the loop gain in the boosted band, so the delay goes into feedback
// sooner, just like the pedal.
class ToneStage
{
public:
    void prepare (double sampleRate, double tolerance = 1.0) noexcept
    {
        fs = sampleRate;
        tol = tolerance;
        lo.reset(); hi.reset(); mid.reset();
        current = 999.0;
        setTone (0.0);
    }

    // tone in [-1, 1]
    void setTone (double tone) noexcept
    {
        if (std::abs (tone - current) < 1.0e-4)
            return;
        current = tone;

        const double a = std::abs (tone);
        lo.set (Svf::Type::lowShelf, 200.0 * tol, 0.6, fs, -4.0 * tone + 0.5 * a);
        hi.set (Svf::Type::highShelf, 1300.0 * tol, 0.6, fs, 10.0 * tone + 2.5 * a);
        mid.set (Svf::Type::bell, 450.0 * tol, 0.8, fs, -3.0 * (1.0 - a));
    }

    inline double process (double x) noexcept { return mid.process (hi.process (lo.process (x))); }

private:
    double fs = 48000.0, tol = 1.0, current = 999.0;
    Svf lo, hi, mid;
};

// Output VCF: an envelope-controlled low-pass that opens with loud signals and
// closes as they decay. It gates BBD hiss when you stop playing and makes each
// repeat a little darker than the last.
class EnvelopeVcf
{
public:
    void prepare (double sampleRate, double tolerance = 1.0) noexcept
    {
        fs = sampleRate;
        tol = tolerance;
        att = onePoleCoeff (0.0015, fs);
        rel = onePoleCoeff (0.09, fs);
        env = 0.0;
        countdown = 0;
        filter.reset();
    }

    inline double process (double x) noexcept
    {
        const double rect = std::abs (x);
        env = rect > env ? att * env + (1.0 - att) * rect
                         : rel * env + (1.0 - rel) * rect;

        if (--countdown <= 0)
        {
            countdown = 8;
            // Map -60 dB .. -12 dB of envelope onto the cutoff sweep.
            const double db = 20.0 * std::log10 (env + 1.0e-9);
            double t = (db + 60.0) / 48.0;
            t = t < 0.0 ? 0.0 : (t > 1.0 ? 1.0 : t);
            const double fc = kMinHz * tol * std::pow (kMaxHz / kMinHz, t);
            filter.set (Svf::Type::lowpass, fc, 0.65, fs);
        }

        return filter.process (x);
    }

private:
    static constexpr double kMinHz = 220.0;
    static constexpr double kMaxHz = 11000.0;
    double fs = 48000.0, tol = 1.0, env = 0.0, att = 0.0, rel = 0.0;
    int countdown = 0;
    Svf filter;
};

// Random delay-time modulation: an offset that jumps up or down at irregular
// intervals, slewed like an imperfect reel-to-reel motor settling to a new speed.
class RandomModulator
{
public:
    void prepare (double sampleRate, unsigned int seed) noexcept
    {
        fs = sampleRate;
        rng.seed (seed);
        slew1 = onePoleCoeff (0.045, fs);
        slew2 = onePoleCoeff (0.070, fs);
        target = s1 = s2 = 0.0;
        countdown = 0;
    }

    // Returns a smoothed random value in roughly [-1, 1].
    inline double process() noexcept
    {
        if (--countdown <= 0)
        {
            target = rng.bipolar();
            countdown = (int) (fs * (0.07 + 0.38 * rng.unipolar()));
        }
        s1 = slew1 * s1 + (1.0 - slew1) * target;
        s2 = slew2 * s2 + (1.0 - slew2) * s1;
        return s2;
    }

private:
    double fs = 48000.0, slew1 = 0.0, slew2 = 0.0, target = 0.0, s1 = 0.0, s2 = 0.0;
    int countdown = 0;
    Rng rng;
};

inline double softClip (double x) noexcept
{
    // Smooth limiter used in the feedback path; ~unity below 0.5.
    return std::tanh (x);
}

} // namespace maudlin
