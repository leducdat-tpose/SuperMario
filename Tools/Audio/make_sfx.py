"""Synthesizes the game's original sound effects into SuperMario/Content/Audio (16-bit mono WAV).

Every sound is built here from simple waveforms (square, triangle, noise) with pitch sweeps and
envelopes; nothing is sampled. Run:  python Tools/Audio/make_sfx.py
"""
import math
import random
import struct
import wave
from pathlib import Path

RATE = 22050
OUT = Path(__file__).resolve().parents[2] / "SuperMario" / "Content" / "Audio"


def square(phase, duty=0.5):
    return 1.0 if (phase % 1.0) < duty else -1.0


def triangle(phase):
    p = phase % 1.0
    return 4 * p - 1 if p < 0.5 else 3 - 4 * p


def tone(duration, freq_from, freq_to=None, wave_fn=square, volume=0.35, attack=0.005, release=0.05, curve=1.0):
    """A tone gliding from freq_from to freq_to (curve > 1 bends the glide late), with a linear envelope."""
    freq_to = freq_from if freq_to is None else freq_to
    n = int(duration * RATE)
    out, phase = [], 0.0
    for i in range(n):
        t = i / n
        freq = freq_from + (freq_to - freq_from) * (t ** curve)
        phase += freq / RATE
        env = min(1.0, i / (attack * RATE + 1)) * min(1.0, (n - i) / (release * RATE + 1))
        out.append(wave_fn(phase) * env * volume)
    return out


def noise(duration, volume=0.3, release=0.1, step=1):
    """White noise; step > 1 holds each value for several samples (a lower, rougher noise)."""
    n = int(duration * RATE)
    out, value = [], 0.0
    rnd = random.Random(7)
    for i in range(n):
        if i % step == 0:
            value = rnd.uniform(-1, 1)
        env = min(1.0, (n - i) / (release * RATE + 1))
        out.append(value * env * volume)
    return out


def notes(sequence, note_len, wave_fn=square, volume=0.3):
    """Short notes back to back; sequence holds frequencies in Hz (0 = rest)."""
    out = []
    for freq in sequence:
        out += tone(note_len, freq, wave_fn=wave_fn, volume=volume, release=note_len / 3) if freq else [0.0] * int(note_len * RATE)
    return out


def mix(*parts):
    n = max(len(p) for p in parts)
    return [max(-1.0, min(1.0, sum(p[i] for p in parts if i < len(p)))) for i in range(n)]


def save(name, samples):
    OUT.mkdir(parents=True, exist_ok=True)
    with wave.open(str(OUT / f"{name}.wav"), "wb") as f:
        f.setnchannels(1)
        f.setsampwidth(2)
        f.setframerate(RATE)
        f.writeframes(b"".join(struct.pack("<h", int(s * 32767)) for s in samples))


def note(n):
    """Frequency of a note n semitones above A4 (440 Hz)."""
    return 440.0 * 2 ** (n / 12)


SOUNDS = {
    # A quick rising chirp.
    "Jump": lambda: tone(0.16, 300, 700, wave_fn=lambda p: square(p, 0.25), curve=0.6),
    # Two bright notes.
    "Coin": lambda: notes([note(14), note(21)], 0.07, lambda p: square(p, 0.25)) + tone(0.12, note(21), volume=0.2, release=0.12),
    # A short low thump with a falling pitch.
    "Stomp": lambda: mix(tone(0.09, 260, 90, wave_fn=triangle, volume=0.5), noise(0.05, 0.15, 0.04, step=4)),
    # A sharp tick.
    "Kick": lambda: mix(tone(0.06, 900, 400, wave_fn=lambda p: square(p, 0.5), volume=0.25), noise(0.04, 0.12, 0.03)),
    # A burst of rough noise.
    "Break": lambda: noise(0.22, 0.35, 0.2, step=3),
    # A rising arpeggio.
    "PowerUp": lambda: notes([note(n) for n in (0, 4, 7, 12, 16, 19, 24)], 0.045, lambda p: square(p, 0.5), 0.25),
    # A falling arpeggio.
    "PowerDown": lambda: notes([note(n) for n in (12, 7, 3, 0, -5)], 0.06, lambda p: square(p, 0.5), 0.25),
    # A slow falling line.
    "Die": lambda: notes([note(n) for n in (5, 4, 2, 0, -2, -5, 0, -12)], 0.09, triangle, 0.4),
    # Two soft notes.
    "Pause": lambda: notes([note(7), 0, note(7)], 0.06, triangle, 0.35),
    # A bright rising run.
    "OneUp": lambda: notes([note(n) for n in (7, 11, 14, 19, 23, 26)], 0.06, lambda p: square(p, 0.25), 0.25),
    # A short fanfare.
    "Clear": lambda: notes([note(n) for n in (0, 4, 7, 12, 0, 12, 16, 19, 24)], 0.08, lambda p: square(p, 0.5), 0.25)
    + tone(0.4, note(24), wave_fn=lambda p: square(p, 0.5), volume=0.2, release=0.3),
}


if __name__ == "__main__":
    for name, build in SOUNDS.items():
        save(name, build())
        print("wrote", OUT / f"{name}.wav")
