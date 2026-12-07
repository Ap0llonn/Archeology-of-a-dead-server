"""The city outside the office windows: blockout buildings, street level and a far skyline ring.

    /Applications/Blender.app/Contents/MacOS/Blender --background --factory-startup \
        --python SourceArt/Models/City/generate.py

All original, generated here: nothing to credit. The origin is the MainOffice origin; the office
sits STREET metres up. Outputs SM_City_*.fbx and T_City_*.png. Import with import_ue.py.
"""
import math, os, random
import bmesh, bpy
import numpy as np

OUT = os.path.dirname(os.path.abspath(__file__))
STREET = -35.0              # street level, metres below the office floor
PITCH, ROAD = 64.0, 15.0    # city block spacing and road width
RADIUS, RING = 460.0, 640.0 # built-up radius, distance of the skyline ring
TILE_W, TILE_H = 24.0, 28.0 # metres covered by the 8 x 8 window texture
rnd = random.Random(1009)
rng = np.random.default_rng(1009)
bpy.ops.wm.read_factory_settings(use_empty=True)
SLOTS = ["Concrete", "Brick", "Glass", "Dark", "Roof", "Ground"]
mats = {n: bpy.data.materials.new("M_City_" + n) for n in SLOTS + ["Skyline"]}


def save_png(name, a):
    """a: rows top to bottom, 0..1 values, RGBA."""
    h, w, _ = a.shape
    im = bpy.data.images.new(name, w, h, alpha=True)
    im.alpha_mode = "CHANNEL_PACKED"
    im.colorspace_settings.name = "Non-Color"
    im.pixels.foreach_set(np.ascontiguousarray(a[::-1], dtype=np.float32).ravel())
    im.filepath_raw = os.path.join(OUT, name + ".png")
    im.file_format = "PNG"
    im.save()


# ---- window grid: R glass, G lit window, B wall brightness
N, C = 512, 64
f = np.zeros((N, N, 4)); f[..., 3] = 1
f[..., 2] = 0.85 + 0.1 * rng.random((N, N))
for r in range(8):
    f[r * C:r * C + 7, :, 2] *= 0.72      # floor line
    for c in range(8):
        y, x = r * C, c * C
        f[y + 16:y + 54, x + 11:x + 53, 0] = 0.75 + 0.25 * rng.random()
        f[y + 16:y + 54, x + 31:x + 33, 0] = 0   # mullion
        if rng.random() < 0.14:
            f[y + 18:y + 52, x + 13:x + 31, 1] = f[y + 18:y + 52, x + 33:x + 51, 1] = 0.35 + 0.65 * rng.random()
save_png("T_City_Windows", f)

# ---- skyline: R shade, G lit window, A silhouette. Wraps horizontally, two copies round the ring.
W, H = 4096, 512
s = np.zeros((H, W, 4))
for shade, lo, hi, wmin, wmax in ((0.80, 120, 400, 40, 110), (0.55, 70, 250, 40, 130), (0.35, 40, 130, 50, 150)):
    x = 0
    while x < W:
        w = min(int(rng.integers(wmin, wmax)), W - x)
        if rng.random() < 0.82:
            h = int(lo + (hi - lo) * rng.random() ** 2.2)
            t = shade * (0.9 + 0.2 * rng.random())
            s[H - h:, x:x + w] = (t, 0, 0, 1)
            if w > 24:
                gx, gy = int(rng.integers(7, 11)), int(rng.integers(8, 12))
                for yy in range(H - h + 6, H - 8, gy):
                    for xx in range(x + 5, x + w - 6, gx):
                        s[yy:yy + gy - 4, xx:xx + gx - 4, 0] = t * 0.7
                        if rng.random() < 0.07:
                            s[yy:yy + gy - 4, xx:xx + gx - 4, 1] = 0.5 + 0.5 * rng.random()
                top = rng.random()
                cx = x + w // 2
                if top < 0.35:     # setback
                    k, q = int(h * 0.12) + 6, w // 4
                    s[max(0, H - h - k):H - h, x + q:x + w - q] = (t, 0, 0, 1)
                elif top < 0.5:    # mast
                    s[max(0, H - h - 34):H - h, cx - 1:cx + 2] = (t, 0, 0, 1)
        x += w
save_png("T_City_Skyline", s)


# ---- meshes
def quad(bm, uvl, pts, uvs, slot):
    fc = bm.faces.new([bm.verts.new((x, -y, z)) for x, y, z in reversed(pts)])  # UE is left-handed
    fc.material_index = slot
    for lp, uv in zip(fc.loops, list(reversed(uvs))):
        lp[uvl].uv = uv


def box(bm, uvl, cx, cy, hx, hy, z0, z1, rot, slot, roof=4):
    """Sides plus top; the underside is never seen."""
    co, si = math.cos(rot), math.sin(rot)
    c = [(cx + x * co - y * si, cy + x * si + y * co) for x, y in ((-hx, -hy), (hx, -hy), (hx, hy), (-hx, hy))]
    u0, v0 = rnd.randrange(8) / 8, rnd.randrange(8) / 8
    for i in range(4):
        a, b = c[i], c[(i + 1) % 4]
        # whole windows only, so corners stay clean
        du = max(1, round(math.dist(a, b) / 3.0)) / 8
        dv = max(1, round((z1 - z0) / 3.5)) / 8
        if slot == roof:
            du = dv = 0.01
        quad(bm, uvl, [(*a, z0), (*b, z0), (*b, z1), (*a, z1)], [(u0, v0), (u0 + du, v0), (u0 + du, v0 + dv), (u0, v0 + dv)], slot)
    quad(bm, uvl, [(*p, z1) for p in c], [(0, 0), (1, 0), (1, 1), (0, 1)], roof)


def finish(bm, name, slots):
    me = bpy.data.meshes.new(name); bm.to_mesh(me); bm.free()
    for n in slots:
        me.materials.append(mats[n])
    o = bpy.data.objects.new(name, me); bpy.context.scene.collection.objects.link(o)
    bpy.ops.object.select_all(action="DESELECT"); o.select_set(True); bpy.context.view_layer.objects.active = o
    bpy.ops.export_scene.fbx(filepath=os.path.join(OUT, name + ".fbx"), use_selection=True, object_types={"MESH"},
                             mesh_smooth_type="FACE", axis_forward="-Z", axis_up="Y", apply_unit_scale=True)
    print("CITY", name, len(me.polygons) * 2, "tris")


def height(d):
    r = rnd.random()
    if d < 85:                          # neighbours: rooftops below eye level, the odd taller one
        return 14 + 17 * r if d < 62 or rnd.random() < 0.8 else 40 + 12 * r
    if d < 200:
        return 20 + 26 * r if rnd.random() < 0.7 else 48 + 35 * r
    return 26 + 34 * r if rnd.random() < 0.65 else 60 + 65 * r


bm = bmesh.new(); uvl = bm.loops.layers.uv.new("UVMap")
G = math.radians(9)                     # the street grid is slightly off the office's axes
cg, sg = math.cos(G), math.sin(G)
# the office (x -11..1, y -10..4) stands in the north-west corner of its own block
OX, OY = 12.0, -14.0
half = (PITCH - ROAD) / 2
n = int(RADIUS / PITCH) + 2
for i in range(-n, n + 1):
    for j in range(-n, n + 1):
        bx, by = i * PITCH + OX, j * PITCH + OY
        wx, wy = bx * cg - by * sg, bx * sg + by * cg
        if math.hypot(wx, wy) > RADIUS or (i == 0 and j == 0):
            continue
        box(bm, uvl, wx, wy, half, half, STREET, STREET + 0.3, G, 4)      # pavement
        for a in (-1, 1):
            for b in (-1, 1):
                if rnd.random() < 0.06:
                    continue                                             # empty lot
                q = half / 2
                px, py = bx + a * q, by + b * q
                x, y = px * cg - py * sg, px * sg + py * cg
                hx, hy = q * rnd.uniform(0.72, 0.93), q * rnd.uniform(0.72, 0.93)
                h = height(math.hypot(x, y))
                slot = rnd.choices((0, 1, 2, 3), (4, 3, 2, 2))[0] if h < 50 else rnd.choices((0, 2, 3), (3, 4, 3))[0]
                top = STREET + h
                if h > 45 and rnd.random() < 0.5:                         # setback tower
                    mid = STREET + h * rnd.uniform(0.35, 0.6)
                    box(bm, uvl, x, y, hx, hy, STREET, mid, G, slot)
                    hx, hy = hx * 0.7, hy * 0.7
                    box(bm, uvl, x, y, hx, hy, mid, top, G, slot)
                else:
                    box(bm, uvl, x, y, hx, hy, STREET, top, G, slot)
                if math.hypot(x, y) < 260:                                # roof plant
                    for _ in range(rnd.randint(1, 4)):
                        ex, ey = rnd.uniform(-.7, .7) * hx, rnd.uniform(-.7, .7) * hy
                        box(bm, uvl, x + ex * cg - ey * sg, y + ex * sg + ey * cg, rnd.uniform(.8, 2.2),
                            rnd.uniform(.8, 2), top, top + rnd.uniform(1, 3), G, 4)
# street level
g = RING + 40
quad(bm, uvl, [(-g, -g, STREET), (g, -g, STREET), (g, g, STREET), (-g, g, STREET)], [(0, 0), (1, 0), (1, 1), (0, 1)], 5)
finish(bm, "SM_City_Buildings", SLOTS)

# far ring, facing inwards: the 512 px tall texture covers 353 m (square texels)
bm = bmesh.new(); uvl = bm.loops.layers.uv.new("UVMap")
seg, top = 48, STREET + 2 * math.pi * RING / 2 * H / W
for k in range(seg):
    a, b = (2 * math.pi * t / seg for t in (k + 1, k))
    pa, pb = ((RING * math.cos(t), RING * math.sin(t)) for t in (a, b))
    ua, ub = 2 * (k + 1) / seg, 2 * k / seg
    quad(bm, uvl, [(*pa, STREET), (*pb, STREET), (*pb, top), (*pa, top)], [(ua, 0), (ub, 0), (ub, 1), (ua, 1)], 0)
finish(bm, "SM_City_Skyline", ["Skyline"])
