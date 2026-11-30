# Schroeder Reverb: DSP and GUI Verification Handoff

## Purpose

This document describes the current Schroeder Reverb implementation so another
agent can verify its DSP, parameter behavior, stereo handling, GUI, and JUCE
plugin integration. It documents the code as it exists now; it is not a claim
that every behavior has been independently validated.

## Source map

- `modules/schroeder_reverb/dsp/SchroederFilters.h`
  - Comb and allpass preset tables.
  - `FeedbackCombFilter` and `AllpassSection` delay-line implementations.
- `modules/schroeder_reverb/dsp/SchroederReverb.h`
  - Preparation, smoothing, target calculation, and sample-by-sample signal
    flow for the reverb.
- `modules/schroeder_reverb/schroeder_reverb.h/.cpp`
  - JUCE module declaration and module translation unit.
- `source/reverb/ReverbParameters.h`
  - APVTS parameter IDs, choices, ranges, and defaults.
- `source/reverb/SchroederProcessor.h/.cpp`
  - Plugin buses, parameter access, process callback, state serialization, and
    plugin factory.
- `source/reverb/SchroederEditor.h/.cpp`
  - Resizable editor shell.
- `source/reverb/gui/SchroederDiagramComponent.h/.cpp`
  - Embedded APVTS controls, schematic drawing, and live parameter annotations.
- `CMakeLists.txt`
  - `SchroederReverb` VST3 and Standalone target declarations and source wiring.

## Architecture and signal flow

The wet signal is built by four parallel feedback comb filters. Their sum is
multiplied by `0.25`, then passed through four serial allpass sections. Preset
entries equal to zero bypass the corresponding allpass stage. The input is
mixed with the processed wet signal at the end:

```text
                         ┌─ comb 1 ─┐
                         ├─ comb 2 ─┤
Input ──────────────────┼─ comb 3 ─┼─ sum × 0.25 ─ AP1 ─ AP2 ─ AP3 ─ AP4 ─┐
       └── dry bypass ───┴─ comb 4 ─┘                                      ├─ mix ─ output
                                                                          ┘
```

In stereo, the left and right channels have independent delay-line state and
are processed as linked-by-parameter but otherwise separate channels. The
right channel uses fixed delay offsets to decorrelate its reflections. The
plugin accepts matched mono or stereo input/output layouts.

## Equations

### Delay preset scaling

Preset delays are integer samples referenced to 44.1 kHz. Let:

- `d0` be the selected preset delay in samples,
- `s` be the relevant size control (`combScale` or `allpassScale`),
- `fs` be the active sample rate,
- `q = fs / 44100`.

The left-channel base delay target is:

```text
d_base = d0 × s × q
```

The channel delays are:

```text
d_L = d_base
d_R = d_base + 23 × q       (comb)
d_R = d_base + 11 × q       (allpass)
```

DelayLine accepts a floating-point delay, so these values may be fractional and
are interpolated linearly. Displayed milliseconds are calculated as:

```text
delay_ms = delay_samples × 1000 / fs
```

### Feedback comb filters

The implementation uses separate delay lines for delayed input and delayed
output. For each comb and channel:

```text
x_d[n] = x[n - d]
y_d[n] = y[n - d]
y[n]   = x_d[n] + g × y_d[n]
```

The two delay-line states are implemented in `FeedbackCombFilter::processSample`:

```cpp
const float delayedInput = inputLine.popSample (0, delaySamples);
const float delayedOutput = outputLine.popSample (0, delaySamples);
const float output = delayedInput + feedback * delayedOutput;
inputLine.pushSample (0, input);
outputLine.pushSample (0, output);
return output;
```

The selected `combDecay` is interpreted as a T60 in seconds. For a delay of
`d` samples at sample rate `fs`, the number of delay traversals in `T60` seconds
is `fs × T60 / d`. The target feedback gain that attenuates the repeated signal
by 60 dB after that duration is:

```text
g ^ (fs × T60 / d) = 10 ^ (-60 / 20) = 10 ^ (-3)
g = 10 ^ (-3 × d / (fs × T60))
```

The implementation calculates `g` per channel using that channel's effective
delay (including the right-channel decorrelation offset), then clamps it:

```cpp
feedback = clamp (pow (10.0f, -3.0f * channelDelay
                                  / (sampleRate * combDecaySeconds)),
                  -0.98f, 0.98f);
```

The four comb outputs are summed and scaled:

```text
comb_sum = Σ(i=1..4) comb_i
comb_bank_output = 0.25 × comb_sum
```

### Allpass sections

Each active allpass uses one delay line. For input `x`, delayed internal value
`v_d`, and diffusion coefficient `g`:

```text
v[n] = x[n] + g × v[n - d]
y[n] = v[n - d] - g × v[n]
```

The code form is:

```cpp
const float delayed = line.popSample (0, delaySamples);
const float v = input + gain * delayed;
line.pushSample (0, v);
return active ? delayed - gain * v : input;
```

When the selected preset has a zero delay for a stage, `active` is false and
that stage's output is the unchanged input.

### Dry/wet mix

`dryWet` is a linear mix fraction `m` in `[0, 1]`; it is not an equal-power
crossfade:

```text
output[n] = dry[n] × (1 - m) + wet[n] × m
```

### Parameter smoothing

Delay, feedback, allpass gain, and wet mix use JUCE linear `SmoothedValue`
ramps with a 30 ms duration. Given old value `a`, target `b`, and `N` ramp
samples, the conceptual per-sample step is:

```text
step = (b - a) / N
value[k] = a + k × step,     k = 1..N
```

`N` is determined by the sample rate and the 30 ms ramp. Targets are only
replaced when they differ from the current target by more than `1e-5`.
Preset selection updates the active/bypass boolean directly; the boolean itself
is not smoothed.

## Preset tables

All values below are base samples at 44.1 kHz, before size scaling and stereo
offsets.

### Comb delays

| Choice | Delays |
|---|---|
| Classic Schroeder (30-45 ms) | `1321, 1559, 1789, 1987` |
| Tight Room (15-25 ms) | `661, 797, 941, 1093` |
| Large Hall (45-65 ms) | `1993, 2281, 2579, 2861` |

### Allpass delays

| Choice | Delays |
|---|---|
| Schroeder Geometric (100/3^i ms) | `4410, 1471, 491, 163` |
| Classic Prime Pair (2-Stage) | `223, 347, 0, 0` |
| Dense Diffusion (4-Stage) | `557, 419, 277, 151` |

## Parameters

| ID | Display name | Type / range | Default | DSP role |
|---|---|---|---:|---|
| `combPreset` | Comb Delays | Choice: three comb presets | Classic | Selects the four base comb delays |
| `combScale` | Comb Size | Float `0.5..1.5`, step `0.01` | `1.0` | Scales comb delays |
| `combDecay` | Comb Feedback | Float `0.2..5.0` s, step `0.01`, skew `0.5` | `1.5` | T60 used to calculate each comb feedback target |
| `allpassPreset` | Allpass Delays | Choice: three allpass presets | Geometric | Selects allpass delays and active stages |
| `allpassScale` | Allpass Size | Float `0.5..1.5`, step `0.01` | `1.0` | Scales allpass delays |
| `allpassGain` | Allpass Diffusion | Float `0.0..0.85`, step `0.01` | `0.7` | Sets each active allpass coefficient |
| `dryWet` | Dry / Wet Mix | Float `0.0..1.0`, step `0.01` | `0.35` | Linear dry/wet blend |

## DSP lifecycle and processing details

1. `SchroederAudioProcessor::prepareToPlay` passes the sample rate and output
   channel count to `SchroederReverb::prepare`.
2. `prepare` falls back to 44.1 kHz for a nonpositive rate and clamps active
   channels to one or two.
3. Delay-line capacity is calculated as
   `ceil((4410 + 11) × 1.5 × fs / 44100) + 4`, then each line is prepared
   for mono processing. The comb and allpass classes each own independent
   channel delay lines.
4. Smoothers are reset for 30 ms and initialized to the default preset/scale,
   1.5 s decay, 0.7 diffusion, and 0.35 wet mix. Delay lines are cleared.
5. In each block, incoming parameters are clamped to their defined ranges and
   new smoother targets are set.
6. For each sample, the processor reads dry input, advances the smoothers,
   calculates the four comb outputs per active channel, applies the comb-bank
   scale, runs the four serial allpass stages, and writes the linear dry/wet
   blend back into the same buffer.
7. `ScopedNoDenormals` is active in the plugin `processBlock`.

For mono, the left input is used as the dry value and only channel 0 is
processed. For stereo, channels 0 and 1 are processed independently. Layouts
with mismatched input/output channels or channel counts other than mono/stereo
are rejected by `isBusesLayoutSupported`.

## GUI

### Editor sizing and structure

- The editor is resizable, defaults to `1040 × 600`, and has minimum dimensions
  `860 × 440` (maximum `1500 × 900`).
- `SchroederDiagramComponent` draws a dark technical schematic in three stage
  panels: **Parallel Comb Bank**, **Series Allpass Chain**, and **Dry / Wet**.
- The diagram includes input branching, the comb sum node, serial allpass
  arrows, output mix node, and a dry-bypass trace.
- Controls are overlaid in their respective panels and are connected to APVTS
  parameters using JUCE slider and combo-box attachments.

### Controls

- Comb bank: comb preset selector, `Delay Scale`, and `Feedback / T60`.
- Allpass chain: allpass preset selector, `Delay Scale`, and `Diffusion (g)`.
- Output: `Dry / Wet` rotary slider, displayed as a percentage.
- Rotary slider text boxes show two decimal places. Preset combo-box selections
  and slider values update the attached APVTS parameters.

### Per-filter annotations

The component's 10 Hz timer requests a repaint. During painting:

- Each comb box displays the selected base delay transformed by current preset,
  scale, and sample rate, plus the derived left and right feedback coefficients.
  Labels are `L <ms> ms g<coefficient>` and `R <ms> ms g<coefficient>`.
- The right comb annotation includes the 23-sample-at-44.1-kHz offset.
- The allpass header displays the current diffusion `g`.
- Each active allpass box displays left and right effective delay in ms. The
  right value includes the 11-sample-at-44.1-kHz offset.
- Zero-delay stages display `BYPASS` and `0 ms`, and are drawn dimmer than active
  stages.

These are parameter-derived annotations, not measurements of the audio
signal, current smoothed DSP state, or an impulse-response plot. Because DSP
targets ramp over 30 ms, the drawn values represent the selected target settings
while the internal smoother may still be transitioning.

## Build and verification context

The CMake target is `SchroederReverb`; its formats are VST3 and Standalone, with
plugin code `Schr` and product name `Schroeder Reverb`. The target includes the
reusable module files and the reverb-specific processor/editor sources, and
links `juce_audio_utils` and `juce_dsp`.

The latest known VST3 build used the repository's existing
`cmake-build-debug` directory and installed the bundle to:

```text
~/Library/Audio/Plug-Ins/VST3/Schroeder Reverb.vst3
```

That confirms compilation and installation only; it is not audio-quality,
real-time stress, automation, mono/stereo rendering, or GUI layout validation.
No dedicated reverb DSP integration tests are documented in the README.

## Suggested verification checklist

1. Check that the comb implementation matches `x[n-d] + g y[n-d]` with two
   independent delay histories, including fractional delay interpolation.
2. Verify the T60 derivation numerically at all supported sample rates and
   parameter endpoints. Confirm the right-channel offset is intentionally
   included in the feedback calculation as well as the delay.
3. Verify the allpass recurrence and stability/expected magnitude response for
   the full supported gain range, including `g = 0`.
4. Confirm wet mix endpoints (`0` is dry-only, `1` is wet-only) and characterize
   the gain/headroom resulting from four parallel combs and the `0.25` factor.
5. Check delay-line maximum capacity against every preset, size maximum, sample
   rate, and stereo offset. Test the supported sample-rate range used by hosts.
6. Review transitions between active and bypassed allpass stages. The active
   flag changes immediately while the delay/gain values are smoothed; determine
   whether clicks or stale internal delay-line state are audible when toggling
   presets.
7. Confirm whether reporting `combDecay` as plugin tail length is sufficiently
   accurate for host tail handling given the multi-stage network.
8. Exercise saved/restored APVTS state, automation, and parameter changes while
   audio is running. Confirm the UI annotations track target values and do not
   imply they are signal meters.
9. Inspect minimum-size and resized GUI layouts for text overlap/clipping,
   especially comb readouts, AP delay labels, and controls within the same
   schematic panels.
10. Run mono and stereo impulse/noise tests, check channel isolation and
    right-channel decorrelation, and look for NaNs, denormals, or unexpected
    DC/tail behavior.
11. Build and load both VST3 and Standalone products in addition to compiling;
    no such runtime validation is asserted by this handoff.
