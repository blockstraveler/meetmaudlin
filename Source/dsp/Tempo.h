#pragma once

#include "Bbd.h"

namespace maudlin
{

struct SyncDivision
{
    const char* name;
    double beats; // in quarter notes
};

inline constexpr SyncDivision kDivisions[] = {
    { "1/64",  0.0625 },
    { "1/32T", 1.0 / 12.0 },
    { "1/32",  0.125 },
    { "1/16T", 1.0 / 6.0 },
    { "1/32D", 0.1875 },
    { "1/16",  0.25 },
    { "1/8T",  1.0 / 3.0 },
    { "1/16D", 0.375 },
    { "1/8",   0.5 },
    { "1/4T",  2.0 / 3.0 },
    { "1/8D",  0.75 },
    { "1/4",   1.0 },
    { "1/2T",  4.0 / 3.0 },
    { "1/4D",  1.5 },
    { "1/2",   2.0 },
};

inline constexpr int kNumDivisions = (int) (sizeof (kDivisions) / sizeof (kDivisions[0]));
inline constexpr int kDefaultDivision = 10; // 1/8D

// Delay time for a note value at a tempo. Values the MN3205 model can't reach
// (20 ms .. 1 s) are folded by octaves, so the echo stays on the grid
// (e.g. a half note at 40 BPM plays as a quarter note).
inline double syncedDelayMs (double bpm, double beats) noexcept
{
    if (bpm <= 0.0)
        bpm = 120.0;
    double ms = 60000.0 / bpm * beats;
    const double lo = MN3205::kMinDelay * 1000.0;
    const double hi = MN3205::kMaxDelay * 1000.0;
    for (int i = 0; i < 16 && ms > hi; ++i) ms *= 0.5;
    for (int i = 0; i < 16 && ms < lo; ++i) ms *= 2.0;
    return ms;
}

} // namespace maudlin
