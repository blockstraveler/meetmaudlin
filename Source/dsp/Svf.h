// Topology-preserving-transform state variable filter (A. Simper / Cytomic).
// Safe to modulate at audio rate, which matters here: the BBD anti-alias and
// reconstruction filters track the bucket clock, and the output VCF follows
// the signal envelope.
#pragma once

#include <cmath>

namespace maudlin
{

constexpr double kPi = 3.14159265358979323846;

class Svf
{
public:
    enum class Type { lowpass, highpass, bandpass, lowShelf, highShelf, bell };

    void reset() noexcept { ic1 = ic2 = 0.0; }

    void set (Type type, double freq, double q, double sampleRate, double gainDb = 0.0) noexcept
    {
        const double nyq = 0.49 * sampleRate;
        freq = freq < 10.0 ? 10.0 : (freq > nyq ? nyq : freq);
        double g = std::tan (kPi * freq / sampleRate);
        double k = 1.0 / q;
        const double A = std::pow (10.0, gainDb / 40.0);

        switch (type)
        {
            case Type::lowpass:   m0 = 0.0; m1 = 0.0; m2 = 1.0; break;
            case Type::highpass:  m0 = 1.0; m1 = -k;  m2 = -1.0; break;
            case Type::bandpass:  m0 = 0.0; m1 = 1.0; m2 = 0.0; break;
            case Type::lowShelf:
                g /= std::sqrt (A);
                m0 = 1.0; m1 = k * (A - 1.0); m2 = A * A - 1.0;
                break;
            case Type::highShelf:
                g *= std::sqrt (A);
                m0 = A * A; m1 = k * (1.0 - A) * A; m2 = 1.0 - A * A;
                break;
            case Type::bell:
                k = 1.0 / (q * A);
                m0 = 1.0; m1 = k * (A * A - 1.0); m2 = 0.0;
                break;
        }

        a1 = 1.0 / (1.0 + g * (g + k));
        a2 = g * a1;
        a3 = g * a2;
    }

    inline double process (double v0) noexcept
    {
        const double v3 = v0 - ic2;
        const double v1 = a1 * ic1 + a2 * v3;
        const double v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.0 * v1 - ic1;
        ic2 = 2.0 * v2 - ic2;
        return m0 * v0 + m1 * v1 + m2 * v2;
    }

private:
    double a1 = 0, a2 = 0, a3 = 0, m0 = 0, m1 = 0, m2 = 1;
    double ic1 = 0, ic2 = 0;
};

// 4th-order Butterworth low-pass built from two SVF sections.
class Butterworth4
{
public:
    void reset() noexcept { s1.reset(); s2.reset(); }

    void setCutoff (double freq, double sampleRate) noexcept
    {
        s1.set (Svf::Type::lowpass, freq, 0.54119610, sampleRate);
        s2.set (Svf::Type::lowpass, freq, 1.30656296, sampleRate);
    }

    inline double process (double x) noexcept { return s2.process (s1.process (x)); }

private:
    Svf s1, s2;
};

// One-pole DC blocker / gentle high-pass.
class DcBlocker
{
public:
    void prepare (double sampleRate, double freq = 20.0) noexcept
    {
        R = 1.0 - (2.0 * kPi * freq / sampleRate);
        x1 = y1 = 0.0;
    }

    inline double process (double x) noexcept
    {
        const double y = x - x1 + R * y1;
        x1 = x;
        y1 = y;
        return y;
    }

private:
    double R = 0.999, x1 = 0, y1 = 0;
};

// Small fast PRNG, real-time safe and deterministic per seed.
class Rng
{
public:
    explicit Rng (unsigned int seed = 0x9E3779B9u) noexcept : state (seed ? seed : 1u) {}
    void seed (unsigned int s) noexcept { state = s ? s : 1u; }

    inline unsigned int next() noexcept
    {
        state ^= state << 13;
        state ^= state >> 17;
        state ^= state << 5;
        return state;
    }

    // Uniform in [-1, 1)
    inline double bipolar() noexcept { return (double) next() * (2.0 / 4294967296.0) - 1.0; }
    // Uniform in [0, 1)
    inline double unipolar() noexcept { return (double) next() * (1.0 / 4294967296.0); }

private:
    unsigned int state;
};

inline double onePoleCoeff (double timeSeconds, double sampleRate) noexcept
{
    return timeSeconds <= 0.0 ? 0.0 : std::exp (-1.0 / (timeSeconds * sampleRate));
}

} // namespace maudlin
