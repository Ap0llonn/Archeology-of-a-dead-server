"""Makes the ending's sounds, original to this game (no samples). Needs numpy; Blender's Python has it:
    /Applications/Blender.app/Contents/Resources/5.3/python/bin/python3.13 make_sounds.py
S_Ending_Swell: lamps buzzing and city traffic, louder and louder, cut dead. S_Ending_Waves and S_Ending_Music loop.
"""
import os
import wave
import numpy as np

SR = 44100
rng = np.random.default_rng(11)
hz = lambda m: 440 * 2 ** ((m - 69) / 12)

def noise(n, lo, hi, slope=0.0):
    F = np.fft.rfft(rng.normal(size=n)); f = np.fft.rfftfreq(n, 1 / SR)
    g = 1 / (1 + (lo / np.maximum(f, 1)) ** 4) / (1 + (f / hi) ** 4) * np.maximum(f / 500, .02) ** slope
    x = np.fft.irfft(F * g, n)
    return x / x.std()

def save(name, x, peak):
    x = x / np.abs(x).max() * peak
    with wave.open(os.path.join(os.path.dirname(os.path.abspath(__file__)), name + '.wav'), 'wb') as w:
        w.setnchannels(2); w.setsampwidth(2); w.setframerate(SR)
        w.writeframes((x.T * 32767).astype('<i2').tobytes())

# ---------------------------------------------------------------- swell (SwellSeconds in EndingSubsystem.h)
D = 9.0; n = int(D * SR); t = np.arange(n) / SR; up = t / D
buzz = sum(np.sin(2 * np.pi * 120 * k * t + k) / k ** .8 * (1 if k < 6 else up ** 2) for k in range(1, 26))
buzz += .5 * noise(n, 2500, 7000) * (np.sin(2 * np.pi * 60 * t) ** 8)
whine = np.sin(2 * np.pi * np.cumsum(600 + 1500 * up ** 2) / SR) * up ** 3
out = np.stack([buzz, buzz]) * (.01 + .16 * up ** 2) + whine * .12
out += np.stack([noise(n, 50, 350), noise(n, 50, 350)]) * (.05 + .5 * up ** 2)          # distant traffic
for s in (-.5, 1.2, 2.6, 3.6, 4.5, 5.2, 5.9, 6.5, 7.0, 7.5, 7.9, 8.3):                    # cars and trucks going by, closer and closer
    w = rng.uniform(.5, .9); c = s + 1.0; e = 1 / (1 + ((t - c) / w) ** 2) ** 1.5
    body = noise(n, 90, rng.uniform(900, 1800), -.4) * 1.0
    f = rng.uniform(55, 95) * (1.06 - .12 / (1 + np.exp(-(t - c) * 4)))
    body += 1.1 * sum(np.sin(2 * np.pi * k * np.cumsum(f) / SR) / k for k in (1, 2, 3, 4))
    pan = np.clip(.5 + rng.choice([-1, 1]) * (t - c) * .35, .1, .9)
    out += np.stack([np.sqrt(1 - pan), np.sqrt(pan)]) * body * e * (.04 + .42 * min(c / D, 1) ** 2)
for s, d, f, p in ((3.4, .5, 330, .2), (5.3, .25, 392, .8), (5.7, .6, 392, .8), (6.8, 2.2, 311, .3), (7.6, 1.4, 415, .75)):   # horns
    e = np.clip((t - s) / .02, 0, 1) * np.clip((s + d - t) / .05, 0, 1)
    h = sum(np.sin(2 * np.pi * f * r * k * t) / k for r in (1, 1.26) for k in range(1, 8))
    out += np.array([[1 - p], [p]]) * h * e * .17 * (s / D) ** 1.5
out *= np.clip(t / 1.0, 0, 1) * np.clip((D - t) / .006, 0, 1)
save('S_Ending_Swell', np.tanh(out * .8), .9)

# ---------------------------------------------------------------- waves, loops
D = 40; n = D * SR; t = np.arange(n) / SR
out = np.stack([noise(n, 60, 500, -.3), noise(n, 60, 500, -.3)]) * .10
for k, s in enumerate((0.5, 8.6, 16.1, 25.0, 32.4)):
    g = rng.uniform(.75, 1.1); pan = (.4, .6, .45, .58, .5)[k]
    u = (t - s) % D
    swell = np.clip(u / 3.0, 0, 1) ** 2.2 * np.where(u < 3.0, 1, np.exp(-(u - 3.0) / 1.1))     # builds and breaks
    wash = np.where(u > 2.7, (1 - np.exp(-np.maximum(u - 2.7, 0) / .35)) * np.exp(-np.maximum(u - 2.7, 0) / 2.6), 0)   # foam up the sand
    fizz = np.where(u > 4.2, (1 - np.exp(-np.maximum(u - 4.2, 0) / .8)) * np.exp(-np.maximum(u - 4.2, 0) / 1.8), 0)    # and back down
    for c, p in ((0, 1 - pan), (1, pan)):
        out[c] += g * np.sqrt(2 * p) * (.55 * swell * noise(n, 80, 900, -.3) + .30 * wash * noise(n, 500, 4500) + .10 * fizz * noise(n, 3000, 9000))
save('S_Ending_Waves', out, .8)

# ---------------------------------------------------------------- music, loops: ukulele, bass and steel guitar
BPM = 88; B = 60 / BPM
CH = {'C': (67, 60, 64, 72), 'C7': (67, 60, 64, 70), 'A7': (67, 61, 64, 69), 'D7': (66, 62, 69, 72), 'G7': (67, 62, 65, 71), 'F': (69, 60, 65, 69), 'Fm': (68, 60, 65, 72), 'Am': (69, 60, 64, 69)}
ROOT = {'C': 48, 'C7': 48, 'A7': 45, 'D7': 50, 'G7': 43, 'F': 41, 'Fm': 41, 'Am': 45}
BARS = ['D7 G7', 'C', 'C', 'C', 'A7', 'A7', 'D7', 'G7', 'C Am', 'D7 G7', 'C', 'C7', 'F', 'Fm', 'C', 'A7', 'D7 G7', 'C']
N = int(len(BARS) * 4 * B * SR); dry = np.zeros((2, N))
def put(beat, sig, gain, pan):
    i = (int((beat * B + rng.normal(0, .004)) * SR) + np.arange(len(sig))) % N
    np.add.at(dry[0], i, sig * gain * np.sqrt(1 - pan)); np.add.at(dry[1], i, sig * gain * np.sqrt(pan))

def pluck(m, sec, bright, loss):
    """A plucked string (Karplus-Strong), one period at a time."""
    p = SR / hz(m); L = int(p)
    b = rng.uniform(-1, 1, L)
    for _ in range(bright):
        b = .5 * (b + np.roll(b, 1))
    pos = max(1, int(L * .18)); b = b - np.roll(b, pos)                # plucked near the bridge
    out = []
    for _ in range(int(sec * hz(m)) + 1):
        out.append(b)
        b = loss * .5 * (b + np.roll(b, 1))
    x = np.concatenate(out); real = SR / (L + .5)                       # the averaging adds half a sample
    idx = np.arange(0, len(x) - 2, hz(m) / real); x = np.interp(idx, np.arange(len(x)), x)
    return x[:int(sec * SR)] / (np.abs(x).max() + 1e-9) * np.clip((sec - np.arange(len(x[:int(sec * SR)])) / SR) / .05, 0, 1)

swing = lambda x: np.floor(x) + (.62 if x % 1 else 0)
for bar, names in enumerate(BARS):
    names = names.split()
    at = lambda beat: names[min(int(beat // (4 / len(names))), len(names) - 1)]
    for beat, up_, g in ((0, 0, .55), (1, 0, 1), (1.5, 1, .5), (2.5, 1, .55), (3, 0, .9), (3.5, 1, .5)):
        notes = CH[at(beat)]
        for k, m in enumerate(notes[::-1] if up_ else notes):
            put(bar * 4 + swing(beat) + k * (.022 if not up_ else .016), pluck(m, .9, 1, .990), g * .10, .34)
    for beat in (0, 2):
        c = at(beat); m = ROOT[c] if beat == 0 or len(names) > 1 else (ROOT[c] + 7 if ROOT[c] < 46 else ROOT[c] - 5)
        u = np.arange(int(1.7 * B * SR)) / SR
        put(bar * 4 + beat, sum(a * np.sin(2 * np.pi * hz(m) * k * u) * np.exp(-u * (1.2 + k * .8)) for k, a in ((1, 1), (2, .4), (3, .12))) * np.clip(u / .006, 0, 1) * np.clip((u[-1] - u) / .05, 0, 1), .22, .5)

def steel(m, beats, start):
    """Slides up (or down) to the note, then a wide slow vibrato."""
    d = beats * B + .35; u = np.arange(int(d * SR)) / SR
    glide = (start - m) * (1 - 1 / (1 + np.exp(-(u - .11) * 38)))
    vib = .22 * np.clip((u - .3) / .5, 0, 1) * np.sin(2 * np.pi * 5.3 * u)
    ph = 2 * np.pi * np.cumsum(hz(m + glide + vib)) / SR
    x = sum(a * np.sin(ph * k) * np.exp(-u * (.35 + .55 * k)) for k, a in ((1, 1), (2, .55), (3, .32), (4, .16), (5, .09), (6, .05)))
    return x * np.clip(u / .012, 0, 1) * np.clip((d - u) / .3, 0, 1)

MEL = [  # (bar, beat, beats, note, slides from)
 (1,0,3,76,74),(1,3,1,79,78),(2,0,2,76,79),(2,2,1,74,74),(2,3,1,72,72),(3,0,3,67,64),(3,3,1,72,71),
 (4,0,3,73,70),(4,3,1,76,75),(5,0,2,81,76),(5,2,1,79,79),(5,3,1,76,76),(6,0,3,78,74),(6,3,1,76,76),(7,0,2,77,76),(7,2,1,74,74),(7,3,1,71,71),
 (8,0,4,72,67),(9,0,1,78,76),(9,1,1,74,74),(9,2,2,71,74),(10,0,3,76,74),(10,3,1,79,78),(11,0,2,82,79),(11,2,1,79,79),(11,3,1,76,76),
 (12,0,3,81,77),(12,3,1,77,77),(13,0,3,80,81),(13,3,1,77,77),(14,0,2,79,77),(14,2,2,76,79),(15,0,1,73,72),(15,1,1,76,76),(15,2,2,79,76),
 (16,0,2,78,76),(16,2,2,77,78),(17,0,3.5,84,76),(0,0,2,78,74),(0,2,2,79,77)]
for bar, beat, beats, m, start in MEL:
    names = BARS[bar].split(); chord = CH[names[min(int(beat // (4 / len(names))), len(names) - 1)]]
    low = max((c + o for c in chord for o in (-12, 0, 12) if c + o <= m - 3), default=m - 4)
    put(bar * 4 + beat, steel(m, beats, start), .20, .62)
    put(bar * 4 + beat, steel(low, beats, low + start - m), .10, .62)

def reverb(x):      # circular, so the loop stays seamless
    out = np.zeros_like(x)
    for c in (0, 1):
        k = int(1.8 * SR); u = np.arange(k) / SR
        ir = noise(k, 250, 5000) * np.exp(-u / .42) * np.clip((u - .015) / .02, 0, 1); ir /= np.sqrt((ir ** 2).sum())
        out[c] = np.fft.irfft(np.fft.rfft(x[c]) * np.fft.rfft(ir, N), N)
    return out
save('S_Ending_Music', np.tanh((dry + .30 * reverb(dry)) * 1.2), .8)
