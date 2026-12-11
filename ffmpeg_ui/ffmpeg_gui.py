#!/usr/bin/env python3
"""
FFmpeg GUI – eine einfache grafische Oberfläche für ffmpeg (Tkinter, nur Standardbibliothek).

Funktionen:
  * Eingabe-/Ausgabedatei wählen
  * Presets (MP4 H.264, MP4 H.265, WebM VP9, GIF, nur Audio MP3/AAC/FLAC/WAV, Remux)
  * Video: Codec, CRF/Qualität, Encoder-Preset, Auflösung, FPS
  * Audio: Codec, Bitrate, Audio entfernen
  * Schneiden: Start- und Endzeit
  * Eigene Zusatzargumente
  * Live-Vorschau des Befehls, Fortschrittsbalken, Log, Abbrechen

Voraussetzung: ffmpeg und ffprobe im PATH (oder Pfad im Feld "ffmpeg" angeben).
Start:  python3 ffmpeg_gui.py
"""

from __future__ import annotations

import os
import queue
import shlex
import shutil
import subprocess
import sys
import threading
from dataclasses import dataclass, field

# --------------------------------------------------------------------------- #
# Konfiguration / Presets
# --------------------------------------------------------------------------- #

VIDEO_CODECS = ["libx264", "libx265", "libvpx-vp9", "libaom-av1", "mpeg4", "gif", "copy", "(kein Video)"]
AUDIO_CODECS = ["aac", "libmp3lame", "libopus", "libvorbis", "flac", "pcm_s16le", "copy", "(kein Audio)"]
ENCODER_PRESETS = ["", "ultrafast", "superfast", "veryfast", "faster", "fast",
                   "medium", "slow", "slower", "veryslow"]
RESOLUTIONS = ["Original", "3840x2160", "2560x1440", "1920x1080", "1280x720",
               "854x480", "640x360", "Breite 1280 (Seitenverh.)", "Breite 640 (Seitenverh.)"]

PRESETS: dict[str, dict] = {
    "MP4 (H.264 / AAC)": dict(ext=".mp4", vcodec="libx264", acodec="aac", crf="23", preset="medium", abitrate="192k"),
    "MP4 (H.265 / AAC)": dict(ext=".mp4", vcodec="libx265", acodec="aac", crf="28", preset="medium", abitrate="192k"),
    "WebM (VP9 / Opus)": dict(ext=".webm", vcodec="libvpx-vp9", acodec="libopus", crf="32", preset="", abitrate="128k"),
    "MKV (AV1 / Opus)": dict(ext=".mkv", vcodec="libaom-av1", acodec="libopus", crf="30", preset="", abitrate="128k"),
    "GIF": dict(ext=".gif", vcodec="gif", acodec="(kein Audio)", crf="", preset="", abitrate="", fps="12",
                resolution="Breite 640 (Seitenverh.)"),
    "Nur Audio: MP3": dict(ext=".mp3", vcodec="(kein Video)", acodec="libmp3lame", crf="", preset="", abitrate="192k"),
    "Nur Audio: AAC (M4A)": dict(ext=".m4a", vcodec="(kein Video)", acodec="aac", crf="", preset="", abitrate="192k"),
    "Nur Audio: FLAC": dict(ext=".flac", vcodec="(kein Video)", acodec="flac", crf="", preset="", abitrate=""),
    "Nur Audio: WAV": dict(ext=".wav", vcodec="(kein Video)", acodec="pcm_s16le", crf="", preset="", abitrate=""),
    "Remux (Streams kopieren)": dict(ext=".mkv", vcodec="copy", acodec="copy", crf="", preset="", abitrate=""),
}


# --------------------------------------------------------------------------- #
# Befehlserzeugung (ohne GUI, testbar)
# --------------------------------------------------------------------------- #

@dataclass
class Options:
    ffmpeg: str = "ffmpeg"
    input: str = ""
    output: str = ""
    overwrite: bool = True
    vcodec: str = "libx264"
    crf: str = "23"
    vbitrate: str = ""
    preset: str = "medium"
    resolution: str = "Original"
    fps: str = ""
    acodec: str = "aac"
    abitrate: str = "192k"
    start: str = ""
    end: str = ""
    extra: str = ""
    extra_list: list[str] = field(default_factory=list)


def _scale_filter(resolution: str) -> str | None:
    if not resolution or resolution == "Original":
        return None
    if resolution.startswith("Breite "):
        width = resolution.split()[1]
        return f"scale={width}:-2"
    if "x" in resolution:
        w, h = resolution.split("x", 1)
        return f"scale={w}:{h}"
    return None


def build_command(o: Options) -> list[str]:
    """Erzeugt die ffmpeg-Argumentliste aus den Optionen."""
    cmd = [o.ffmpeg or "ffmpeg", "-hide_banner"]
    cmd.append("-y" if o.overwrite else "-n")

    if o.start.strip():
        cmd += ["-ss", o.start.strip()]
    if o.end.strip():
        cmd += ["-to", o.end.strip()]
    cmd += ["-i", o.input or "<eingabe>"]

    # ---- Video ----
    if o.vcodec == "(kein Video)":
        cmd.append("-vn")
    elif o.vcodec:
        filters = []
        if o.vcodec != "copy":
            if o.fps.strip():
                filters.append(f"fps={o.fps.strip()}")
            sf = _scale_filter(o.resolution)
            if sf:
                filters.append(sf + (":flags=lanczos" if o.vcodec == "gif" else ""))
        if o.vcodec == "gif":
            # Hochwertiges GIF über Palette
            chain = ",".join(filters) if filters else "null"
            cmd += ["-filter_complex",
                    f"[0:v]{chain},split[a][b];[a]palettegen[p];[b][p]paletteuse"]
        else:
            if filters:
                cmd += ["-vf", ",".join(filters)]
            cmd += ["-c:v", o.vcodec]
            if o.vcodec != "copy":
                if o.crf.strip():
                    cmd += ["-crf", o.crf.strip()]
                    if o.vcodec in ("libvpx-vp9", "libaom-av1") and not o.vbitrate.strip():
                        cmd += ["-b:v", "0"]  # konstanter Qualitätsmodus
                if o.vbitrate.strip():
                    cmd += ["-b:v", o.vbitrate.strip()]
                if o.preset and o.vcodec in ("libx264", "libx265"):
                    cmd += ["-preset", o.preset]
                if o.vcodec in ("libx264", "libx265"):
                    cmd += ["-pix_fmt", "yuv420p"]
                    if o.output.lower().endswith((".mp4", ".mov", ".m4v")):
                        cmd += ["-movflags", "+faststart"]
                        if o.vcodec == "libx265":
                            cmd += ["-tag:v", "hvc1"]

    # ---- Audio ----
    if o.acodec == "(kein Audio)":
        cmd.append("-an")
    elif o.acodec:
        cmd += ["-c:a", o.acodec]
        if o.acodec not in ("copy", "flac", "pcm_s16le") and o.abitrate.strip():
            cmd += ["-b:a", o.abitrate.strip()]

    # ---- Extra ----
    if o.extra.strip():
        cmd += shlex.split(o.extra, posix=(os.name != "nt"))
    cmd += o.extra_list

    cmd += ["-progress", "pipe:1", "-nostats"]
    cmd.append(o.output or "<ausgabe>")
    return cmd


def parse_time(value: str) -> float | None:
    """'01:02:03.5', '62.5' oder '1:05' -> Sekunden."""
    value = value.strip()
    if not value:
        return None
    try:
        parts = [float(p) for p in value.split(":")]
    except ValueError:
        return None
    secs = 0.0
    for p in parts:
        secs = secs * 60 + p
    return secs


def probe_duration(ffprobe: str, path: str) -> float | None:
    try:
        out = subprocess.run(
            [ffprobe, "-v", "error", "-show_entries", "format=duration",
             "-of", "default=noprint_wrappers=1:nokey=1", path],
            capture_output=True, text=True, timeout=30,
        ).stdout.strip()
        return float(out)
    except Exception:
        return None


def format_seconds(s: float) -> str:
    s = max(0, int(s))
    return f"{s // 3600:02d}:{s % 3600 // 60:02d}:{s % 60:02d}"


# --------------------------------------------------------------------------- #
# GUI
# --------------------------------------------------------------------------- #

def run_gui() -> None:
    import tkinter as tk
    from tkinter import ttk, filedialog, messagebox
    from tkinter.scrolledtext import ScrolledText

    class App(tk.Tk):
        def __init__(self) -> None:
            super().__init__()
            self.title("FFmpeg GUI")
            self.geometry("880x760")
            self.minsize(760, 640)

            self.proc: subprocess.Popen | None = None
            self.msgs: queue.Queue = queue.Queue()
            self.duration: float | None = None

            v = self.vars = {
                "ffmpeg": tk.StringVar(value=shutil.which("ffmpeg") or "ffmpeg"),
                "input": tk.StringVar(), "output": tk.StringVar(),
                "preset_name": tk.StringVar(value="MP4 (H.264 / AAC)"),
                "overwrite": tk.BooleanVar(value=True),
                "vcodec": tk.StringVar(value="libx264"), "crf": tk.StringVar(value="23"),
                "vbitrate": tk.StringVar(), "preset": tk.StringVar(value="medium"),
                "resolution": tk.StringVar(value="Original"), "fps": tk.StringVar(),
                "acodec": tk.StringVar(value="aac"), "abitrate": tk.StringVar(value="192k"),
                "start": tk.StringVar(), "end": tk.StringVar(), "extra": tk.StringVar(),
            }
            self._build()
            for var in v.values():
                var.trace_add("write", lambda *_: self.update_preview())
            self.update_preview()
            self.after(100, self._poll)
            self.protocol("WM_DELETE_WINDOW", self._on_close)

        # ---------- Layout ----------
        def _build(self) -> None:
            v = self.vars
            pad = dict(padx=6, pady=4)
            root = ttk.Frame(self, padding=10)
            root.pack(fill="both", expand=True)
            root.columnconfigure(0, weight=1)

            # Dateien
            files = ttk.LabelFrame(root, text="Dateien", padding=8)
            files.grid(row=0, column=0, sticky="ew", **pad)
            files.columnconfigure(1, weight=1)
            for r, (label, key, cmd) in enumerate([
                ("Eingabe:", "input", self.choose_input),
                ("Ausgabe:", "output", self.choose_output),
                ("ffmpeg:", "ffmpeg", self.choose_ffmpeg),
            ]):
                ttk.Label(files, text=label).grid(row=r, column=0, sticky="w")
                ttk.Entry(files, textvariable=v[key]).grid(row=r, column=1, sticky="ew", **pad)
                ttk.Button(files, text="…", width=4, command=cmd).grid(row=r, column=2)
            ttk.Checkbutton(files, text="Vorhandene Datei überschreiben",
                            variable=v["overwrite"]).grid(row=3, column=1, sticky="w")

            # Preset
            pf = ttk.LabelFrame(root, text="Preset", padding=8)
            pf.grid(row=1, column=0, sticky="ew", **pad)
            cb = ttk.Combobox(pf, textvariable=v["preset_name"], values=list(PRESETS),
                              state="readonly", width=32)
            cb.pack(side="left")
            cb.bind("<<ComboboxSelected>>", lambda e: self.apply_preset())
            ttk.Label(pf, text="  (setzt Codecs & Dateiendung; danach frei anpassbar)").pack(side="left")

            # Video / Audio nebeneinander
            mid = ttk.Frame(root)
            mid.grid(row=2, column=0, sticky="ew")
            mid.columnconfigure(0, weight=1)
            mid.columnconfigure(1, weight=1)

            vf = ttk.LabelFrame(mid, text="Video", padding=8)
            vf.grid(row=0, column=0, sticky="nsew", **pad)
            self._row(vf, 0, "Codec:", ttk.Combobox(vf, textvariable=v["vcodec"], values=VIDEO_CODECS, width=18))
            self._row(vf, 1, "CRF (Qualität):", ttk.Spinbox(vf, from_=0, to=63, textvariable=v["crf"], width=8))
            self._row(vf, 2, "Bitrate (z.B. 4M):", ttk.Entry(vf, textvariable=v["vbitrate"], width=10))
            self._row(vf, 3, "Encoder-Preset:", ttk.Combobox(vf, textvariable=v["preset"], values=ENCODER_PRESETS,
                                                             state="readonly", width=12))
            self._row(vf, 4, "Auflösung:", ttk.Combobox(vf, textvariable=v["resolution"], values=RESOLUTIONS, width=24))
            self._row(vf, 5, "FPS (leer = orig.):", ttk.Entry(vf, textvariable=v["fps"], width=8))

            af = ttk.LabelFrame(mid, text="Audio", padding=8)
            af.grid(row=0, column=1, sticky="nsew", **pad)
            self._row(af, 0, "Codec:", ttk.Combobox(af, textvariable=v["acodec"], values=AUDIO_CODECS, width=16))
            self._row(af, 1, "Bitrate:", ttk.Combobox(af, textvariable=v["abitrate"],
                                                       values=["", "96k", "128k", "160k", "192k", "256k", "320k"],
                                                       width=8))

            tf = ttk.LabelFrame(mid, text="Schneiden (hh:mm:ss oder Sekunden)", padding=8)
            tf.grid(row=1, column=1, sticky="nsew", **pad)
            self._row(tf, 0, "Start:", ttk.Entry(tf, textvariable=v["start"], width=12))
            self._row(tf, 1, "Ende:", ttk.Entry(tf, textvariable=v["end"], width=12))

            ef = ttk.LabelFrame(mid, text="Zusätzliche Argumente", padding=8)
            ef.grid(row=1, column=0, sticky="nsew", **pad)
            ef.columnconfigure(0, weight=1)
            ttk.Entry(ef, textvariable=v["extra"]).grid(row=0, column=0, sticky="ew")
            ttk.Label(ef, text='z.B. -map 0 -metadata title="Mein Film"',
                      foreground="gray").grid(row=1, column=0, sticky="w")

            # Befehlsvorschau
            cf = ttk.LabelFrame(root, text="Befehl", padding=8)
            cf.grid(row=3, column=0, sticky="ew", **pad)
            cf.columnconfigure(0, weight=1)
            self.preview = tk.Text(cf, height=3, wrap="word", font=("Courier", 9))
            self.preview.grid(row=0, column=0, sticky="ew")
            ttk.Button(cf, text="Kopieren", command=self.copy_command).grid(row=0, column=1, padx=6, sticky="n")

            # Steuerung
            ctl = ttk.Frame(root)
            ctl.grid(row=4, column=0, sticky="ew", **pad)
            ctl.columnconfigure(2, weight=1)
            self.btn_start = ttk.Button(ctl, text="▶ Start", command=self.start)
            self.btn_start.grid(row=0, column=0)
            self.btn_stop = ttk.Button(ctl, text="■ Abbrechen", command=self.stop, state="disabled")
            self.btn_stop.grid(row=0, column=1, padx=6)
            self.progress = ttk.Progressbar(ctl, maximum=100)
            self.progress.grid(row=0, column=2, sticky="ew", padx=6)
            self.status = ttk.Label(ctl, text="Bereit", width=30)
            self.status.grid(row=0, column=3)

            # Log
            lf = ttk.LabelFrame(root, text="Log", padding=4)
            lf.grid(row=5, column=0, sticky="nsew", **pad)
            root.rowconfigure(5, weight=1)
            self.log = ScrolledText(lf, height=10, font=("Courier", 9), state="disabled")
            self.log.pack(fill="both", expand=True)

        @staticmethod
        def _row(parent, row: int, label: str, widget) -> None:
            ttk.Label(parent, text=label).grid(row=row, column=0, sticky="w", pady=2)
            widget.grid(row=row, column=1, sticky="w", padx=6, pady=2)

        # ---------- Logik ----------
        def options(self) -> Options:
            g = {k: var.get() for k, var in self.vars.items()}
            return Options(ffmpeg=g["ffmpeg"], input=g["input"], output=g["output"], overwrite=g["overwrite"],
                           vcodec=g["vcodec"], crf=g["crf"], vbitrate=g["vbitrate"], preset=g["preset"],
                           resolution=g["resolution"], fps=g["fps"], acodec=g["acodec"], abitrate=g["abitrate"],
                           start=g["start"], end=g["end"], extra=g["extra"])

        def update_preview(self) -> None:
            try:
                cmd = build_command(self.options())
                text = subprocess.list2cmdline(cmd) if os.name == "nt" else shlex.join(cmd)
            except ValueError as exc:  # z.B. unvollständige Anführungszeichen in Extra-Args
                text = f"Fehler in Zusatzargumenten: {exc}"
            self.preview.delete("1.0", "end")
            self.preview.insert("1.0", text)

        def apply_preset(self) -> None:
            p = PRESETS[self.vars["preset_name"].get()]
            for key in ("vcodec", "acodec", "crf", "preset", "abitrate"):
                self.vars[key].set(p.get(key, ""))
            self.vars["fps"].set(p.get("fps", ""))
            self.vars["resolution"].set(p.get("resolution", "Original"))
            self.vars["vbitrate"].set("")
            out = self.vars["output"].get()
            if out:
                self.vars["output"].set(os.path.splitext(out)[0] + p["ext"])
            elif self.vars["input"].get():
                self._suggest_output()

        def _suggest_output(self) -> None:
            inp = self.vars["input"].get()
            ext = PRESETS[self.vars["preset_name"].get()]["ext"]
            base = os.path.splitext(inp)[0]
            candidate = base + ext
            if os.path.abspath(candidate) == os.path.abspath(inp):
                candidate = base + "_konvertiert" + ext
            self.vars["output"].set(candidate)

        def choose_input(self) -> None:
            path = filedialog.askopenfilename(title="Eingabedatei wählen", filetypes=[
                ("Medien", "*.mp4 *.mkv *.mov *.avi *.webm *.flv *.wmv *.m4v *.mpg *.ts "
                           "*.mp3 *.wav *.flac *.aac *.m4a *.ogg *.opus *.gif"),
                ("Alle Dateien", "*.*")])
            if path:
                self.vars["input"].set(path)
                self._suggest_output()
                d = probe_duration(self._ffprobe(), path)
                self._log(f"Eingabe: {path}" + (f"  (Dauer {format_seconds(d)})" if d else "") + "\n")

        def choose_output(self) -> None:
            ext = PRESETS[self.vars["preset_name"].get()]["ext"]
            path = filedialog.asksaveasfilename(title="Ausgabedatei", defaultextension=ext,
                                                initialfile=os.path.basename(self.vars["output"].get()))
            if path:
                self.vars["output"].set(path)

        def choose_ffmpeg(self) -> None:
            path = filedialog.askopenfilename(title="ffmpeg-Programm wählen")
            if path:
                self.vars["ffmpeg"].set(path)

        def _ffprobe(self) -> str:
            ff = self.vars["ffmpeg"].get()
            d, name = os.path.split(ff)
            probe = os.path.join(d, name.replace("ffmpeg", "ffprobe")) if "ffmpeg" in name else "ffprobe"
            return probe if (os.path.exists(probe) or shutil.which(probe)) else "ffprobe"

        def copy_command(self) -> None:
            self.clipboard_clear()
            self.clipboard_append(self.preview.get("1.0", "end").strip())
            self.status.config(text="Befehl kopiert")

        def _log(self, text: str) -> None:
            self.log.config(state="normal")
            self.log.insert("end", text)
            self.log.see("end")
            self.log.config(state="disabled")

        def start(self) -> None:
            o = self.options()
            if not o.input or not os.path.isfile(o.input):
                messagebox.showerror("Fehler", "Bitte eine gültige Eingabedatei wählen.")
                return
            if not o.output:
                messagebox.showerror("Fehler", "Bitte eine Ausgabedatei angeben.")
                return
            if os.path.abspath(o.input) == os.path.abspath(o.output):
                messagebox.showerror("Fehler", "Eingabe und Ausgabe dürfen nicht identisch sein.")
                return
            if not (shutil.which(o.ffmpeg) or os.path.isfile(o.ffmpeg)):
                messagebox.showerror("Fehler", f"ffmpeg nicht gefunden: {o.ffmpeg}")
                return
            if os.path.exists(o.output) and not o.overwrite:
                messagebox.showerror("Fehler", "Ausgabedatei existiert bereits (Überschreiben ist deaktiviert).")
                return
            try:
                cmd = build_command(o)
            except ValueError as exc:
                messagebox.showerror("Fehler", f"Zusatzargumente ungültig: {exc}")
                return

            # Gesamtdauer für Fortschritt bestimmen (unter Berücksichtigung des Schnitts)
            total = probe_duration(self._ffprobe(), o.input)
            s, e = parse_time(o.start) or 0.0, parse_time(o.end)
            if total is not None:
                total = (min(e, total) if e else total) - s
            elif e:
                total = e - s
            self.duration = total if total and total > 0 else None

            self.progress.config(mode="determinate" if self.duration else "indeterminate", value=0)
            if not self.duration:
                self.progress.start(15)
            self._log("\n$ " + self.preview.get("1.0", "end").strip() + "\n")
            self.status.config(text="Läuft …")
            self.btn_start.config(state="disabled")
            self.btn_stop.config(state="normal")
            threading.Thread(target=self._worker, args=(cmd,), daemon=True).start()

        def _worker(self, cmd: list[str]) -> None:
            flags = subprocess.CREATE_NO_WINDOW if os.name == "nt" else 0
            try:
                self.proc = subprocess.Popen(cmd, stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                                             stdin=subprocess.PIPE, text=True, errors="replace",
                                             bufsize=1, creationflags=flags)
            except OSError as exc:
                self.msgs.put(("log", f"Start fehlgeschlagen: {exc}\n"))
                self.msgs.put(("done", -1))
                return

            def read_stderr() -> None:
                for line in self.proc.stderr:
                    self.msgs.put(("log", line))
            t = threading.Thread(target=read_stderr, daemon=True)
            t.start()

            info: dict[str, str] = {}
            for line in self.proc.stdout:  # -progress pipe:1 liefert key=value-Zeilen
                key, _, val = line.strip().partition("=")
                info[key] = val
                if key == "progress":
                    self.msgs.put(("progress", dict(info)))
            rc = self.proc.wait()
            t.join(timeout=2)
            self.msgs.put(("done", rc))

        def _poll(self) -> None:
            try:
                while True:
                    kind, data = self.msgs.get_nowait()
                    if kind == "log":
                        self._log(data)
                    elif kind == "progress":
                        self._on_progress(data)
                    elif kind == "done":
                        self._on_done(data)
            except queue.Empty:
                pass
            self.after(100, self._poll)

        def _on_progress(self, info: dict) -> None:
            us = info.get("out_time_us") or info.get("out_time_ms")
            try:
                cur = int(us) / 1_000_000
            except (TypeError, ValueError):
                return
            speed = info.get("speed", "").strip()
            if self.duration:
                pct = max(0.0, min(100.0, cur / self.duration * 100))
                self.progress.config(value=pct)
                eta = ""
                try:
                    sp = float(speed.rstrip("x"))
                    if sp > 0:
                        eta = f"  ETA {format_seconds((self.duration - cur) / sp)}"
                except ValueError:
                    pass
                self.status.config(text=f"{pct:5.1f} %  {speed}{eta}")
            else:
                self.status.config(text=f"{format_seconds(cur)}  {speed}")

        def _on_done(self, rc: int) -> None:
            self.progress.stop()
            self.btn_start.config(state="normal")
            self.btn_stop.config(state="disabled")
            cancelled = getattr(self, "_cancelled", False)
            self._cancelled = False
            self.proc = None
            if rc == 0:
                self.progress.config(mode="determinate", value=100)
                self.status.config(text="Fertig ✔")
                self._log("\n✔ Erfolgreich abgeschlossen.\n")
            elif cancelled:
                self.progress.config(mode="determinate", value=0)
                self.status.config(text="Abgebrochen")
                self._log("\n✖ Abgebrochen.\n")
            else:
                self.status.config(text=f"Fehler (Code {rc})")
                self._log(f"\n✖ ffmpeg beendet mit Code {rc}.\n")

        def stop(self) -> None:
            if self.proc and self.proc.poll() is None:
                self._cancelled = True
                try:
                    self.proc.stdin.write("q")  # sauberes Beenden
                    self.proc.stdin.flush()
                except (OSError, ValueError):
                    pass
                self.after(3000, lambda p=self.proc: p and p.poll() is None and p.kill())

        def _on_close(self) -> None:
            if self.proc and self.proc.poll() is None:
                if not messagebox.askyesno("Beenden", "Konvertierung läuft noch. Abbrechen und schließen?"):
                    return
                self.proc.kill()
            self.destroy()

    App().mainloop()


if __name__ == "__main__":
    try:
        run_gui()
    except ImportError:
        sys.exit("Tkinter ist nicht installiert (z.B. 'sudo apt install python3-tk').")
