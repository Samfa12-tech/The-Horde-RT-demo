"""On-demand local voice recognition. The game and phone do not load this model."""
import collections
import hashlib
import os
from pathlib import Path
import shutil
import tempfile
import time
import urllib.request
import winsound

import numpy as np
import sounddevice as sd
from pywhispercpp.model import Model

MODEL = "ggml-base.en-q5_1.bin"
DIGEST = "4baf70dd0d7c4247ba2b81fafd9c01005ac77c2f9ef064e00dcf195d0e2fdd2f"


def model(directory):
    directory.mkdir(parents=True, exist_ok=True)
    path = directory / MODEL
    if not path.is_file():
        with tempfile.NamedTemporaryFile(dir=directory, delete=False) as out:
            partial = Path(out.name)
        try:
            url = "https://huggingface.co/ggerganov/whisper.cpp/resolve/main/" + MODEL
            with urllib.request.urlopen(url, timeout=45) as src, partial.open("wb") as dst:
                shutil.copyfileobj(src, dst)
            with partial.open("rb") as f:
                if hashlib.file_digest(f, "sha256").hexdigest() != DIGEST:
                    raise RuntimeError("The downloaded speech model did not match its checksum.")
            os.replace(partial, path)
        finally:
            partial.unlink(missing_ok=True)
    else:
        with path.open("rb") as f:
            if hashlib.file_digest(f, "sha256").hexdigest() != DIGEST:
                raise RuntimeError(f"The speech model is damaged: {path}")
    return Model(str(path), n_threads=2, language="en", no_context=True, print_progress=False,
                 print_timestamps=False, redirect_whispercpp_logs_to=None, context_params={"use_gpu": False})


def transcribe(recognizer, mono, rate):
    if rate != 16000:
        mono = np.interp(np.arange(0, len(mono), rate/16000), np.arange(len(mono)), mono)
    segments = recognizer.transcribe(np.asarray(mono, dtype=np.float32))
    return " ".join(s.text.strip() for s in segments if s.text.strip())


def hear(recognizer, status=lambda message: None):
    try:
        return capture_note(recognizer, status)
    except sd.PortAudioError as exc:
        raise RuntimeError(f"Could not record from the laptop microphone: {exc}") from exc


def capture_note(recognizer, status):
    rate = round(sd.query_devices(kind="input")["default_samplerate"])
    block = round(rate * .05)
    lead = collections.deque(maxlen=5)
    samples = []
    last_voice = started = time.monotonic()
    status("Listening. Speak after the tone.")
    winsound.Beep(700, 90)
    with sd.InputStream(samplerate=rate, channels=1, dtype="float32", blocksize=block) as mic:
        while time.monotonic()-started < 15:
            data, overflow = mic.read(block)
            if overflow:
                raise RuntimeError("The microphone dropped samples; please repeat the note.")
            chunk = data[:, 0].copy()
            now = time.monotonic()
            voiced = np.sqrt(np.mean(chunk*chunk)) > .006
            if not samples:
                lead.append(chunk)
                if voiced:
                    samples.extend(lead)
                elif now-started > 5:
                    return ""
            else:
                samples.append(chunk)
            if voiced:
                last_voice = now
            if samples and now-last_voice > 1:
                break
    if not samples:
        return ""
    status("Transcribing your note…")
    return transcribe(recognizer, np.concatenate(samples), rate)
