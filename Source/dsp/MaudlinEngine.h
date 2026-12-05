// Framework-independent stereo engine. The JUCE processor only maps
// parameters (and host tempo) onto Params and calls process().
#pragma once

#include "Bbd.h"
#include "Stages.h"
#include <cmath>

namespace maudlin
{

enum class StereoMode { linked = 0, wide = 1, pingPong = 2 };
enum class ModDepth { off = 0, light = 1, heavy = 2 };

struct Params
{
    double volume = 0.5;      // 0..1, 0.5 = unity, 1 = +12 dB
    double feed = 0.35;       // 0..1
    double tone = 0.0;        // -1 (bass) .. +1 (treble)
    double mix = 0.5;         // 0 = dry, 1 = wet
    double timeMs = 250.0;    // BBD delay time
    ModDepth mod = ModDepth::off;
    bool heavyComp = false;
    StereoMode stereo = StereoMode::linked;
};

// Effect loop I/O (the pedal's CV jack in "effect loop" mode): the wet signal is
// sent out just after the TONE stage and the return feeds the BBD. Any pointer
// may be null; a null return with active == true means "nothing plugged into the
// return", which (as on the hardware) leaves the delay line with no input.
struct LoopIO
{
    bool active = false;
    float* sendL = nullptr;
    float* sendR = nullptr;
    const float* returnL = nullptr;
    const float* returnR = nullptr;
};

class Engine
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate;

        // Each channel gets slightly different "component values" and seeds,
        // as two hand-built pedals would.
        const double tolerance[2] = { 1.0, 1.035 };
        for (int c = 0; c < 2; ++c)
        {
            auto& ch = chans[c];
            ch.comp.prepare (fs);
            ch.tone.prepare (fs, tolerance[c]);
            ch.bbd.prepare (fs, 0x1234567u + 7919u * (unsigned) c, tolerance[c]);
            ch.vcf.prepare (fs, tolerance[c]);
            ch.mod.prepare (fs, 0xBADC0DEu + 104729u * (unsigned) c);
            ch.dcLoop.prepare (fs, 25.0);
            ch.dcOut.prepare (fs, 15.0);
            ch.fb = 0.0;
            ch.wetOut = 0.0;
        }

        paramSmooth = onePoleCoeff (0.02, fs);
        timeSmooth = onePoleCoeff (0.09, fs); // the time pot / clock VCO lags a little
        first = true;
    }

    void reset() { prepare (fs); }

    void process (float* left, float* right, int numSamples, const Params& p,
                  const LoopIO& loop = {}) noexcept
    {
        if (first)
        {
            sVolume = p.volume; sFeed = p.feed; sTone = p.tone; sMix = p.mix;
            sTime = p.timeMs;
            first = false;
        }

        for (auto& ch : chans)
            ch.comp.setHeavy (p.heavyComp);

        const double modDepth = p.mod == ModDepth::heavy ? 0.075
                              : p.mod == ModDepth::light ? 0.022 : 0.0;
        const bool mono = right == nullptr;
        const bool pingPong = p.stereo == StereoMode::pingPong && ! mono;
        const bool independentMod = p.stereo != StereoMode::linked;

        for (int i = 0; i < numSamples; ++i)
        {
            // Parameter smoothing.
            sVolume = paramSmooth * sVolume + (1.0 - paramSmooth) * p.volume;
            sFeed   = paramSmooth * sFeed   + (1.0 - paramSmooth) * p.feed;
            sMix    = paramSmooth * sMix    + (1.0 - paramSmooth) * p.mix;
            sTone   = paramSmooth * sTone   + (1.0 - paramSmooth) * p.tone;
            sTime   = timeSmooth  * sTime   + (1.0 - timeSmooth)  * p.timeMs;

            if ((i & 31) == 0)
                for (auto& ch : chans)
                    ch.tone.setTone (sTone);

            const double feedGain = feedTaper (sFeed);

            // Random time offset.
            const double m0 = chans[0].mod.process();
            const double m1 = chans[1].mod.process();
            const double modL = m0;
            const double modR = independentMod ? m1 : m0;
            const double tL = sTime * (1.0 + modDepth * modL) * 0.001;
            const double tR = sTime * (1.0 + modDepth * modR) * 0.001;
            chans[0].bbd.setDelaySeconds (tL);
            chans[1].bbd.setDelaySeconds (tR);

            const double inL = left[i];
            const double inR = mono ? inL : (double) right[i];

            // Effect-loop return for each line (mono hosts use the left return for both).
            const double retL = loop.returnL != nullptr ? (double) loop.returnL[i] : 0.0;
            const double retR = loop.returnR != nullptr ? (double) loop.returnR[i] : retL;
            double sendL = 0.0, sendR = 0.0;

            double wetL, wetR;
            if (pingPong)
            {
                // Input enters the left line only; each line's output feeds the other.
                const double monoIn = 0.5 * (inL + inR);
                wetL = runWetPath (chans[0], monoIn, chans[1].fb, loop.active, retL, sendL);
                wetR = runWetPath (chans[1], 0.0, chans[0].fb, loop.active, retR, sendR);
            }
            else
            {
                wetL = runWetPath (chans[0], inL, chans[0].fb, loop.active, retL, sendL);
                wetR = mono ? 0.0 : runWetPath (chans[1], inR, chans[1].fb, loop.active, retR, sendR);
            }

            if (loop.sendL != nullptr) loop.sendL[i] = (float) sendL;
            if (loop.sendR != nullptr) loop.sendR[i] = (float) (mono ? sendL : sendR);

            chans[0].fb = softClip (wetL * feedGain);
            chans[1].fb = softClip (wetR * feedGain);

            // Mix (equal-power) and volume.
            const double dryG = std::cos (0.5 * kPi * sMix);
            const double wetG = std::sin (0.5 * kPi * sMix);
            const double vol = volumeGain (sVolume);

            left[i] = (float) ((inL * dryG + chans[0].dcOut.process (wetL) * wetG) * vol);
            if (! mono)
                right[i] = (float) ((inR * dryG + chans[1].dcOut.process (wetR) * wetG) * vol);
        }
    }

    // 0..1 knob -> linear gain. 0.5 = unity, 1.0 = +12 dB ("plenty of output volume").
    static double volumeGain (double v) noexcept { return 4.0 * v * v; }

    // Feedback pot: up to slightly past unity loop gain so the delay can be pushed
    // into self-oscillation, which the compressor and soft clip keep bounded.
    static double feedTaper (double f) noexcept { return 1.18 * std::pow (f, 1.3); }

    double getClockHz (int channel) const noexcept { return chans[channel & 1].bbd.getClockHz(); }

private:
    struct Channel
    {
        JfetCompressor comp;
        ToneStage tone;
        MN3205 bbd;
        EnvelopeVcf vcf;
        RandomModulator mod;
        DcBlocker dcLoop, dcOut;
        double fb = 0.0;
        double wetOut = 0.0;
    };

    static inline double runWetPath (Channel& ch, double in, double fb,
                                     bool loopActive, double loopReturn, double& loopSend) noexcept
    {
        double x = ch.comp.process (in + fb);
        x = ch.tone.process (x);
        loopSend = x;
        if (loopActive)
            x = loopReturn;
        double y = ch.bbd.process (x);
        y = ch.vcf.process (y);
        y = ch.dcLoop.process (y);
        ch.wetOut = y;
        return y;
    }

    Channel chans[2];
    double fs = 48000.0;
    double paramSmooth = 0.0, timeSmooth = 0.0;
    double sVolume = 0.5, sFeed = 0.0, sTone = 0.0, sMix = 0.5, sTime = 250.0;
    bool first = true;
};

} // namespace maudlin
