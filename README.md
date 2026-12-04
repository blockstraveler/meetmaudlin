# Maudlin: stereo MN3205 analogue delay (VST3 / AU)

A stereo plugin for macOS modelled on the Fairfield Circuitry *Meet Maude* analogue delay
pedal, with optional tempo sync. The delay line is a model of the Panasonic **MN3205**
4096-stage bucket-brigade chip.

*Not affiliated with or endorsed by Fairfield Circuitry. The name is used only to describe
what the plugin is modelled on.*

![UI](docs/ui.png)

## Controls

| Control | Pedal equivalent | What it does |
|---|---|---|
| **Volume** | VOLUME | Output level, -inf to +12 dB (unity at 12 o'clock) |
| **Feed** | FEED | Feedback amount. The delay self-oscillates from about 60–95 % depending on Tone; the compressor and loop soft clipping keep it bounded |
| **Tone** | TONE | Bass (CCW) / treble (CW) balance inside the feedback loop. At the centre there's a slight low-mid dip. Moving away from centre also lowers the feedback threshold, as on the pedal |
| **Mix** | MIX | Dry/wet, equal-power. The dry path is never compressed |
| **Time** | TIME | 50–500 ms. Changing it re-clocks the BBD, so you get pitch-bend sweeps |
| **M** switch | M | Random delay-time modulation: 0 off, 1 light, 2 heavy |
| **C** switch | C | Compression: 0 light, 1 heavy |
| **Sync** + Division | (new) | Locks delay time to host tempo, from 1/64 to 1/2 (with dotted and triplet values) |
| **Stereo** | (new) | *Linked*: two matched delays. *Wide*: each side has its own random modulation. *Ping-Pong*: repeats alternate L/R |

Click the upper half of a toggle to move it up and the lower half to move it down.
Double-click Tone to centre it. Every control is host-automatable, which covers what the
pedal's CV jack does (expression control of feed and time).

## The model

The signal flow matches the pedal's block diagram:

```
IN ─┬───────────────────────────────────────────── dry ─► MIX ─► VOLUME ─► OUT
    └─► (+) ─► JFET COMP ─► TONE ─► MN3205 BBD ─► VCF ─┬─ wet ─►
         ▲                                             │
         └──────────────── FEEDBACK ◄──────────────────┘
```

- **MN3205 BBD** (`Source/dsp/Bbd.h`): a clocked sampler with 2048 cells (4096 stages,
  two-phase clock). Delay = 4096 / (2·f_clk), so 50 ms runs at ~41 kHz and 500 ms at ~4.1 kHz.
  At long delays the low clock rate makes the repeats dark and aliased, as on the hardware.
  Clock ticks fall between host samples and are interpolated in fractional time. The model
  also covers:
  - anti-alias and reconstruction filters (4th order) that track the clock, capped at 5.8 kHz
  - charge-transfer-inefficiency smear
  - asymmetric soft saturation at the input stage
  - bucket hiss and a trace of clock whine
- **JFET feedback compressor** (`Stages.h`): gain set by the envelope of its own output,
  with a little even-order colour as it compresses. It processes the input and the feedback,
  not the dry signal.
- **Tone**: low shelf, high shelf and a low-mid bell, inside the loop.
- **VCF**: an envelope-controlled low-pass on the BBD output. It opens on loud signals and
  closes as they fade. This gates the hiss and makes each repeat darker than the last.
- **Random modulation**: random offsets at irregular intervals, slewed so they don't click.
  Light is about ±2 % of the delay time, heavy about ±7.5 %.
- **Stereo**: the two channels have slightly different "component values" and noise seeds,
  like two hand-built units.

With **Sync** on, note values the MN3205 model can't reach (outside 20 ms–1 s) are moved by
octaves until they fit, so the echo stays on the grid. For example, a 1/2 note at 40 BPM plays
as a 1/4 note.

## Building

You need CMake ≥ 3.22 and Xcode (macOS 10.13+ target). JUCE 8.0.9 is downloaded
automatically during configure.

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
```

```bash
cmake --build build --config Release -j
```

This builds a universal (arm64 + x86_64) binary. The plugins end up in:

- `build/Maudlin_artefacts/Release/VST3/Maudlin.vst3` → copy to `~/Library/Audio/Plug-Ins/VST3/`
- `build/Maudlin_artefacts/Release/AU/Maudlin.component` → copy to `~/Library/Audio/Plug-Ins/Components/`

Options:
- `-DMAUDLIN_BUILD_STANDALONE=ON` also builds a standalone app.
- `-DFETCHCONTENT_SOURCE_DIR_JUCE=/path/to/JUCE` uses a local JUCE checkout.

DSP tests (no JUCE needed): `ctest --test-dir build`. They check echo timing at 44.1/48/96 kHz,
decay, bounded self-oscillation, the idle noise floor, ping-pong routing, a clean dry path and
sync math.

The GitHub Actions workflow (`.github/workflows/build-macos.yml`) builds universal binaries,
runs the tests, `auval` and `pluginval`, and uploads zipped VST3/AU artifacts. The CI builds
are only ad-hoc signed. For distribution, sign with a Developer ID and notarize.

## Not modelled

- The pedal's internal FX loop insert and CV-routing DIP switches. Use host automation or
  modulation instead.
