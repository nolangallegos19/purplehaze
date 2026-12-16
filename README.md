# Purple Haze

A circuit-modeled bucket-brigade (analog) delay for vocals, by Nolan Audio. VST3 + AU + Standalone, built with JUCE 8.

![Purple Haze](docs/screenshot.png)

## What's modeled

Instead of a digital delay line with a filter on it, Purple Haze simulates the parts of an analog BBD delay:

| Stage | Circuit | How it's solved |
|---|---|---|
| Preamp / Drive | Op-amp gain into an RC with antiparallel 1N4148 diodes | Trapezoidal ODE + Newton-Raphson, 2x oversampled |
| Compander | NE570-style 2:1 compressor before the chip, 1:2 expander after, 10k x 1uF rectifiers | Rectifier RC per sample (Age mismatches the caps so repeats "breathe") |
| Anti-alias + reconstruction filters | Two unity-gain Sallen-Key sections + RC per side (10k / 11k, E-series caps) | Exact pole/residue integration at the chip's clock instants (Holters & Parker, DAFx-18); the filters track the clock |
| Bucket chain | 1024 to 8192 MOS buckets clocked by a VCO | Simulated at its own clock rate, with charge limit, transfer loss, hiss and clock bleed |
| Regeneration | Inverting op-amp with diodes across the feedback resistor | Newton-Raphson; lets Feedback go past 100% into controlled self-oscillation |
| Wow / flutter | Clock VCO swept by LFOs and slow random drift | Pitch wobble and time-change swoops come out of the clock, as in hardware |

Long delays slow the clock, so they get darker and grittier, just like the real chips. More buckets = brighter.

## Controls

Time (ms or synced note, 20 ms to 2.5 s), Feedback (0-115%), Mix, Drive, Tone, Low Cut, Wobble, Flutter, Age, Duck (repeats dip under the vocal), Width, Output, Mode (Stereo / Wide / Ping-Pong), Buckets (1024 / 2048 / 4096 / 8192). 26 factory presets.

## Build

```sh
cmake -B build -DCMAKE_BUILD_TYPE=Release            # add -DJUCE_DIR=/path/to/JUCE to reuse a checkout
cmake --build build --config Release --target PurpleHaze_VST3 PurpleHaze_AU
```

Tests: configure with `-DHAZE_BUILD_TESTS=ON`, build `HazeTests`, run it (`--only circuit|engine|presets|ui|bench`).
