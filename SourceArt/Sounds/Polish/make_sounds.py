"""Builds the sound-polish WAVs from the raw CC0 downloads in raw/. Safe to run again.

    python3 SourceArt/Sounds/Polish/make_sounds.py

Needs only macOS afconvert (decodes mp3/ogg/flac to 48 kHz 16-bit WAV in a temp folder) and the Python
standard library. Writes 16-bit PCM 48 kHz WAVs next to this script:

  S_ComputerHum.wav    mono, ~10.8 s seamless loop: the generator loop (its ends joined with a 50 ms
                       equal-power crossfade, as the decoded mp3 jumps there) twice, 60 Hz high-pass and
                       4 kHz low-pass (a muffled PC fan), peak -12 dBFS
  S_ComputerLogin.wav  mono, 1.3 s: Kenney maximize_008 (330 Hz) at 0 s, peak -14 dBFS, then 1.1 s of
                       hard-drive chatter from qubodup-edev at 0.12 s, peak -12 dBFS, 5 ms in / 150 ms out
  S_TensionDrone.wav   stereo seamless loop: Insistent.ogg from 10 s (after its fade-in) to 122 s (before its
                       fade-out), last 3 s crossfaded equal-power into the first 3 s, peak -3 dBFS
"""
import array
import math
import os
import struct
import subprocess
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
RAW = os.path.join(HERE, "raw")
SR = 48000


# io --------------------------------------------------------------------------
def decode(name):
    """Returns a list of channels (lists of floats, -1..1) at 48 kHz."""
    with tempfile.TemporaryDirectory() as tmp:
        out = os.path.join(tmp, "x.wav")
        subprocess.run(["afconvert", "-f", "WAVE", "-d", f"LEI16@{SR}", os.path.join(RAW, name), out], check=True)
        data = open(out, "rb").read()
    i, ch = 12, 1
    while i < len(data):  # afconvert writes WAVE_FORMAT_EXTENSIBLE, which the wave module of older Pythons refuses
        cid, size = data[i:i + 4], struct.unpack("<I", data[i + 4:i + 8])[0]
        if cid == b"fmt ":
            ch, sr = struct.unpack("<HI", data[i + 10:i + 16])
            assert sr == SR, sr
        if cid == b"data":
            a = array.array("h")
            a.frombytes(data[i + 8:i + 8 + size])
            return [[v / 32768.0 for v in a[c::ch]] for c in range(ch)]
        i += 8 + size + (size & 1)
    raise RuntimeError("no data chunk in " + name)


def write(name, chans):
    n, ch = len(chans[0]), len(chans)
    a = array.array("h", [0]) * (n * ch)
    for c, x in enumerate(chans):
        a[c::ch] = array.array("h", (max(-32768, min(32767, int(round(v * 32767)))) for v in x))
    path = os.path.join(HERE, name)
    with open(path, "wb") as f:
        body = a.tobytes()
        f.write(b"RIFF" + struct.pack("<I", 36 + len(body)) + b"WAVE")
        f.write(b"fmt " + struct.pack("<IHHIIHH", 16, 1, ch, SR, SR * ch * 2, ch * 2, 16))
        f.write(b"data" + struct.pack("<I", len(body)) + body)
    peak = max(max(abs(v) for v in x) for x in chans)
    rms = math.sqrt(sum(v * v for x in chans for v in x) / (n * ch))
    print(f"{name}: {ch} ch, {n / SR:.3f} s, peak {db(peak):.1f} dBFS, RMS {db(rms):.1f} dBFS")


# dsp -------------------------------------------------------------------------
def db(v):
    return 20 * math.log10(max(v, 1e-12))


def gain_to_peak(chans, peak_db):
    g = 10 ** (peak_db / 20) / max(max(abs(v) for v in x) for x in chans)
    return [[v * g for v in x] for x in chans]


def biquad(x, kind, f0, q=0.7071):
    """RBJ cookbook high-pass / low-pass."""
    w = 2 * math.pi * f0 / SR
    al, cw = math.sin(w) / (2 * q), math.cos(w)
    if kind == "lp":
        b = ((1 - cw) / 2, 1 - cw, (1 - cw) / 2)
    else:
        b = ((1 + cw) / 2, -(1 + cw), (1 + cw) / 2)
    a0, a1, a2 = 1 + al, -2 * cw, 1 - al
    b0, b1, b2 = b[0] / a0, b[1] / a0, b[2] / a0
    a1, a2 = a1 / a0, a2 / a0
    y, x1, x2, y1, y2 = [], 0.0, 0.0, 0.0, 0.0
    for v in x:
        o = b0 * v + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2
        x2, x1, y2, y1 = x1, v, y1, o
        y.append(o)
    return y


def loop_crossfade(x, f):
    """Equal-power: the last f samples fade into the first f, so the result loops without a seam
    (it ends on what came just before the old tail, and starts on the old tail)."""
    n = len(x)
    y = x[:n - f]
    for i in range(f):
        t = (i + 0.5) / f * math.pi / 2
        y[i] = x[i] * math.sin(t) + x[n - f + i] * math.cos(t)
    return y


def fade(x, fin, fout):
    x = list(x)
    for i in range(min(fin, len(x))):
        x[i] *= i / fin
    for i in range(min(fout, len(x))):
        x[len(x) - 1 - i] *= i / fout
    return x


def seam_jump(x):
    """Jump across the loop point, against the median step inside the sound."""
    steps = sorted(abs(x[i + 1] - x[i]) for i in range(0, len(x) - 1, 7))
    return abs(x[0] - x[-1]) / max(steps[len(steps) // 2], 1e-9)


# sounds ----------------------------------------------------------------------
def computer_hum():
    src = decode("loop_generator_1.mp3")[0]
    jump = seam_jump(src)
    print(f"generator loop {len(src) / SR:.3f} s, seam jump = {jump:.1f}x the median step")
    if jump > 2.0:  # the mp3 decode does not wrap cleanly: seal the loop before it is repeated
        src = loop_crossfade(src, int(0.050 * SR))
        print(f"  50 ms crossfade applied, now {seam_jump(src):.1f}x")
    n = len(src)
    # filter three copies and keep the last two: the filters are in their periodic steady state, so the
    # filtered loop (and its middle) still wraps around without a click
    y = biquad(biquad(src * 3, "hp", 60.0), "lp", 4000.0)[n:]
    print(f"hum seam jump after filtering = {seam_jump(y):.1f}x, middle = "
          f"{abs(y[n] - y[n - 1]) / (abs(y[n - 1] - y[n - 2]) + 1e-9):.1f}x the step before it")
    write("S_ComputerHum.wav", gain_to_peak([y], -12.0))


def computer_login():
    beep = gain_to_peak(decode("kenney_interfaceSounds/maximize_008.ogg"), -14.0)[0]
    drive = decode("qubodup-edev.flac")[0][:int(1.1 * SR)]
    drive = gain_to_peak([fade(drive, int(0.005 * SR), int(0.150 * SR))], -12.0)[0]
    out = [0.0] * int(1.30 * SR)
    for i, v in enumerate(beep):
        out[i] += v
    start = int(0.12 * SR)
    for i, v in enumerate(drive):
        out[start + i] += v
    write("S_ComputerLogin.wav", [out])


def tension_drone():
    chans = decode("Insistent.ogg")
    # 0-10 s is the track's own fade-in and 122 s-end its fade-out (122.5 s -38 dB, 123.5 s -47 dB,
    # 128 s -62 dB); 119-122 s sits at -26..-29 dB like 10-13 s, so that is where the seam goes
    a, b, f = int(10.0 * SR), int(122.0 * SR), int(3.0 * SR)
    looped = [loop_crossfade(x[a:b], f) for x in chans]
    write("S_TensionDrone.wav", gain_to_peak(looped, -3.0))


if __name__ == "__main__":
    computer_hum()
    computer_login()
    tension_drone()
