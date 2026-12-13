"""Standalone Phase 3 VST checks; run with `python -m unittest testing.test_phase_vocoder_vst`."""

import unittest
from pathlib import Path

import numpy as np
from pedalboard import load_plugin


SAMPLE_RATE = 44100
PLUGIN_ROOT = Path(__file__).resolve().parents[1] / "cmake-build-debug"
PLUGINS = {
    "PitchShifter": "PitchShifter_artefacts/Debug/VST3/Pitch Shifter.vst3",
    "Robotizer": "Robotizer_artefacts/Debug/VST3/Robotizer.vst3",
    "Whisperizer": "Whisperizer_artefacts/Debug/VST3/Whisperizer.vst3",
    "SpectralDenoiser": "SpectralDenoiser_artefacts/Debug/VST3/Spectral Denoiser.vst3",
    "SpectralMutator": "SpectralMutator_artefacts/Debug/VST3/Spectral Mutator.vst3",
    "TimeStretcher": "TimeStretcher_artefacts/Debug/VST3/Time Stretcher.vst3",
}


def load_configured_plugin(name, parameters=None):
    plugin = load_plugin(str(PLUGIN_ROOT / PLUGINS[name]))
    for parameter, value in (parameters or {}).items():
        if parameter not in plugin.parameters:
            raise AssertionError(f"{name} does not expose parameter {parameter!r}")
        setattr(plugin, parameter, value)
    return plugin


def sine_tone(frequency, sample_count, amplitude=0.1):
    time = np.arange(sample_count, dtype=np.float32) / SAMPLE_RATE
    return (amplitude * np.sin(2.0 * np.pi * frequency * time)).astype(np.float32)


class PhaseVocoderVSTTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        missing = [name for name, path in PLUGINS.items()
                   if not (PLUGIN_ROOT / path).exists()]
        if missing:
            raise FileNotFoundError(
                "Build the phase-vocoder VST3 targets first; missing: "
                + ", ".join(missing)
            )

    def test_neutral_passthrough_rms(self):
        cases = {
            "PitchShifter": {"semitones_st": 0.0, "cents_ct": 0.0, "mix": 100.0},
            "SpectralDenoiser": {"reduction": 0.0},
            "SpectralMutator": {"magnitude_morph": 0.0, "phase_morph": 0.0},
            "TimeStretcher": {"stretch_ratio_x": 1.0},
        }
        source = sine_tone(1000.0, SAMPLE_RATE)
        input_rms = np.sqrt(np.mean(np.square(source[5000:-5000], dtype=np.float64)))

        for name, parameters in cases.items():
            with self.subTest(plugin=name):
                plugin = load_configured_plugin(name, parameters)
                padded = np.zeros((2, len(source) + 16384), dtype=np.float32)
                padded[:, 8192:8192 + len(source)] = source
                output = plugin(padded, sample_rate=SAMPLE_RATE)[0]
                section = output[8192 + 5000:8192 + len(source) - 5000]
                output_rms = np.sqrt(np.mean(np.square(section, dtype=np.float64)))
                decibels = 20.0 * np.log10(output_rms / input_rms)
                self.assertAlmostEqual(decibels, 0.0, delta=0.05)

    def test_host_compensated_impulse_alignment(self):
        passthrough = {
            "PitchShifter": {"mix": 0.0},
            "Robotizer": {"mix": 0.0},
            "Whisperizer": {"mix": 0.0},
            "SpectralDenoiser": {"reduction": 0.0},
            "SpectralMutator": {"mix": 0.0},
            "TimeStretcher": {"stretch_ratio_x": 1.0},
        }
        impulse_index = 8192
        source = np.zeros((2, 32768), dtype=np.float32)
        source[:, impulse_index] = 0.1

        for name, parameters in passthrough.items():
            with self.subTest(plugin=name):
                plugin = load_configured_plugin(name, parameters)
                output = plugin(source, sample_rate=SAMPLE_RATE)[0]
                measured_index = int(np.argmax(np.abs(output)))
                self.assertLessEqual(abs(measured_index - impulse_index), 1)

    def test_pitch_shifter_transposes_one_octave(self):
        plugin = load_configured_plugin(
            "PitchShifter",
            {"semitones_st": 12.0, "phase_lock": "Off", "mix": 100.0},
        )
        source = sine_tone(440.0, SAMPLE_RATE * 2)
        output = plugin(np.tile(source, (2, 1)), sample_rate=SAMPLE_RATE)[0, 5000:-5000]
        frequencies = np.fft.rfftfreq(len(output), 1.0 / SAMPLE_RATE)
        magnitudes = np.abs(np.fft.rfft(output))
        peak_frequency = frequencies[np.argmax(magnitudes)]
        self.assertAlmostEqual(peak_frequency, 880.0, delta=2.0)

    def test_silence_stays_finite_and_zero(self):
        silence = np.zeros((2, SAMPLE_RATE * 5), dtype=np.float32)
        for name in PLUGINS:
            with self.subTest(plugin=name):
                output = load_configured_plugin(name)(silence, sample_rate=SAMPLE_RATE)
                self.assertTrue(np.isfinite(output).all())
                self.assertEqual(float(np.max(np.abs(output))), 0.0)

    def test_robotizer_emphasizes_target_frequency(self):
        plugin = load_configured_plugin(
            "Robotizer", {"robot_frequency_hz": 100.0, "mix": 100.0}
        )
        source = sine_tone(440.0, SAMPLE_RATE * 2)
        output = plugin(np.tile(source, (2, 1)), sample_rate=SAMPLE_RATE)[0, 5000:-5000]
        frequencies = np.fft.rfftfreq(len(output), 1.0 / SAMPLE_RATE)
        magnitudes = np.abs(np.fft.rfft(output))
        audible = (frequencies >= 20.0) & (frequencies <= 1000.0)
        peak_frequency = frequencies[audible][np.argmax(magnitudes[audible])]
        self.assertAlmostEqual(peak_frequency, 100.0, delta=3.0)

    def test_denoiser_reduces_white_noise(self):
        plugin = load_configured_plugin(
            "SpectralDenoiser", {"threshold_db": -20.0, "reduction": 100.0}
        )
        noise = np.random.default_rng(42).normal(
            0.0, 0.1, (2, SAMPLE_RATE * 2)
        ).astype(np.float32)
        output = plugin(noise, sample_rate=SAMPLE_RATE)[:, 10000:-10000]
        input_section = noise[:, 10000:-10000]
        attenuation_db = 20.0 * np.log10(
            np.sqrt(np.mean(np.square(output, dtype=np.float64)))
            / np.sqrt(np.mean(np.square(input_section, dtype=np.float64)))
        )
        self.assertLess(attenuation_db, -15.0)


if __name__ == "__main__":
    unittest.main()
