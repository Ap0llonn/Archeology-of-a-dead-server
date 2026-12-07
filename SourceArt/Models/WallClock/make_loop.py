"""Cut a seamless 7-tick mono loop out of S_Clock (its raw 7.7 s would stumble at every repeat).

    python3 make_loop.py <S_Clock exported from Unreal>.wav S_Clock_Loop.wav
"""
import array, sys, wave

w = wave.open(sys.argv[1])
rate, ch = w.getframerate(), w.getnchannels()
assert w.getsampwidth() == 2
a = array.array("h", w.readframes(w.getnframes()))
mono = [sum(a[i:i + ch]) / ch for i in range(0, len(a), ch)]
peaks = [max(range(int((t - .2) * rate), int((t + .2) * rate)), key=lambda i: abs(mono[i]))
         for t in [0.73 + k for k in range(7)]]
print("ticks", [round(p / rate, 4) for p in peaks])
start, n, fade = int(.5 * rate), 7 * rate, int(.02 * rate)   # ticks are 1.000 s apart
out = mono[start:start + n]
for i in range(fade):           # the end fades into what comes just before the start
    k = i / fade
    out[n - fade + i] = out[n - fade + i] * (1 - k) + mono[start - fade + i] * k
q = wave.open(sys.argv[2], "wb")
q.setnchannels(1); q.setsampwidth(2); q.setframerate(rate)
q.writeframes(array.array("h", [max(-32768, min(32767, round(x))) for x in out]).tobytes())
