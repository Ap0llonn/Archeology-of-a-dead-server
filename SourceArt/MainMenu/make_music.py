"""Compose S_MenuMusic.wav: quiet office muzak, original to this game (no samples, nothing borrowed).

Needs numpy; Blender's Python has it:
    /Applications/Blender.app/Contents/Resources/5.3/python/bin/python3.13 make_music.py
32 bars, AABA. Everything is mixed into a circular buffer, so it loops without a seam.
"""
import os
import wave

import numpy as np

SR, BPM = 44100, 104
BEAT = 60 / BPM
N = int(round(32 * 4 * BEAT * SR))
rng = np.random.default_rng(7)
keys, bass, vibes, perc = (np.zeros(N) for _ in range(4))


def hz(m):
    return 440 * 2 ** ((m - 69) / 12)


def put(buf, beat, sig, gain):
    s = int(beat * BEAT * SR) + int(rng.normal(0, .004) * SR)   # a little human timing
    np.add.at(buf, np.arange(s, s + len(sig)) % N, sig * gain)


def env(t, attack, decay, hold):
    rel = np.clip((hold + .12 - t) / .12, 0, 1)
    return np.clip(t / attack, 0, 1) * np.exp(-t / decay) * rel


def epiano(m, beats):
    d = beats * BEAT
    t = np.arange(int((d + .12) * SR)) / SR
    f = hz(m)
    mod = np.sin(2 * np.pi * f * t) * 1.1 * np.exp(-t / .35) + .12 * np.sin(2 * np.pi * 14 * f * t) * np.exp(-t / .05)
    return np.sin(2 * np.pi * f * t + mod) * env(t, .006, 1.3, d)


def upright(m, beats):
    d = beats * BEAT
    t = np.arange(int((d + .12) * SR)) / SR
    f = hz(m)
    return sum(a * np.sin(2 * np.pi * f * k * t) * np.exp(-t * k * .8) for k, a in ((1, 1), (2, .45), (3, .18))) * env(t, .008, 1.0, d)


def vibe(m, beats):
    d = beats * BEAT + .5
    t = np.arange(int((d + .12) * SR)) / SR
    f = hz(m)
    trem = 1 + .22 * np.sin(2 * np.pi * 4.6 * t)
    return (np.sin(2 * np.pi * f * t) + .18 * np.sin(2 * np.pi * 4 * f * t) * np.exp(-t / .12)) * trem * env(t, .004, .9, d)


def noise(sec, lo, hi):
    n = int(sec * SR)
    F = np.fft.rfft(rng.normal(size=n))
    fr = np.fft.rfftfreq(n, 1 / SR)
    F[(fr < lo) | (fr > hi)] = 0
    x = np.fft.irfft(F, n)
    return x / np.abs(x).max()


# root (bass), voicing
C = {"D": (38, (54, 57, 61, 64)), "Bm": (35, (54, 57, 61, 62)), "Em": (40, (55, 59, 62, 66)), "A7": (33, (55, 59, 61, 66)),
     "F#m": (42, (52, 57, 61, 64)), "B7": (35, (51, 57, 61, 66)), "G": (43, (54, 59, 62, 66)), "Gm6": (43, (52, 58, 62, 69))}
A = "D Bm Em A7 F#m B7 Em A7".split()
B = "G Gm6 F#m Bm Em A7 F#m A7".split()
form = A + A + B + A
for bar, name in enumerate(form):
    root, voicing = C[name]
    b = bar * 4
    for at, ln in ((0, 1.2), (1.5, .8), (3, .9)) if bar % 2 == 0 else ((.5, 1), (2, 1.1), (3.5, .45)):
        for i, m in enumerate(voicing):
            put(keys, b + at + i * .012, epiano(m, ln), .17)
    fifth = root + 7 if root < 40 else root - 5
    for at, m, ln in ((0, root, 1.4), (1.5, fifth, .45), (2, fifth, 1.4), (3.5, root, .45)):
        put(bass, b + at, upright(m, ln), .42)
    for k in range(8):
        n = noise(.07, 5000, 11000)
        put(perc, b + k / 2, n * np.exp(-np.arange(len(n)) / SR / .022), .10 if k % 2 else .055)
    for at in (0, 1.5, 3) if bar % 2 == 0 else (1, 2.5):     # cross-stick
        t = np.arange(int(.06 * SR)) / SR
        put(perc, b + at, np.sin(2 * np.pi * 1650 * t) * np.exp(-t / .009), .13)

# melody: (bar, beat, note, beats)
a1 = [(0, 1, 73, .5), (0, 1.5, 74, .5), (0, 2, 78, 2), (1, 1.5, 76, .5), (1, 2, 74, 1.5), (2, .5, 71, .5), (2, 1, 74, .5),
      (2, 1.5, 79, 2), (3, 1.5, 78, .5), (3, 2, 73, 2), (4, 1, 76, 1), (4, 2.5, 73, 1.5), (5, 1, 75, .5), (5, 1.5, 78, 2),
      (6, .5, 74, .5), (6, 1, 71, 1), (6, 2.5, 67, 1), (7, 1, 69, 2.5)]
b1 = [(0, 0, 78, 1.5), (0, 2, 74, 1.5), (1, 0, 76, 1.5), (1, 2, 70, 2), (2, 1, 69, .5), (2, 1.5, 73, .5), (2, 2, 76, 2),
      (3, 1, 74, 2), (4, .5, 71, .5), (4, 1, 74, .5), (4, 1.5, 78, 2), (5, 1, 76, 1), (5, 2.5, 73, 1), (6, 1, 73, 2.5)]
for start, mel in ((0, a1), (16, b1), (24, a1)):              # the second A leaves room: keys alone
    for bar, beat, m, ln in mel:
        put(vibes, (start + bar) * 4 + beat, vibe(m, ln), .20)

dry = keys + bass + vibes + perc
# small room, wrapped round the loop
ir = rng.normal(size=int(1.1 * SR)) * np.exp(-np.arange(int(1.1 * SR)) / SR / .22)
ir /= np.sqrt((ir ** 2).sum())
pad = np.zeros(N)
pad[:len(ir)] = ir
F = np.fft.rfft(dry) + .28 * np.fft.rfft(keys + vibes + .4 * perc) * np.fft.rfft(pad)
# a little ceiling speaker: no deep bass, soft top
fr = np.fft.rfftfreq(N, 1 / SR)
F *= (fr / 110) ** 2 / (1 + (fr / 110) ** 2) / np.sqrt(1 + (fr / 4200) ** 4)
out = np.fft.irfft(F, N)
out = np.tanh(out / np.abs(out).max() * 1.3)
out *= .7 / np.abs(out).max()
path = os.path.join(os.path.dirname(os.path.abspath(__file__)), "S_MenuMusic.wav")
with wave.open(path, "wb") as w:
    w.setnchannels(1); w.setsampwidth(2); w.setframerate(SR)
    w.writeframes((out * 32767).astype("<i2").tobytes())
print("seconds", N / SR, "rms dBFS", 20 * np.log10(np.sqrt((out ** 2).mean())), "seam step", abs(out[0] - out[-1]), "max step", np.abs(np.diff(out)).max())
