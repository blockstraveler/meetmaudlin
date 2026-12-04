// Headless checks of the DSP engine (no JUCE needed).
//   c++ -std=c++17 -O2 -I Source tests/EngineTests.cpp -o engine_tests && ./engine_tests
#include "dsp/MaudlinEngine.h"
#include "dsp/Tempo.h"

#include <cmath>
#include <cstdio>
#include <vector>

using namespace maudlin;

static int failures = 0;
#define CHECK(cond, ...) do { if (! (cond)) { ++failures; std::printf ("FAIL: " __VA_ARGS__); std::printf ("\n"); } \
                              else { std::printf ("ok:   " __VA_ARGS__); std::printf ("\n"); } } while (0)

struct Render
{
    std::vector<float> l, r;
};

static Render render (double fs, const Params& p, int seconds, bool impulse, float level = 0.5f)
{
    Engine e;
    e.prepare (fs);
    const int n = (int) (fs * seconds);
    Render out { std::vector<float> ((size_t) n, 0.0f), std::vector<float> ((size_t) n, 0.0f) };
    if (impulse)
    {
        // A short 2 ms burst rather than a single sample (the BBD is band-limited).
        const int len = (int) (0.002 * fs);
        for (int i = 0; i < len; ++i)
        {
            const float w = level * (float) std::sin (kPi * i / len);
            out.l[(size_t) i + 100] = w;
            out.r[(size_t) i + 100] = w;
        }
    }
    const int block = 256;
    for (int i = 0; i < n; i += block)
    {
        const int len = std::min (block, n - i);
        e.process (out.l.data() + i, out.r.data() + i, len, p);
    }
    return out;
}

static double rms (const std::vector<float>& x, size_t a, size_t b)
{
    double s = 0;
    for (size_t i = a; i < b && i < x.size(); ++i) s += (double) x[i] * x[i];
    return std::sqrt (s / (double) (b - a));
}

static bool finite (const std::vector<float>& x)
{
    for (float v : x) if (! std::isfinite (v)) return false;
    return true;
}

static size_t peakIndex (const std::vector<float>& x, size_t a, size_t b)
{
    size_t best = a; float bv = 0;
    for (size_t i = a; i < b && i < x.size(); ++i)
        if (std::abs (x[i]) > bv) { bv = std::abs (x[i]); best = i; }
    return best;
}

int main()
{
    for (double fs : { 44100.0, 48000.0, 96000.0 })
    {
        for (double t : { 50.0, 120.0, 250.0, 500.0 })
        {
            Params p; p.mix = 1.0; p.feed = 0.0; p.timeMs = t;
            auto r = render (fs, p, 2, true);
            const size_t start = 100 + (size_t) (0.010 * fs);
            const size_t pk = peakIndex (r.l, start, r.l.size());
            const double ms = (double) (pk - 100) / fs * 1000.0;
            // Allow a few ms for filter group delay (long delays have low cutoffs).
            CHECK (std::abs (ms - t) < 0.03 * t + 3.0, "fs=%g time=%gms echo at %.2fms", fs, t, ms);
        }
    }

    // Echoes should decay at moderate feedback.
    {
        Params p; p.mix = 1.0; p.feed = 0.45; p.timeMs = 150;
        auto r = render (48000, p, 8, true);
        const double early = rms (r.l, 0, 48000);
        const double late = rms (r.l, 48000 * 6, 48000 * 8);
        CHECK (finite (r.l) && late < early * 0.05, "feed 0.45 decays (early %.4g, late %.4g)", early, late);
    }

    // Full feedback self-oscillates but stays bounded.
    for (int comp = 0; comp < 2; ++comp)
        for (double tone : { -1.0, 0.0, 1.0 })
        {
            Params p; p.mix = 1.0; p.feed = 1.0; p.timeMs = 300; p.tone = tone; p.heavyComp = comp == 1;
            p.mod = ModDepth::heavy;
            auto r = render (48000, p, 20, true);
            float mx = 0; for (float v : r.l) mx = std::max (mx, std::abs (v));
            const double late = rms (r.l, 48000 * 18, 48000 * 20);
            CHECK (finite (r.l) && mx < 4.0f && late > 0.01,
                   "feed 1.0 comp=%d tone=%+.0f oscillates, bounded (peak %.3f, late rms %.3f)", comp, tone, mx, late);
        }

    // Silence in -> near silence out (the VCF should gate BBD hiss).
    {
        Params p; p.mix = 1.0; p.feed = 0.5; p.timeMs = 400;
        auto r = render (48000, p, 4, false);
        const double n = rms (r.l, 48000, 48000 * 4);
        CHECK (n < 0.001, "idle noise floor %.1f dBFS", 20 * std::log10 (n + 1e-12));
    }

    // Ping-pong: first echo on the left only, second echo on the right.
    {
        Params p; p.mix = 1.0; p.feed = 0.6; p.timeMs = 200; p.stereo = StereoMode::pingPong;
        auto r = render (48000, p, 2, true);
        const size_t e1a = 100 + 9600 - 1200, e1b = 100 + 9600 + 1200;
        const size_t e2a = 100 + 19200 - 1200, e2b = 100 + 19200 + 1200;
        CHECK (rms (r.l, e1a, e1b) > 4 * rms (r.r, e1a, e1b), "ping-pong first repeat is left");
        CHECK (rms (r.r, e2a, e2b) > 4 * rms (r.l, e2a, e2b), "ping-pong second repeat is right");
    }

    // Dry passthrough at mix 0 and unity volume.
    {
        Params p; p.mix = 0.0; p.volume = 0.5;
        Engine e; e.prepare (48000);
        std::vector<float> l (4800), r (4800);
        for (size_t i = 0; i < l.size(); ++i) l[i] = r[i] = (float) std::sin (0.05 * (double) i) * 0.3f;
        auto ref = l;
        e.process (l.data(), r.data(), (int) l.size(), p);
        double err = 0; for (size_t i = 0; i < l.size(); ++i) err = std::max (err, (double) std::abs (l[i] - ref[i]));
        CHECK (err < 1e-5, "mix 0 is clean dry (max err %.2g)", err);
    }

    // Tempo sync helper.
    {
        CHECK (std::abs (syncedDelayMs (120.0, 1.0) - 500.0) < 1e-9, "1/4 @120 = 500 ms");
        CHECK (std::abs (syncedDelayMs (120.0, 0.75) - 375.0) < 1e-9, "1/8D @120 = 375 ms");
        CHECK (std::abs (syncedDelayMs (60.0, 2.0) - 1000.0) < 1e-9, "1/2 @60 = 1000 ms");
        CHECK (std::abs (syncedDelayMs (40.0, 2.0) - 750.0) < 1e-9, "1/2 @40 folds to 750 ms");
        CHECK (std::abs (syncedDelayMs (200.0, 0.125) - 37.5) < 1e-9, "1/32 @200 = 37.5 ms");
        CHECK (std::abs (syncedDelayMs (300.0, 0.0625) - 25.0) < 1e-9, "1/64 @300 = 25 ms");
    }

    std::printf ("\n%s (%d failure%s)\n", failures ? "FAILED" : "PASSED", failures, failures == 1 ? "" : "s");
    return failures ? 1 : 0;
}
