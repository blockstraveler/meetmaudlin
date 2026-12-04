// Panasonic MN3205 bucket-brigade delay model.
//
// The MN3205 is a 4096-stage BBD. Driven by a two-phase clock at f_clk it
// delays by  t = N / (2 * f_clk), i.e. it holds N/2 = 2048 analogue samples
// taken at the clock rate. To reach the pedal's 50..500 ms range the clock
// runs from ~41 kHz down to ~4.1 kHz, so long delays are sampled at only a
// few kHz: that is where the dark, aliased, lo-fi character comes from.
//
// What is modelled:
//  - a true clocked sampler: the analogue input is sampled at clock ticks
//    that fall between host samples (fractional-time interpolation), held in a
//    2048-cell bucket ring, and read out at the clock rate;
//  - a first-order hold at the output, followed by a reconstruction filter;
//  - 4th-order anti-alias and reconstruction filters whose cutoff follows the
//    clock (capped at a fixed analogue maximum), so short delays are fairly
//    full-range and long ones get dark;
//  - charge-transfer inefficiency: each transfer leaves a little charge
//    behind, which smears (low-passes) the signal in proportion to the
//    number of transfers, in the bucket-sample domain;
//  - input-stage soft saturation with slight asymmetry;
//  - bucket hiss and a trace of clock feedthrough.
#pragma once

#include "Svf.h"
#include <array>
#include <cmath>

namespace maudlin
{

class MN3205
{
public:
    static constexpr int kStages = 4096;
    static constexpr int kCells = kStages / 2; // samples held at the clock rate

    // Clock limits used by the model. The datasheet range is 10..100 kHz; the
    // pedal under-clocks it to reach 500 ms. We allow 20 ms .. 1 s so tempo
    // sync has some room.
    static constexpr double kMinDelay = 0.020;
    static constexpr double kMaxDelay = 1.000;

    struct Character
    {
        double maxFilterHz = 5800.0; // analogue ceiling of the AA / recon filters
        double filterTrack = 0.42;   // AA / recon cutoff as a fraction of f_clk
        double ctiSmear = 0.22;      // charge-transfer-inefficiency smear (0..~0.5)
        double hiss = 0.0005;        // per-bucket noise amplitude
        double feedthrough = 0.003;  // clock feedthrough amplitude before recon filter
        double drive = 0.85;         // input stage drive into soft clip
    };

    void prepare (double sampleRate, unsigned int seed, double tolerance = 1.0) noexcept
    {
        fs = sampleRate;
        rng.seed (seed);
        tol = tolerance;
        reset();
    }

    void setCharacter (const Character& c) noexcept { character = c; }

    void reset() noexcept
    {
        cells.fill (0.0);
        writePos = 0;
        phase = 0.0;
        prevIn = 0.0;
        outPrev = outCur = 0.0;
        cti = 0.0;
        aa.reset();
        rec.reset();
        filterCountdown = 0;
        clockHz = kStages / (2.0 * 0.25);
    }

    void setDelaySeconds (double seconds) noexcept
    {
        seconds = seconds < kMinDelay ? kMinDelay : (seconds > kMaxDelay ? kMaxDelay : seconds);
        clockHz = (double) kStages / (2.0 * seconds);
    }

    double getClockHz() const noexcept { return clockHz; }

    inline double process (double x) noexcept
    {
        if (--filterCountdown <= 0)
            updateFilters();

        // Input buffer / anti-alias filter, then the BBD input stage.
        double xin = saturate (aa.process (x));

        const double step = clockHz / fs; // clock periods per host sample
        phase += step;

        while (phase >= 1.0)
        {
            phase -= 1.0;

            // Where inside the host interval the tick fell (0 = previous sample, 1 = this one).
            const double tau = 1.0 - phase / step;
            const double sampled = prevIn + (xin - prevIn) * tau;

            // Charge-transfer inefficiency: a little of the previous packet's charge
            // stays behind and mixes into the next one.
            cti = sampled + character.ctiSmear * (cti - sampled);

            const double leaving = cells[(size_t) writePos];
            cells[(size_t) writePos] = cti + character.hiss * rng.bipolar();
            if (++writePos == kCells)
                writePos = 0;

            outPrev = outCur;
            outCur = leaving;
        }

        prevIn = xin;

        // First-order hold between output packets; phase is the clock phase since the last tick.
        double y = outPrev + (outCur - outPrev) * phase;

        // Clock feedthrough, only when it can be represented without aliasing.
        if (clockHz < 0.45 * fs)
            y += character.feedthrough * std::sin (2.0 * kPi * phase);

        return rec.process (y);
    }

private:
    void updateFilters() noexcept
    {
        filterCountdown = 16;
        double fc = character.filterTrack * clockHz;
        const double ceiling = character.maxFilterHz * tol;
        if (fc > ceiling) fc = ceiling;
        if (fc > 0.45 * fs) fc = 0.45 * fs;
        if (fc < 150.0) fc = 150.0;
        aa.setCutoff (fc, fs);
        rec.setCutoff (fc, fs);
    }

    inline double saturate (double x) const noexcept
    {
        // Asymmetric soft clip with unity small-signal gain.
        constexpr double bias = 0.08;
        const double d = character.drive;
        const double norm = 1.0 / (d * (1.0 - std::tanh (bias) * std::tanh (bias)));
        return (std::tanh (d * x + bias) - std::tanh (bias)) * norm;
    }

    std::array<double, kCells> cells {};
    int writePos = 0;
    double fs = 48000.0;
    double clockHz = 8192.0;
    double phase = 0.0;
    double prevIn = 0.0;
    double outPrev = 0.0, outCur = 0.0;
    double cti = 0.0;
    double tol = 1.0;
    int filterCountdown = 0;
    Butterworth4 aa, rec;
    Character character;
    Rng rng;
};

} // namespace maudlin
