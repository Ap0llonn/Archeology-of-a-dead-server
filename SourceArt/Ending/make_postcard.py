"""Draws the ending's postcard, original to this game: writes Postcard.html, then renders it to T_Postcard.png with Chrome.
    python3 make_postcard.py
"""
import math, os, random, subprocess
W, H, M = 1800, 1200, 54     # M: the white border
random.seed(4)
P = []
add = P.append
HZ = 610                     # horizon
def poly(pts): return 'M' + ' L'.join('%.1f %.1f' % p for p in pts) + 'Z'

add('<rect width="1800" height="1200" fill="url(#sky)"/><circle cx="1030" cy="480" r="520" fill="url(#glow)"/><circle cx="1030" cy="480" r="92" fill="#fff6cf"/>')
for x, y, s, o in ((330, 420, 1.15, .85), (1560, 330, .95, .8), (820, 505, .7, .6)):
    add('<g transform="translate(%d %d) scale(%.2f)" fill="#fff" opacity="%.2f"><ellipse cx="0" cy="0" rx="190" ry="20"/><ellipse cx="-70" cy="-22" rx="80" ry="34"/><ellipse cx="15" cy="-40" rx="88" ry="50"/><ellipse cx="95" cy="-16" rx="70" ry="28"/></g>' % (x, y, s, o))
# a volcanic headland, far away
add('<path d="M150 %d C260 590 320 520 420 500 C470 478 520 500 560 486 C610 470 650 500 700 520 C760 560 800 590 880 %d Z" fill="#7d8fb0"/>' % (HZ, HZ))
add('<path d="M150 %d C260 590 320 520 420 500 C450 540 400 580 470 %d Z M560 486 C580 530 540 570 620 %d L720 %d C650 570 640 520 610 480Z" fill="#6c7da3" opacity=".7"/>' % (HZ, HZ, HZ, HZ))
add('<path d="M40 %d C130 580 230 572 330 %d Z" fill="#5f8f86"/>' % (HZ, HZ))
# the sea
add('<rect y="%d" width="1800" height="420" fill="url(#sea)"/>' % HZ)
for i in range(130):
    y = HZ + 6 + 250 * random.random() ** 1.5; k = (y - HZ) / 250
    x = 1030 + random.gauss(0, 60 + 150 * k) if i < 75 else random.uniform(0, W)
    w = 14 + 70 * k * random.random()
    add('<ellipse cx="%.0f" cy="%.0f" rx="%.0f" ry="%.1f" fill="%s" opacity="%.2f"/>' % (x, y, w, 1.2 + 2 * k, '#fff3c4' if i < 75 else '#dffaf4', .75 if i < 75 else .35))
# a sailboat
add('<g transform="translate(760 628)"><path d="M0 -92 L0 -8 L52 -8Z" fill="#fff"/><path d="M-6 -78 L-6 -8 L-40 -8Z" fill="#ff7f5c"/><path d="M-46 0 L60 0 L44 18 L-32 18Z" fill="#8c3f35"/><rect x="-5" y="-96" width="4" height="98" fill="#5b3a2e"/></g>')
# the shore: wet sand, foam, sand
def shore(dy, seed, amp=1):
    return [(x, 905 - 95 * math.sin(x / 1800 * math.pi * .95 + .35) + dy + amp * (9 * math.sin(x / 95 + seed) + 6 * math.sin(x / 41 + seed * 2))) for x in range(0, 1801, 12)]
for dy, col, op, seed in ((-62, '#aef0e2', .55, 1), (-34, '#ffffff', .75, 2.2), (-22, '#7fdccf', .9, 2.6), (0, '#ffffff', .95, 4), (16, '#d9b27c', 1, 4.1), (48, '#f3d9a4', 1, 5)):
    add('<path d="%s" fill="%s" opacity="%.2f"/>' % (poly(shore(dy, seed) + [(1800, 1200), (0, 1200)]), col, op))
for _ in range(420):
    x, y = random.uniform(0, W), random.uniform(930, 1200)
    add('<circle cx="%.0f" cy="%.0f" r="%.1f" fill="%s" opacity=".35"/>' % (x, y, random.uniform(.8, 2.2), random.choice(['#b98a52', '#fff5da'])))

def palm(x0, y0, x1, y1, bend, size, seed):
    """A trunk from (x0, y0) up to (x1, y1), then the fronds."""
    random.seed(seed)
    cx, cy = (x0 + x1) / 2 + bend, (y0 + y1) / 2
    at = lambda t: ((1-t)**2*x0 + 2*t*(1-t)*cx + t*t*x1, (1-t)**2*y0 + 2*t*(1-t)*cy + t*t*y1)
    width = lambda t: size * (.115 - .055 * t + .05 * max(0, .12 - t) / .12)
    left, right, dark = [], [], []
    for i in range(41):
        t = i / 40; x, y = at(t); a, b = at(min(t + .01, 1)), at(max(t - .01, 0))
        dx, dy = a[0] - b[0], a[1] - b[1]; l = math.hypot(dx, dy); nx, ny = -dy / l, dx / l; w = width(t)
        left.append((x + nx * w, y + ny * w)); right.append((x - nx * w, y - ny * w)); dark.append((x - nx * w * -.15, y - ny * w * -.15))
    add('<path d="%s" fill="#9a6a44"/>' % poly(left + right[::-1]))
    add('<path d="%s" fill="#6d4530" opacity=".65"/>' % poly(dark + left[::-1]))
    for i in range(2, 40):
        add('<path d="M%.1f %.1f Q%.1f %.1f %.1f %.1f" stroke="#5a3826" stroke-width="3" fill="none" opacity=".5"/>' % (*left[i], at(i / 40)[0], at(i / 40)[1] + 9, *right[i]))
    def frond(ang, length, droop, cols):
        pts = []
        for i in range(27):
            s = i / 26
            pts.append((x1 + math.cos(ang) * length * s, y1 + math.sin(ang) * length * s + droop * length * s * s))
        for side, col in ((1, cols[0]), (-1, cols[1])):
            for i in range(1, 26):
                (x, y), (xa, ya) = pts[i], pts[i + 1]
                th = math.atan2(ya - y, xa - x); s = i / 26
                ll = length * (.42 * math.sin(math.pi * min(s * .88 + .1, 1)) + .04) * random.uniform(.88, 1.06)
                a2 = th + side * (1.0 - .55 * s); tx, ty = x + math.cos(a2) * ll, y + math.sin(a2) * ll + ll * .38
                bx, by = x + math.cos(th) * length * .045, y + math.sin(th) * length * .045
                mx, my = (x + tx) / 2 + math.cos(th) * 8, (y + ty) / 2 - ll * .06
                add('<path d="M%.1f %.1f Q%.1f %.1f %.1f %.1f Q%.1f %.1f %.1f %.1fZ" fill="%s"/>' % (x, y, mx, my, tx, ty, mx + 6, my + 4, bx, by, col))
        add('<path d="M%s" stroke="#a9c25a" stroke-width="%.1f" fill="none" stroke-linecap="round"/>' % (' L'.join('%.1f %.1f' % p for p in pts), size * .016))
    for deg, ln, dr in ((-172, 1, .55), (-8, 1, .55), (-150, 1.0, .45), (-30, 1.02, .45)):
        frond(math.radians(deg), size * ln, dr, ('#1c5a43', '#17503d'))
    for k in ((-14, 14), (12, 20), (0, 30), (22, 6)):
        add('<circle cx="%.0f" cy="%.0f" r="%.0f" fill="#6b4426"/><circle cx="%.0f" cy="%.0f" r="%.0f" fill="#8f6238"/>' % (x1 + k[0], y1 + k[1], size * .05, x1 + k[0] - 3, y1 + k[1] - 4, size * .028))
    for deg, ln, dr in ((-120, .92, .3), (-62, .95, .32), (-190, .85, .4), (12, .85, .4), (-92, .75, .35), (-140, .9, .62), (-42, .9, .62)):
        frond(math.radians(deg), size * ln, dr, ('#2f7d4f', '#27694a'))

palm(1530, 1230, 1395, 330, 190, 330, 2)
palm(1700, 1230, 1640, 520, 90, 250, 8)
random.seed(1)
# a beach umbrella and a chair, waiting
add('<g transform="translate(470 985)"><ellipse cx="60" cy="92" rx="250" ry="22" fill="#a9793f" opacity=".35"/>'
    '<g transform="rotate(-9)"><rect x="-4" y="-215" width="9" height="300" fill="#7a5236"/>'
    '<path d="M-185 -165 C-160 -285 160 -285 185 -165 C140 -185 100 -185 62 -165 C25 -185 -25 -185 -62 -165 C-100 -185 -140 -185 -185 -165Z" fill="#e8543f"/>'
    '<path d="M-62 -165 C-55 -225 -25 -250 0 -255 C25 -250 55 -225 62 -165 C25 -185 -25 -185 -62 -165Z M-185 -165 C-172 -225 -120 -252 -60 -252 C-100 -230 -122 -200 -124 -180 C-145 -180 -165 -175 -185 -165Z M185 -165 C172 -225 120 -252 60 -252 C100 -230 122 -200 124 -180 C145 -180 165 -175 185 -165Z" fill="#fff4dd"/><circle cx="0" cy="-257" r="8" fill="#7a5236"/></g>'
    '<g stroke-linecap="round" fill="none"><path d="M78 84 L230 10 M96 14 L236 84" stroke="#7a5236" stroke-width="10"/></g>'
    '<path d="M60 -72 L112 -82 L188 50 L262 28 L268 44 L180 72 L150 66Z" fill="#2d9aa6"/><path d="M78 -76 L92 -79 L170 60 L160 64Z M222 40 L240 34 L246 50 L228 56Z" fill="#fff4dd"/></g>')
# a starfish and a shell
add('<g transform="translate(1120 1085) rotate(14) scale(.62)" fill="#ef7d57" stroke="#c9573a" stroke-width="4" stroke-linejoin="round"><path d="M0 -60 L16 -18 L60 -18 L24 10 L38 54 L0 28 L-38 54 L-24 10 L-60 -18 L-16 -18Z"/></g>')

svg = '\n'.join(P)
html = '''<!doctype html><meta charset="utf-8"><style>html,body{margin:0;background:transparent}svg{display:block}</style>
<svg xmlns="http://www.w3.org/2000/svg" width="1800" height="1200" viewBox="0 0 1800 1200"><defs>
<linearGradient id="sky" x1="0" y1="0" x2="0" y2="610" gradientUnits="userSpaceOnUse"><stop offset="0" stop-color="#1d86c4"/><stop offset=".5" stop-color="#6cc3de"/><stop offset=".82" stop-color="#ffdf9e"/><stop offset="1" stop-color="#ffb980"/></linearGradient>
<radialGradient id="glow"><stop offset="0" stop-color="#fff2b8" stop-opacity=".95"/><stop offset="1" stop-color="#ffd58a" stop-opacity="0"/></radialGradient>
<linearGradient id="sea" x1="0" y1="610" x2="0" y2="920" gradientUnits="userSpaceOnUse"><stop offset="0" stop-color="#1573a3"/><stop offset=".45" stop-color="#1aa3b8"/><stop offset="1" stop-color="#6fdccb"/></linearGradient>
<filter id="paper" x="0" y="0" width="1" height="1"><feTurbulence type="fractalNoise" baseFrequency=".75" numOctaves="3" seed="5"/><feColorMatrix values="0 0 0 0 .35 0 0 0 0 .24 0 0 0 0 .12 0 0 0 .55 -.16"/></filter>
<radialGradient id="age" cx=".5" cy=".5" r=".75"><stop offset=".6" stop-color="#8a5a20" stop-opacity="0"/><stop offset="1" stop-color="#8a5a20" stop-opacity=".32"/></radialGradient>
<clipPath id="in"><rect x="%d" y="%d" width="%d" height="%d" rx="10"/></clipPath></defs>
<rect width="1800" height="1200" rx="14" fill="#fbf5e6"/><g clip-path="url(#in)">%s
<g font-family="SignPainter, 'Brush Script MT'" font-size="208" text-anchor="middle" transform="translate(672 285) rotate(-4)" stroke-linejoin="round">
<text x="7" y="10" fill="#0d3f63" stroke="#0d3f63" stroke-width="20">Rest well deserved</text><text fill="#e8452f" stroke="#fff8e6" stroke-width="16" paint-order="stroke">Rest well deserved</text></g>
</g><rect width="1800" height="1200" rx="14" fill="url(#age)"/><rect width="1800" height="1200" rx="14" filter="url(#paper)" opacity=".5" clip-path="inset(0 round 14px)"/></svg>''' % (M, M, W - 2 * M, H - 2 * M, svg)
here = os.path.dirname(os.path.abspath(__file__))
open(os.path.join(here, 'Postcard.html'), 'w').write(html)
subprocess.run(['/Applications/Google Chrome.app/Contents/MacOS/Google Chrome', '--headless', '--disable-gpu', '--hide-scrollbars', '--force-device-scale-factor=1',
    '--default-background-color=00000000', '--window-size=%d,%d' % (W, H), '--screenshot=' + os.path.join(here, 'T_Postcard.png'), 'file://' + os.path.join(here, 'Postcard.html').replace(' ', '%20')],
    check=True, timeout=90, stderr=subprocess.DEVNULL)
