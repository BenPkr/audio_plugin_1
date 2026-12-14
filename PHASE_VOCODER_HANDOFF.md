# PHASE_VOCODER_HANDOFF.md
**Project:** Phase Vocoder Spectral Effects Suite (6 JUCE Plugins + 2 Shared Modules + Offline WAV Stretcher)
**Target Framework:** JUCE (C++17/C++20, CMake)  
**DSP References:**  
1. Reiss &amp; McPherson, *Audio Effects: Theory, Implementation and Application*, Ch. 8 ("The Phase Vocoder")  
2. Zölzer et al., *DAFX: Digital Audio Effects* (2nd Ed.), Ch. 7 ("Time-Frequency Processing")  

---

## Current Offline Time-Stretch Workflow

The legacy streaming `TimeStretcher` plug-in has been removed in both VST3 and Standalone formats. A normal host plug-in cannot resize an audio clip, so variable-duration processing now lives in `pv::dsp::OfflineTimeStretcher` (`modules/phase_vocoder_core/dsp/OfflineTimeStretcher.h/.cpp`). It processes complete `juce::AudioBuffer<float>` instances directly, with no real-time ring buffers.

The engine accepts FFT sizes 2048, 4096, and 8192; ratios from 0.25x to 8x; and optional peak locking. The synthesis hop is fixed at `N / 8`. The analysis hop is rounded to an integer, so the actual rendered duration uses `effectiveRatio = synthesisHop / analysisHop`; the returned length is exactly `ceil(inputSamples * effectiveRatio)`. Periodic Hann windows and overlap-add normalization are used, and the renderer preserves channel count and pitch.

`TimeStretcher` is a JUCE VST3 and Standalone utility. It loads/drops WAV files, renders off the message thread, displays original/rendered waveforms and durations, auditions the result through the host, and exports 24-bit PCM WAV for broad editor compatibility. Its **Keep input duration** option (on by default) trims stretched output to the source length or zero-pads compressed output to the source length. Without that option, the rendered WAV has the stretched duration.

The VST3 is visible to Audacity as a regular effect, but its file controls process the WAV loaded in the plug-in, not Audacity's current selection. To change an Audacity clip's duration, export the clip to WAV, render and export it from the plug-in, then import the resulting WAV into Audacity. The plug-in does not resize host selections.

`PhaseVocoderWavStretcher` remains a standalone JUCE application with the same WAV load, render, audition, and export workflow. Build and verify the targets with:

```sh
cmake --build cmake-build-debug --target TimeStretcher PhaseVocoderWavStretcher PhaseVocoderWavStretcherCli PhaseVocoderOfflineTests
ctest --test-dir cmake-build-debug -R phase_vocoder_offline_time_stretch --output-on-failure
```

### Audacity selected-audio workflow

`plugins/audacity/phase_vocoder_audacity.py` is a companion control panel for Audacity. It exports the current time selection from exactly one selected mono or stereo track, renders it with the same offline engine, imports the result temporarily, and pastes it over the original selection so the clip duration changes. It is not a native Audacity Effects-menu plug-in; it communicates with Audacity through its optional scripting-pipe module.

Build the command-line renderer and launch the panel from the repository root:

```sh
cmake --build cmake-build-debug --target PhaseVocoderWavStretcherCli
python3 plugins/audacity/phase_vocoder_audacity.py
```

In Audacity, enable `mod-script-pipe` in Preferences > Modules, restart Audacity, select one audio track and a non-empty time range, then use **Stretch Audacity selection** in the companion panel. The panel supports ratios from 0.25x to 8x, FFT sizes 2048/4096/8192, and optional peak locking. Enable this module only if you intend to let local scripts control Audacity; the module exposes a scripting interface to local processes.

The `TimeStretcher` design later in this document is now implemented as the WAV utility plug-in described above. Its VST3 processing remains fixed-length, as required by the host interface.

## 1. Repository Conventions &amp; Integration Rules

Before writing code, inspect the existing repository structure to match local patterns:
* **Submodules vs. First-Party Modules:** Keep `modules/` strictly for external git submodules (`JUCE`, `cmake-includes`). Place the two new first-party JUCE modules (`phase_vocoder_core` and `phase_vocoder_ui`) in the same parent directory as `schroeder_reverb`, `moorer_reverb`, and `convolution_reverb`.
* **Module Unity-Build Pattern:** Follow `schroeder_reverb.h` and `schroeder_reverb.cpp`. Each module must contain a `BEGIN_JUCE_MODULE_DECLARATION` block in `&lt;module&gt;.h` and `#include` all implementation `.cpp` files inside `&lt;module&gt;.cpp`. Register both via `juce_add_module(...)` in root `CMakeLists.txt`.
* **Plugin Target Layout:** Place the 6 new plugins alongside `Compressor`, `Expander`, `Convolution`, `Schroeder`, and `Moorer`. Follow the exact 5-file + UI pattern:
  * `&lt;Name&gt;Processor.h` / `&lt;Name&gt;Processor.cpp`
  * `&lt;Name&gt;Editor.h` / `&lt;Name&gt;Editor.cpp`
  * `&lt;Name&gt;Parameters.h`
  * Reuse existing `PresetPanel` and match the visual style of `AudioScopePlot` / `FrequencyResponsePlot`.
* **Namespace Isolation:** Wrap all new code in `namespace pv::dsp` and `namespace pv::gui`.

---

## 2. Strict JUCE Real-Time &amp; FFT Guardrails

1. **Zero Audio-Thread Allocations:** Pre-allocate all ring buffers, scratch arrays, FFT workspaces, and peak-tracking vectors in `prepare()` / `prepareToPlay()` for `maxFFTSize = 8192`. Never allocate heap memory, lock mutexes, or log inside `processBlock()`.
2. **JUCE FFT Complex Format:** Use `juce::dsp::FFT` with `std::vector&lt;std::complex&lt;float&gt;&gt;` (interleaved complex layout) and `fft.perform(in, out, false)` / `fft.perform(in, out, true)` rather than packed real-only arrays, ensuring direct 1:1 correspondence with standard polar/Cartesian equations and conjugate symmetry.
3. **Zero-Phase Circular Shift (`fftshift`):** Swap the first and second halves ($[0 \dots N/2-1] \leftrightarrow [N/2 \dots N-1]$) of each windowed frame immediately **before** forward `FFT` and immediately **after** inverse `IFFT` (*DAFX* §7.3.2). This centers the time origin at $n = 0$ so bin phases measure deviation from window center.
4. **Windowing &amp; COLA Gain Normalization:**
   * Use periodic Hann windows for both analysis ($w_1$) and synthesis ($w_2$):
     $$w[n] = 0.5 \left(1 - \cos\left(\frac{2\pi n}{N}\right)\right), \quad 0 \le n &lt; N$$
   * Compute the overlap-add normalization factor dynamically whenever $N$ or synthesis hop $R_s$ changes:
     $$\text{olaGain} = \frac{1}{\frac{1}{R_s}\sum_{n=0}^{N-1} w_1[n] \cdot w_2[n]}$$
     Multiply synthesized grains by $\text{olaGain}$ so unity passthrough equals exact `0.0 dB` across all hop sizes ($N/4$, $N/8$, or dynamic hops).
5. **Principal Argument (`princarg`):** Wrap phase values strictly into $(-\pi, \pi]$:
   ```cpp
   inline float princarg(float phase) noexcept {
       constexpr float twoPi = juce::MathConstants&lt;float&gt;::twoPi;
       constexpr float pi    = juce::MathConstants&lt;float&gt;::pi;
       phase = std::fmod(phase + pi, twoPi);
       if (phase &lt; 0.0f) phase += twoPi;
       return phase - pi;
   }
Lock-Free Audio-to-GUI Transfer: Use juce::AbstractFifo or atomic single-producer/single-consumer ring buffers in phase_vocoder_ui to push magnitude spectra and peak coordinates to the Editor timer (30–60 Hz).3. Directory BlueprintPlaintext&lt;repo_root&gt;/
├── PHASE_VOCODER_HANDOFF.md
├── phase_vocoder_core/
│   ├── phase_vocoder_core.h
│   ├── phase_vocoder_core.cpp
│   └── dsp/
│       ├── PhaseVocoderMath.h        # princarg, fftshift, Hann window, COLA scale
│       ├── CircularAudioBuffer.h     # Lock-free real-time ring buffer
│       ├── PeakPhaseLocker.h/.cpp    # Spectral peak detection &amp; bin phase rotation
│       ├── RealtimeSTFT.h/.cpp       # 1:1 temporal STFT engine (Ra == Rs)
│       ├── BufferedSTFT.h/.cpp       # Decoupled STFT engine (Ra != Rs) for TimeStretch
│       ├── PitchShifter.h/.cpp
│       ├── Robotizer.h/.cpp
│       ├── Whisperizer.h/.cpp
│       ├── SpectralDenoiser.h/.cpp
│       ├── SpectralMutator.h/.cpp
│       └── TimeStretcher.h/.cpp
├── phase_vocoder_ui/
│   ├── phase_vocoder_ui.h
│   ├── phase_vocoder_ui.cpp
│   └── ui/
│       ├── SpectralFifo.h
│       └── SpectralPlotComponent.h/.cpp
└── &lt;plugins_dir&gt;/
    ├── PitchShifter/
    │   ├── PitchShifterProcessor.h/.cpp
    │   ├── PitchShifterEditor.h/.cpp
    │   └── PitchShifterParameters.h
    ├── Robotizer/
    │   ├── RobotizerProcessor.h/.cpp
    │   ├── RobotizerEditor.h/.cpp
    │   └── RobotizerParameters.h
    ├── Whisperizer/
    │   ├── WhisperizerProcessor.h/.cpp
    │   ├── WhisperizerEditor.h/.cpp
    │   └── WhisperizerParameters.h
    ├── SpectralDenoiser/
    │   ├── DenoiserProcessor.h/.cpp
    │   ├── DenoiserEditor.h/.cpp
    │   └── DenoiserParameters.h
    ├── SpectralMutator/
    │   ├── MutatorProcessor.h/.cpp
    │   ├── MutatorEditor.h/.cpp
    │   └── MutatorParameters.h
    └── TimeStretcher/
        ├── TimeStretcherProcessor.h/.cpp
        ├── TimeStretcherEditor.h/.cpp
        └── TimeStretcherParameters.h
4. Shared DSP Engine Specifications (phase_vocoder_core)4.1 RealtimeSTFT Base ClassPurpose: Drives Plugins 1–5 where input analysis hop $R_a$ equals output synthesis hop $R_s$.Per-Channel Pipeline:Write incoming sample $x[n]$ into circular input buffer; read delayed sample from circular output buffer and zero the read slot.When samplesSinceLastHop &gt;= hopSize:Extract $N$ samples ending at current write index, multiply by $w_1[n]$, apply fftshift.Run forward FFT $\rightarrow$ bins[0..N-1].Invoke virtual hook: processBins(std::complex&lt;float&gt;* bins, int fftSize, int channel).Run inverse IFFT, apply fftshift, multiply real part by $w_2[n] \cdot \text{olaGain}$.Overlap-add into circular output buffer and advance output write pointer by hopSize.Latency: Report getLatencySamples() == fftSize via AudioProcessor::setLatencySamples(fftSize).4.2 PeakPhaseLocker Helper (DAFX §7.4.3, M-file 7.10)Used by PitchShifter and TimeStretcher to prevent inter-bin phase dispersion ("phasiness"):Peak Detection: Scan positive bins $k \in [2, N/2 - 2]$. Bin $k$ is a local peak if $|X[k]| &gt; |X[k-1]|, |X[k-2]|, |X[k+1]|, |X[k+2]|$.Peak Matching: Match each current peak $p_2$ to the closest peak $p_1$ in frequency from the previous frame.Peak Phase Propagation: Using average bin index $\bar{p} = 0.5(p_1 + p_2)$ and bin angular step $\omega_p = \frac{2\pi R_a \bar{p}}{N}$:$$\Delta\phi_{\text{peak}} = \omega_p + \text{princarg}(\phi_n[p_2] - \phi_{n-1}[p_1] - \omega_p)$$$$\psi_{\text{target}} = \text{princarg}(\psi_{n-1}[p_1] + \text{scaleRatio} \cdot \Delta\phi_{\text{peak}})$$$$\theta_{\text{rot}} = \text{princarg}(\psi_{\text{target}} - \phi_n[p_2])$$Region Rotation: Partition $[0, N/2]$ at midpoints between adjacent peaks. Rotate all bins $b$ in peak $p_2$'s region by $\psi_n[b] = \text{princarg}(\phi_n[b] + \theta_{\text{rot}})$, then mirror conjugate symmetry to $[N/2+1, N-1]$.5. Individual Plugin SpecificationsPlugin 1: PitchShifterBus Layout: Stereo In / Stereo Out.Defaults: $N = 2048$, $R_a = N / 8$ (256), Latency = 2048 samples.APVTS Parameters:semitones (Float, -24.0 to +24.0, default 0.0, "st")cents (Float, -100.0 to +100.0, default 0.0, "ct")phaseLock (Choice, {"Off", "Peak-Locked"}, default 1)windowSize (Choice, {"1024", "2048", "4096"}, default 1)mix (Float, 0.0 to 100.0, default 100.0, "%")DSP Algorithm (Reiss Ch. 8 &amp; DAFX §7.4.4):Compute transposition ratio $\alpha = 2^{(\text{semitones} + \text{cents}/100)/12}$.For each bin $k \in [0, N/2]$:Magnitude $r[k] = |X[k]|$, phase $\phi[k] = \arg(X[k])$, expected increment $\omega_k = \frac{2\pi k R_a}{N}$.$\Delta\phi[k] = \omega_k + \text{princarg}(\phi[k] - \phi_{\text{prev}}[k] - \omega_k)$.If phaseLock == Off: $\psi[k] = \text{princarg}(\psi_{\text{prev}}[k] + \alpha \cdot \Delta\phi[k])$.If phaseLock == Peak-Locked: run PeakPhaseLocker with scaleRatio = alpha.Reconstruct $Y[k] = r[k] e^{j\psi[k]}$ and enforce conjugate symmetry $Y[N-k] = Y^*[k]$.Run IFFT + fftshift to get time-domain grain $g[0 \dots N-1]$.Grain Resampling: Linearly interpolate $g$ to length $L_x = \lfloor N / \alpha \rfloor$:$$g_{\text{resampled}}[i] = g[\lfloor x \rfloor](1 - dx) + g[(\lfloor x \rfloor + 1) \bmod N] \cdot dx, \quad x = \frac{i \cdot N}{L_x}$$Apply synthesis window $w_2$ scaled to length $L_x$ (with COLA normalization) and overlap-add at original hop $R_a$.UI Visualizer: SpectralPlotComponent showing live magnitude spectrum + peak markers with pitch-shift vector indicators.Plugin 2: RobotizerBus Layout: Stereo In / Stereo Out + MIDI Input (acceptsMidi() == true).Defaults: $N = 512$, Dynamic Hop $H = f_s / f_{\text{robot}}$, Latency = 512 samples.APVTS Parameters:robotFreq (Float, 40.0 to 880.0, default 110.0, skew 0.5, "Hz")midiTrack (Bool, default false)windowSize (Choice, {"256", "512", "1024"}, default 1)mix (Float, 0.0 to 100.0, default 100.0, "%")DSP Algorithm (Reiss Ch. 8 &amp; DAFX §7.4.7):Target frequency $f_0$: if midiTrack is active and a MIDI note is held, $f_0 = 440 \cdot 2^{(\text{note} - 69)/12}$; otherwise robotFreq.Compute fractional hop size $H_f = f_s / f_0$ (clamped to $[16.0, N]$). Track fractional hop accumulator so non-integer $H_f$ triggers frames accurately without pitch quantization.In processBins: for every bin $k \in [0, N-1]$, zero the phase while preserving magnitude:$$Y[k] = \sqrt{\text{Re}(X[k])^2 + \text{Im}(X[k])^2} + j \cdot 0$$Recompute olaGain dynamically for $H_f$ so level stays constant as pitch changes.UI Visualizer: Smoothed spectral envelope (formant curve) + interactive pitch indicator / mini keyboard showing $f_0$.Plugin 3: WhisperizerBus Layout: Stereo In / Stereo Out.Defaults: $N = 128$, $H = N / 4$ (32), Latency = 128 samples.APVTS Parameters:windowSize (Choice, {"64", "128", "256", "512"}, default 1)mode (Choice, {"Phase Randomize", "Magnitude Noise", "Hybrid"}, default 0)breathiness (Float, 0.0 to 100.0, default 100.0, "%")highPassHz (Float, 20.0 to 1000.0, default 120.0, skew 0.4, "Hz")mix (Float, 0.0 to 100.0, default 100.0, "%")DSP Algorithm (Reiss Ch. 8 &amp; DAFX §7.4.8):Use pre-allocated real-time safe PRNG (std::minstd_rand or xorshift32—never std::rand()).For $k \in [0, N/2]$:Zero bins where bin frequency $f_k = \frac{k \cdot f_s}{N} &lt; \text{highPassHz}$.Extract $r = |X[k]|$ and original phase $\phi_{\text{orig}} = \arg(X[k])$.Generate random phase $\phi_{\text{rand}} \in [0, 2\pi)$ and blend via breathiness $b \in [0, 1]$: $\phi_{\text{out}} = \phi_{\text{orig}} + b \cdot \text{princarg}(\phi_{\text{rand}} - \phi_{\text{orig}})$.If mode == Magnitude Noise or Hybrid: scale $r$ by uniform/Gaussian noise factor around $1.0$.Set $Y[k] = r \cos(\phi_{\text{out}}) + j \cdot r \sin(\phi_{\text{out}})$.Conjugate Symmetry: For $0 &lt; k &lt; N/2$, set $Y[N - k] = Y^*[k]$; ensure $Y[0]$ and $Y[N/2]$ have zero imaginary part so IFFT output is strictly real.UI Visualizer: Diffused spectral envelope plot showing formant smoothing across window sizes.Plugin 4: SpectralDenoiserBus Layout: Stereo In / Stereo Out.Defaults: $N = 2048$, $H = N / 4$ (512), Latency = 2048 samples.APVTS Parameters:threshold (Float, -90.0 to 0.0, default -45.0, "dB")reduction (Float, 0.0 to 100.0, default 100.0, "%")curveType (Choice, {"Smooth Knee", "Hard Floor"}, default 0)learnNoise (Bool, default false)windowSize (Choice, {"2048", "4096"}, default 0)DSP Algorithm (DAFX §7.4.9, M-file 7.18):Maintain a per-bin noise profile array noiseProfile[k] initialized to 1.0f. When learnNoise == true, track running peak/EMA magnitude per bin normalized to mean noise floor.Convert threshold (dB) to linear coefficient $c_0 = 10^{\text{threshold}/20}$, and per-bin threshold $c[k] = c_0 \cdot \text{noiseProfile}[k]$.Normalize bin magnitude $r[k] = |X[k]| / (N / 2)$.Compute spectral gain $g[k]$:Smooth Knee: $g[k] = \frac{r[k]}{r[k] + c[k] + 10^{-12}}$Hard Floor: $g[k] = \frac{r[k]}{\max(r[k], c[k] + 10^{-12})}$Apply reduction blend $\beta \in [0, 1]$: $Y[k] = X[k] \cdot (1 - \beta + \beta \cdot g[k])$ (preserving original phase $\arg(X[k])$ completely).UI Visualizer: Dual-trace spectrum analyzer (DAFX Fig. 7.33): raw input spectrum (grey), denoised output spectrum (accent), and interactive threshold / learned noise profile curve.Plugin 5: SpectralMutatorBus Layout: Stereo Main In + Stereo Sidechain In (withInput("Sidechain", juce::AudioChannelSet::stereo(), true)) $\rightarrow$ Stereo Out.Defaults: $N = 2048$, $H = N / 4$ (512), Latency = 2048 samples.APVTS Parameters:magMode (Choice, {"Morph", "Multiply (AND)", "Add (OR)", "Mask (SC Gate)"}, default 0)magMorph (Float, 0.0 to 100.0, default 50.0, "%")phaseMode (Choice, {"Morph", "Main Only", "Sidechain Only", "Double-Hop"}, default 0)phaseMorph (Float, 0.0 to 100.0, default 50.0, "%")maskThresh (Float, -60.0 to 0.0, default -30.0, "dB")mix (Float, 0.0 to 100.0, default 100.0, "%")DSP Algorithm (DAFX §7.4.6, M-file 7.15):Run synchronous STFT frames on Main ($X_1[k] = r_1 e^{j\phi_1}$) and Sidechain ($X_2[k] = r_2 e^{j\phi_2}$). If sidechain bus is disabled/silent, default $X_2[k] = 0$.Magnitude Combination ($m = \text{magMorph}/100$):Morph: $r_{\text{out}} = (1 - m)r_1 + m r_2$Multiply (AND): $r_{\text{out}} = (r_1 \cdot r_2) / (N/2)$Add (OR): $r_{\text{out}} = r_1 + r_2$Mask (SC Gate): $r_{\text{out}} = (r_2 / (N/2) &gt; 10^{\text{maskThresh}/20}) ? r_1 : 0$Phase Combination ($p = \text{phaseMorph}/100$):Morph: $\phi_{\text{out}} = \phi_1 + p \cdot \text{princarg}(\phi_2 - \phi_1)$Main Only: $\phi_{\text{out}} = \phi_1$Sidechain Only: $\phi_{\text{out}} = \phi_2$Double-Hop: $\phi_{\text{out}} = \text{princarg}(2\phi_1)$Synthesize $Y[k] = r_{\text{out}} e^{j\phi_{\text{out}}}$.UI Visualizer: Overlaid dual-color spectrum (Main vs. Sidechain) paired with a 2D X/Y morph pad bound to magMorph (X) and phaseMorph (Y).Plugin 6: TimeStretcherBus Layout: Stereo In (for live buffer capture) / Stereo Out + File Drag-and-Drop (FileDragAndDropTarget on Editor).Defaults: $N = 4096$, Fixed Synthesis Hop $R_s = N / 8$ (512), Variable Analysis Hop $R_a = R_s / \text{stretchRatio}$, Latency = 0 samples (plays from internal RAM sample pool).APVTS Parameters:stretchRatio (Float, 0.25 to 8.0, default 1.0, skew 0.5, "x")freeze (Bool, default false)scrubPos (Float, 0.0 to 100.0, default 0.0, "%")phaseLock (Choice, {"Off", "Peak-Locked"}, default 1)capture (Bool, default false)DSP Algorithm (DAFX §7.4.3, M-files 7.9 &amp; 7.10):Maintain a pre-allocated stereo sample buffer (e.g., 30 seconds at sampleRate). When capture == true, record incoming audio into the buffer. Also support loading WAV/AIFF files via juce::AudioFormatManager on the message thread with atomic buffer swap.Maintain a floating-point read position pin in the sample buffer:If freeze == true or host transport is stopped: advance pin toward scrubPos * bufferLength (with $R_a = 0$ once parked, holding the current frame's spectrum infinitely).Otherwise: advance pin += Ra where $R_a = R_s / \text{stretchRatio}$.Compute expected phase advance for actual step $R_a$: $\omega_k = \frac{2\pi k R_a}{N}$.Unwrap phase: $\Delta\phi[k] = \omega_k + \text{princarg}(\phi_n[k] - \phi_{n-1}[k] - \omega_k)$.Scale phase increment by $R = R_s / R_a$:If phaseLock == Off: $\psi_n[k] = \text{princarg}(\psi_{n-1}[k] + R \cdot \Delta\phi[k])$.If phaseLock == Peak-Locked: run PeakPhaseLocker with scaleRatio = R.Synthesize via IFFT + fftshift + $w_2 \cdot \text{olaGain}$ and overlap-add at fixed hop $R_s$.UI Visualizer: Sample waveform view with moving pin playhead cursor, freeze indicator, and scrolling spectrogram strip.6. Verification Checklist (for run_vst_tests.py)Add test cases to run_vst_tests.py verifying:COLA Unity Passthrough: With neutral settings (semitones = 0 on PitchShifter, reduction = 0% on SpectralDenoiser, magMorph = 0%, phaseMorph = 0% on SpectralMutator, stretchRatio = 1.0 on TimeStretcher), a 1 kHz sine wave passes through within $\pm 0.05\text{ dB}$ of input RMS after latency offset.Latency Accuracy: getLatencySamples() matches the exact impulse delay measured between input and output for PitchShifter, Robotizer, Whisperizer, SpectralDenoiser, and SpectralMutator.Zero-Input Stability: Passing 5 seconds of digital silence (0.0f) produces zero NaNs, Infs, or denormal spikes across all 6 plugins.Effect-Specific Smoke Checks:Robotizer at 100 Hz produces a strong spectral fundamental peak at 100 Hz regardless of input pitch.SpectralDenoiser attenuates white noise floor by $&gt; 15\text{ dB}$ at threshold = -20 dB, reduction = 100%.7. Phased Execution Plan for CopilotPhase 1 (Modules &amp; CMake): Create phase_vocoder_core and phase_vocoder_ui following schroeder_reverb, register them in CMakeLists.txt, and implement PhaseVocoderMath, CircularAudioBuffer, PeakPhaseLocker, RealtimeSTFT, and BufferedSTFT. Verify existing plugins still build.Phase 2 (6 DSP Processors): Implement PitchShifter, Robotizer, Whisperizer, SpectralDenoiser, SpectralMutator, and TimeStretcher inside phase_vocoder_core.Phase 3 (Plugin Targets &amp; UIs): Create the 6 AudioProcessor / AudioProcessorEditor / Parameters targets, link phase_vocoder_core and phase_vocoder_ui, and run run_vst_tests.py.