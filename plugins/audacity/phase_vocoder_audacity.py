#!/usr/bin/env python3
"""Companion control panel for stretching a selected Audacity track offline."""

import json
import math
import os
from pathlib import Path
import queue
import select
import subprocess
import tempfile
import threading
import tkinter as tk
from tkinter import messagebox, ttk
import uuid


ROOT = Path(__file__).resolve().parents[2]
PIPE_TIMEOUT_SECONDS = 1800


class AudacityError(RuntimeError):
    pass


class AudacityPipe:
    def __init__(self):
        if os.name == "nt":
            raise AudacityError("This launcher currently supports macOS and Linux only.")

        uid = os.getuid()
        self.to_path = Path(f"/tmp/audacity_script_pipe.to.{uid}")
        self.from_path = Path(f"/tmp/audacity_script_pipe.from.{uid}")
        if not self.to_path.exists() or not self.from_path.exists():
            raise AudacityError(
                "Audacity's scripting pipes are unavailable. In Audacity, enable "
                "mod-script-pipe under Preferences > Modules, restart Audacity, "
                "and try again."
            )

        try:
            self.write_fd = os.open(self.to_path, os.O_WRONLY | os.O_NONBLOCK)
            self.read_fd = os.open(self.from_path, os.O_RDONLY | os.O_NONBLOCK)
        except OSError as error:
            self.close()
            raise AudacityError(
                "Could not connect to Audacity. Confirm it is open and that "
                "mod-script-pipe is enabled."
            ) from error
        self.pending = bytearray()

    def close(self):
        failures = []
        for descriptor in (getattr(self, "write_fd", None),
                           getattr(self, "read_fd", None)):
            if descriptor is not None:
                try:
                    os.close(descriptor)
                except OSError as error:
                    failures.append(str(error))
        self.write_fd = None
        self.read_fd = None
        if failures:
            detail = "; ".join(failures)
            raise AudacityError(
                "Could not close Audacity's scripting pipes: " + detail
            )

    def __enter__(self):
        return self

    def __exit__(self, _exc_type, _exc_value, _traceback):
        self.close()

    def command(self, command):
        encoded = (command + "\n").encode("utf-8")
        written = 0
        while written < len(encoded):
            written += os.write(self.write_fd, encoded[written:])

        while b"\n\n" not in self.pending:
            readable, _, _ = select.select(
                [self.read_fd], [], [], PIPE_TIMEOUT_SECONDS
            )
            if not readable:
                raise AudacityError(f"Timed out waiting for Audacity: {command}")
            chunk = os.read(self.read_fd, 65536)
            if not chunk:
                raise AudacityError("Audacity closed its scripting pipe.")
            self.pending.extend(chunk)

        response, _, remaining = self.pending.partition(b"\n\n")
        self.pending = bytearray(remaining)
        text = response.decode("utf-8", errors="replace")
        if "BatchCommand finished: OK" not in text:
            raise AudacityError(text.strip() or f"Audacity failed: {command}")
        return text.split("BatchCommand finished:", 1)[0].strip()

    def json_command(self, command):
        payload = self.command(command)
        try:
            return json.loads(payload)
        except json.JSONDecodeError as error:
            raise AudacityError(f"Audacity returned invalid JSON: {payload}") from error


def quoted_path(path):
    return json.dumps(str(path))


def find_renderer():
    override = os.environ.get("PHASE_VOCODER_RENDERER")
    candidates = [Path(override)] if override else []
    for build_dir in ("cmake-build-debug", "cmake-build-release", "build"):
        build_root = ROOT / build_dir
        candidates.append(build_root / "PhaseVocoderWavStretcherCli")
        candidates.extend(
            build_root / "PhaseVocoderWavStretcherCli_artefacts"
            / configuration / "PhaseVocoderWavStretcherCli"
            for configuration in ("Debug", "Release", "RelWithDebInfo", "MinSizeRel")
        )
    renderer = next((path for path in candidates if path.is_file()), None)
    if renderer is None:
        raise AudacityError(
            "The renderer executable is missing. Build it with "
            "`cmake --build cmake-build-debug --target PhaseVocoderWavStretcherCli`."
        )
    return renderer


def selected_wave_track(tracks):
    selected = [
        (index, track)
        for index, track in enumerate(tracks)
        if track.get("selected") and track.get("kind") == "wave"
    ]
    if len(selected) != 1:
        raise AudacityError(
            "Select exactly one mono or stereo audio track and a non-empty time range."
        )
    index, track = selected[0]
    channels = track.get("channels")
    if channels not in (1, 2):
        raise AudacityError("Only mono and stereo audio tracks are supported.")
    return index, channels


def remove_imported_track(pipe, track_index):
    pipe.command(f"Select: Track={track_index} Mode=Set")
    pipe.command("RemoveTracks")


def stretch_selection(ratio, peak_lock, fft_size):
    renderer = find_renderer()
    with AudacityPipe() as pipe, tempfile.TemporaryDirectory(
        prefix="phase-vocoder-audacity-"
    ) as temporary_directory:
        temporary_path = Path(temporary_directory)
        input_path = temporary_path / "selection.wav"
        output_path = temporary_path / f"stretched-{uuid.uuid4().hex}.wav"

        tracks = pipe.json_command("GetInfo: Type=Tracks Format=JSON")
        original_track_index, channels = selected_wave_track(tracks)
        selection = pipe.json_command("GetInfo: Type=Selection Format=JSON")
        start = float(selection.get("Start", 0.0))
        end = float(selection.get("End", 0.0))
        if not math.isfinite(start) or not math.isfinite(end) or end <= start:
            raise AudacityError("Make a non-empty time selection before stretching.")

        pipe.command(f"Select: Track={original_track_index} Mode=Set")
        pipe.command(f"Select: Start={start:.12f} End={end:.12f} Mode=Set")
        pipe.command(
            f"Export2: Filename={quoted_path(input_path)} NumChannels={channels}"
        )

        render = subprocess.run(
            [
                str(renderer),
                str(input_path),
                str(output_path),
                f"{ratio:.8f}",
                "1" if peak_lock else "0",
                str(fft_size),
            ],
            check=False,
            capture_output=True,
            text=True,
            timeout=PIPE_TIMEOUT_SECONDS,
        )
        if render.returncode != 0:
            detail = render.stderr.strip() or render.stdout.strip()
            raise AudacityError(detail or "The offline render failed.")
        try:
            render_info = json.loads(render.stdout)
            sample_count = int(render_info["samples"])
            sample_rate = float(render_info["sample_rate"])
        except (json.JSONDecodeError, KeyError, TypeError, ValueError) as error:
            raise AudacityError("The renderer returned invalid duration information.") from error
        if sample_count <= 0 or not math.isfinite(sample_rate) or sample_rate <= 0.0:
            raise AudacityError("The renderer returned invalid duration information.")
        output_duration = sample_count / sample_rate

        pipe.command(f"Import2: Filename={quoted_path(output_path)}")
        tracks_after_import = pipe.json_command("GetInfo: Type=Tracks Format=JSON")
        matching_imports = [
            index
            for index, track in enumerate(tracks_after_import)
            if track.get("name") == output_path.stem and track.get("kind") == "wave"
        ]
        if len(matching_imports) == 1:
            temporary_track_index = matching_imports[0]
        elif (
            len(tracks_after_import) == len(tracks) + 1
            and tracks_after_import[-1].get("kind") == "wave"
        ):
            temporary_track_index = len(tracks)
        else:
            raise AudacityError(
                "Could not identify the temporary rendered track in Audacity."
            )

        target_track_index = original_track_index
        if temporary_track_index <= target_track_index:
            target_track_index += 1
        temporary_track_exists = True
        try:
            pipe.command(f"Select: Track={temporary_track_index} Mode=Set")
            pipe.command("SelTrackStartToEnd")
            pipe.command("Copy")
            pipe.command(f"Select: Track={target_track_index} Mode=Set")
            pipe.command(f"Select: Start={start:.12f} End={end:.12f} Mode=Set")
            pipe.command("Paste")
            remove_imported_track(pipe, temporary_track_index)
            temporary_track_exists = False
            pipe.command(f"Select: Track={original_track_index} Mode=Set")
            pipe.command(
                f"Select: Start={start:.12f} "
                f"End={start + output_duration:.12f} Mode=Set"
            )
        except AudacityError as error:
            if temporary_track_exists:
                try:
                    remove_imported_track(pipe, temporary_track_index)
                except AudacityError as cleanup_error:
                    raise AudacityError(
                        f"{error}\nCould not remove the temporary imported track: "
                        f"{cleanup_error}"
                    ) from error
            raise

    return f"Done: {end - start:.2f}s → {output_duration:.2f}s"


class ControlPanel:
    def __init__(self, root):
        self.root = root
        self.messages = queue.Queue()
        self.root.title("Phase Vocoder for Audacity")
        self.root.resizable(False, False)

        frame = ttk.Frame(root, padding=16)
        frame.grid(sticky="nsew")
        ttk.Label(frame, text="Stretch ratio").grid(row=0, column=0, sticky="w")
        self.ratio = tk.StringVar(value="2.0")
        ttk.Spinbox(
            frame, from_=0.25, to=8.0, increment=0.05, textvariable=self.ratio,
            width=10,
        ).grid(row=0, column=1, padx=(12, 0), sticky="w")

        ttk.Label(frame, text="FFT size").grid(row=1, column=0, pady=(12, 0), sticky="w")
        self.fft_size = tk.StringVar(value="4096")
        ttk.Combobox(
            frame, textvariable=self.fft_size, values=("2048", "4096", "8192"),
            state="readonly", width=8,
        ).grid(row=1, column=1, padx=(12, 0), pady=(12, 0), sticky="w")

        self.peak_lock = tk.BooleanVar(value=True)
        ttk.Checkbutton(
            frame, text="Peak-locked phase", variable=self.peak_lock
        ).grid(row=2, column=0, columnspan=2, pady=(12, 0), sticky="w")

        self.run_button = ttk.Button(
            frame, text="Stretch Audacity selection", command=self.start_render
        )
        self.run_button.grid(row=3, column=0, columnspan=2, pady=(16, 0), sticky="ew")
        self.status = tk.StringVar(value="Select one track and a time range in Audacity.")
        ttk.Label(
            frame, textvariable=self.status, wraplength=320, justify="left"
        ).grid(row=4, column=0, columnspan=2, pady=(12, 0), sticky="w")
        self.root.after(100, self.poll_messages)

    def start_render(self):
        try:
            ratio = float(self.ratio.get())
            fft_size = int(self.fft_size.get())
            if not math.isfinite(ratio) or not 0.25 <= ratio <= 8.0:
                raise ValueError
        except ValueError:
            messagebox.showerror("Invalid settings", "Ratio must be between 0.25 and 8.")
            return

        self.run_button.configure(state="disabled")
        self.status.set("Exporting and rendering the selected audio…")
        threading.Thread(
            target=self.render_worker,
            args=(ratio, self.peak_lock.get(), fft_size),
            daemon=True,
        ).start()

    def render_worker(self, ratio, peak_lock, fft_size):
        try:
            result = stretch_selection(ratio, peak_lock, fft_size)
            self.messages.put((True, result))
        except (AudacityError, OSError, subprocess.SubprocessError) as error:
            self.messages.put((False, str(error)))

    def poll_messages(self):
        try:
            succeeded, message = self.messages.get_nowait()
        except queue.Empty:
            pass
        else:
            self.run_button.configure(state="normal")
            self.status.set(message)
            if not succeeded:
                messagebox.showerror("Audacity stretch failed", message)
        self.root.after(100, self.poll_messages)


def main():
    root = tk.Tk()
    ControlPanel(root)
    root.mainloop()


if __name__ == "__main__":
    main()
