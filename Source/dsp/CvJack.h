// The pedal's CV jack and its six internal DIP switches (Programmer's Reference Manual).
//
//   External control mode: switches 3 and 4 ON, 5 and 6 OFF.
//       Switch 1 ON -> CV controls FEED, switch 2 ON -> CV controls TIME (either or both,
//       same CV for both). The CV is summed with the front-panel control: with the knob at
//       minimum, 0..5 V sweeps the whole range.
//   Effect loop mode: switches 1-4 OFF, 5 and 6 ON.
//       SEND (tip) taps the wet signal just after TONE; RETURN (ring) feeds the BBD.
//   Any other arrangement: the jack does nothing.
//
// Factory default: 1 ON, 2 OFF, 3 ON, 4 ON, 5 OFF, 6 OFF (CV controls feedback).
#pragma once

namespace maudlin
{

enum class JackMode { inactive = 0, externalControl = 1, effectLoop = 2 };

struct JackConfig
{
    JackMode mode = JackMode::inactive;
    bool cvToFeed = false;
    bool cvToTime = false;
};

inline constexpr bool kDefaultDips[6] = { true, false, true, true, false, false };

inline JackConfig decodeDips (const bool s[6]) noexcept
{
    JackConfig c;
    if (s[2] && s[3] && ! s[4] && ! s[5])
    {
        c.mode = JackMode::externalControl;
        c.cvToFeed = s[0];
        c.cvToTime = s[1];
    }
    else if (! s[0] && ! s[1] && ! s[2] && ! s[3] && s[4] && s[5])
    {
        c.mode = JackMode::effectLoop;
    }
    return c;
}

// CV is summed with the panel control in normalised (0..1) pot position.
// cv: 0..1 where 1 = 5 V (expression pedal heel-to-toe).
inline double sumCv (double panelNormalised, double cv) noexcept
{
    const double v = panelNormalised + cv;
    return v < 0.0 ? 0.0 : (v > 1.0 ? 1.0 : v);
}

} // namespace maudlin
