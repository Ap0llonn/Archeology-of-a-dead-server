"""Procedural 42U server rack for Archeology of a Dead Server.

Run headless from this folder's parent repo root:
    /Applications/Blender.app/Contents/MacOS/Blender --background --factory-startup \
        --python SourceArt/Models/ServerRack/generate.py

Outputs (next to this script):
    SM_ServerRack.blend          editable scene (door closed)
    SM_ServerRack.fbx            rack body + UCX collision, pivot at bottom centre
    SM_ServerRack_Door.fbx       front door + UCX collision, pivot on hinge axis
    T_ServerRack_Perforation.png tiling hole mask for the perforated door panels
    preview_front.png / preview_rear.png

Conventions: Blender metres (UE imports as cm), front of rack faces -Y,
every material slot is named M_ServerRack_* so UE materials can be swapped
(LED slots are separate so a "dead" rack can turn them off).
"""

import math
import os
import random

import bmesh
import bpy
from mathutils import Matrix, Vector

OUT = os.path.dirname(os.path.abspath(__file__))
rng = random.Random(42)

# ---------------------------------------------------------------- dimensions
W, D = 0.60, 1.00            # outer footprint
CASTER_TOP = 0.06
BASE_TOP = 0.10
POST_TOP = 1.975
TOP_TOP = 2.01
RU = 0.04445                 # one rack unit
RACK_UNITS = 42
Z0 = 0.103                   # bottom of U1 on the rails
EAR_X = 0.2413               # half of 19" faceplate width
BODY_X = 0.2195              # half chassis width
FP_FRONT, FP_BACK = -0.425, -0.420   # faceplate slab (rail front at -0.420)
DOOR_Z0, DOOR_Z1 = 0.105, 1.970
DOOR_HALF_W = 0.29
PERF_TILE = 0.02             # metres per perforation texture tile

# ---------------------------------------------------------------- materials
MATS = {
    "Frame":      dict(color=(0.018, 0.019, 0.021), metal=0.35, rough=0.55),
    "Chassis":    dict(color=(0.060, 0.063, 0.068), metal=0.70, rough=0.40),
    "Faceplate":  dict(color=(0.300, 0.310, 0.320), metal=0.85, rough=0.32),
    "Plastic":    dict(color=(0.012, 0.012, 0.013), metal=0.00, rough=0.55),
    "Steel":      dict(color=(0.700, 0.700, 0.710), metal=1.00, rough=0.22),
    "Port":       dict(color=(0.004, 0.004, 0.004), metal=0.00, rough=0.85),
    "Label":      dict(color=(0.820, 0.810, 0.760), metal=0.00, rough=0.70),
    "CableBlue":  dict(color=(0.040, 0.150, 0.600), metal=0.00, rough=0.45),
    "CableYellow": dict(color=(0.800, 0.560, 0.040), metal=0.00, rough=0.45),
    "LED_Green":  dict(color=(0.050, 1.000, 0.150), emit=6.0),
    "LED_Amber":  dict(color=(1.000, 0.450, 0.020), emit=6.0),
    "LED_Off":    dict(color=(0.030, 0.045, 0.035), metal=0.0, rough=0.3),
    "Screen":     dict(color=(0.100, 0.550, 0.450), emit=1.5),
    "Perforated": dict(color=(0.018, 0.019, 0.021), metal=0.35, rough=0.55, perforated=True),
}
UV_SCALE = {"Perforated": PERF_TILE}  # everything else: 1 UV tile per metre


def make_perforation_texture(path, size=256):
    """Tileable staggered round-hole mask: white = metal, black = hole."""
    import numpy as np
    ys, xs = np.mgrid[0:size, 0:size]
    p = np.stack([(xs + 0.5) / size, (ys + 0.5) / size], axis=-1)
    centres = [(0.25, 0.25), (0.75, 0.25), (0.0, 0.75), (0.5, 0.75)]
    dist = np.full((size, size), 10.0)
    for c in centres:
        d = np.abs(p - np.array(c))
        d = np.minimum(d, 1.0 - d)
        dist = np.minimum(dist, np.sqrt((d ** 2).sum(-1)))
    radius, aa = 0.17, 1.5 / size
    mask = np.clip((dist - radius) / aa + 0.5, 0.0, 1.0)
    rgba = np.ones((size, size, 4), dtype=np.float32)
    rgba[..., 0] = rgba[..., 1] = rgba[..., 2] = mask
    img = bpy.data.images.new("T_ServerRack_Perforation", size, size, alpha=False)
    img.pixels.foreach_set(rgba.ravel())
    img.filepath_raw = path
    img.file_format = "PNG"
    img.save()
    return img


def build_materials(perf_img):
    out = {}
    for name, spec in MATS.items():
        m = bpy.data.materials.new("M_ServerRack_" + name)
        m.use_nodes = True
        nt = m.node_tree
        bsdf = nt.nodes.get("Principled BSDF")
        col = (*spec["color"], 1.0)
        bsdf.inputs["Base Color"].default_value = col
        m.diffuse_color = col
        if "emit" in spec:
            bsdf.inputs["Emission Color"].default_value = col
            bsdf.inputs["Emission Strength"].default_value = spec["emit"]
            bsdf.inputs["Roughness"].default_value = 0.3
        else:
            bsdf.inputs["Metallic"].default_value = spec["metal"]
            bsdf.inputs["Roughness"].default_value = spec["rough"]
        if spec.get("perforated"):
            tex = nt.nodes.new("ShaderNodeTexImage")
            tex.image = perf_img
            tex.interpolation = "Linear"
            nt.links.new(tex.outputs["Color"], bsdf.inputs["Alpha"])
            if hasattr(m, "surface_render_method"):
                m.surface_render_method = "DITHERED"
            elif hasattr(m, "blend_method"):
                m.blend_method = "HASHED"
        out[name] = m
    return out


# ---------------------------------------------------------------- mesh builder
class MeshBuilder:
    def __init__(self):
        self.bm = bmesh.new()
        self.names = list(MATS.keys())

    def _tag(self, verts, mat):
        idx = self.names.index(mat)
        for f in {f for v in verts for f in v.link_faces}:
            f.material_index = idx

    def box(self, mat, x0, x1, y0, y1, z0, z1, bevel=0.0):
        sx, sy, sz = x1 - x0, y1 - y0, z1 - z0
        m = Matrix.Translation(((x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2)) \
            @ Matrix.Diagonal((sx, sy, sz, 1.0))
        verts = bmesh.ops.create_cube(self.bm, size=1.0, matrix=m)["verts"]
        self._tag(verts, mat)
        if bevel > 0:
            edges = list({e for v in verts for e in v.link_edges})
            res = bmesh.ops.bevel(self.bm, geom=edges, offset=bevel, offset_type="OFFSET",
                                  segments=1, profile=0.5, affect="EDGES", clamp_overlap=True)
            idx = self.names.index(mat)
            for f in res["faces"]:
                f.material_index = idx

    def cyl(self, mat, centre, r, depth, axis="Y", seg=12):
        rot = {"Z": Matrix.Identity(4),
               "Y": Matrix.Rotation(math.radians(90), 4, "X"),
               "X": Matrix.Rotation(math.radians(90), 4, "Y")}[axis]
        m = Matrix.Translation(centre) @ rot
        verts = bmesh.ops.create_cone(self.bm, cap_ends=True, cap_tris=False, segments=seg,
                                      radius1=r, radius2=r, depth=depth, matrix=m)["verts"]
        self._tag(verts, mat)

    def finish(self, name, mats):
        bm = self.bm
        bm.normal_update()
        uv = bm.loops.layers.uv.new("UVMap")
        for f in bm.faces:
            s = UV_SCALE.get(self.names[f.material_index], 1.0)
            n = f.normal
            ax = max(range(3), key=lambda i: abs(n[i]))
            for loop in f.loops:
                c = loop.vert.co
                u, v = ((c.y, c.z), (c.x, c.z), (c.x, c.y))[ax]
                loop[uv].uv = (u / s, v / s)
        me = bpy.data.meshes.new(name)
        bm.to_mesh(me)
        bm.free()
        for n in self.names:
            me.materials.append(mats[n])
        # drop unused slots so UE doesn't create empty material slots
        used = {p.material_index for p in me.polygons}
        for i in reversed(range(len(me.materials))):
            if i not in used:
                me.materials.pop(index=i)
        for p in me.polygons:
            p.use_smooth = False
        ob = bpy.data.objects.new(name, me)
        bpy.context.scene.collection.objects.link(ob)
        return ob


def collision_box(name, x0, x1, y0, y1, z0, z1):
    b = MeshBuilder()
    b.box("Frame", x0, x1, y0, y1, z0, z1)
    b.bm.normal_update()
    me = bpy.data.meshes.new(name)
    b.bm.to_mesh(me)
    b.bm.free()
    ob = bpy.data.objects.new(name, me)
    bpy.context.scene.collection.objects.link(ob)
    ob.display_type = "WIRE"
    ob.hide_render = True
    return ob


# ---------------------------------------------------------------- equipment
def led_mat(dead_bias=0.0):
    r = rng.random()
    if r < 0.55 - dead_bias:
        return "LED_Green"
    if r < 0.72 - dead_bias / 2:
        return "LED_Amber"
    return "LED_Off"


def u_span(u, n):
    return Z0 + u * RU + 0.0004, Z0 + (u + n) * RU - 0.0004


def faceplate(b, u, n, mat, chassis_depth=0.72):
    lo, hi = u_span(u, n)
    b.box(mat, -EAR_X, EAR_X, FP_FRONT, FP_BACK, lo, hi, bevel=0.0012)
    if chassis_depth:
        b.box("Chassis", -BODY_X, BODY_X, FP_BACK, FP_BACK + chassis_depth, lo + 0.001, hi - 0.001)
    for k in range(n):
        zc = Z0 + (u + k + 0.5) * RU
        for sx in (-1, 1):
            b.cyl("Steel", (sx * 0.2335, FP_FRONT - 0.0012, zc), 0.0034, 0.0025, seg=8)
    return lo, hi


def drive_bay(b, x0, x1, z0, z1, dead_bias):
    b.box("Plastic", x0, x1, FP_FRONT - 0.0035, FP_FRONT, z0, z1, bevel=0.0006)
    zc = (z0 + z1) / 2
    b.box("Steel", x0 + 0.006, x0 + 0.006 + (x1 - x0) * 0.55, FP_FRONT - 0.0050, FP_FRONT - 0.0035,
          zc - 0.0028, zc + 0.0028)
    for dz in (0.0055, -0.0055):
        b.box(led_mat(dead_bias), x1 - 0.0095, x1 - 0.0055, FP_FRONT - 0.0045, FP_FRONT - 0.0035,
              zc + dz - 0.0015, zc + dz + 0.0015)


def ear_controls(b, lo, hi, dead_bias):
    zc = (lo + hi) / 2
    b.cyl("Steel", (-0.2265, FP_FRONT - 0.002, hi - 0.011), 0.004, 0.004, seg=12)
    b.box(led_mat(dead_bias), -0.2290, -0.2240, FP_FRONT - 0.0012, FP_FRONT, zc - 0.0045, zc - 0.0015)
    b.box(led_mat(dead_bias), -0.2290, -0.2240, FP_FRONT - 0.0012, FP_FRONT, zc - 0.0105, zc - 0.0075)
    b.box("Label", 0.2045, 0.2365, FP_FRONT - 0.0006, FP_FRONT, zc - 0.006, zc + 0.006)


def server_2u(b, u, dead_bias=0.0):
    lo, hi = faceplate(b, u, 2, "Faceplate")
    ear_controls(b, lo, hi, dead_bias)
    row_h = (hi - lo - 0.008) / 3
    for r in range(3):
        z0 = lo + 0.004 + r * row_h
        for c in range(4):
            x0 = -0.198 + c * 0.099
            drive_bay(b, x0 + 0.0015, x0 + 0.0975, z0 + 0.0007, z0 + row_h - 0.0007, dead_bias)


def server_1u(b, u, dead_bias=0.0):
    lo, hi = faceplate(b, u, 1, "Faceplate")
    ear_controls(b, lo, hi, dead_bias)
    for c in range(4):
        x0 = -0.196 + c * 0.0865
        drive_bay(b, x0, x0 + 0.084, lo + 0.0055, hi - 0.0055, dead_bias)
    for k in range(7):
        x = 0.156 + k * 0.0062
        b.box("Port", x, x + 0.0032, FP_FRONT - 0.0004, FP_FRONT, lo + 0.007, hi - 0.007)


def blank(b, u, n):
    lo, hi = faceplate(b, u, n, "Frame", chassis_depth=0)
    for k in range(n):
        z = Z0 + (u + k + 0.5) * RU
        b.box("Frame", -0.20, 0.20, FP_FRONT - 0.0015, FP_FRONT, z - 0.004, z + 0.004, bevel=0.0005)


def rj45(b, x0, z0, plugged_prob, front=FP_FRONT):
    w, h = 0.0118, 0.0098
    b.box("Port", x0, x0 + w, front - 0.0006, front, z0, z0 + h)
    if rng.random() < plugged_prob:
        cable = "CableBlue" if rng.random() < 0.7 else "CableYellow"
        b.box(cable, x0 + 0.0004, x0 + w - 0.0004, front - 0.016, front - 0.0006,
              z0 + 0.0002, z0 + h + 0.0012, bevel=0.0008)
        b.box(cable, x0 + 0.0030, x0 + w - 0.0030, front - 0.040, front - 0.016,
              z0 + 0.0020, z0 + h - 0.0010)


def switch_1u(b, u):
    lo, hi = faceplate(b, u, 1, "Chassis", chassis_depth=0.40)
    zc = (lo + hi) / 2
    for g in range(4):
        gx = -0.198 + g * 0.089
        for col in range(6):
            x = gx + col * 0.0135
            for row, z in enumerate((zc + 0.0008, zc - 0.0106)):
                rj45(b, x, z, 0.6)
                led_z = z + 0.0128 if row == 0 else z - 0.0038
                b.box(led_mat(), x + 0.004, x + 0.007, FP_FRONT - 0.0006, FP_FRONT,
                      led_z, led_z + 0.0018)
    for k in range(4):
        x = 0.158 + k * 0.015
        b.box("Steel", x, x + 0.013, FP_FRONT - 0.0008, FP_FRONT, zc - 0.0045, zc + 0.0045)
        b.box("Port", x + 0.0015, x + 0.0115, FP_FRONT - 0.0010, FP_FRONT - 0.0008, zc - 0.0030, zc + 0.0030)
    b.box("Port", -0.2175, -0.2075, FP_FRONT - 0.0006, FP_FRONT, zc - 0.004, zc + 0.004)


def patch_panel_1u(b, u):
    lo, hi = faceplate(b, u, 1, "Frame", chassis_depth=0.10)
    zc = (lo + hi) / 2
    for g in range(2):
        gx = -0.196 + g * 0.206
        b.box("Label", gx - 0.002, gx + 0.188, FP_FRONT - 0.0004, FP_FRONT, zc + 0.0085, zc + 0.0145)
        for k in range(12):
            rj45(b, gx + k * 0.0155, zc - 0.0085, 0.75)


def cable_manager_1u(b, u):
    lo, hi = faceplate(b, u, 1, "Frame", chassis_depth=0)
    for k in range(5):
        c = -0.18 + k * 0.09
        for sx in (-1, 1):
            b.box("Plastic", c + sx * 0.011 - 0.002, c + sx * 0.011 + 0.002, FP_FRONT - 0.055, FP_FRONT,
                  lo + 0.006, hi - 0.006, bevel=0.0008)
        b.box("Plastic", c - 0.013, c + 0.013, FP_FRONT - 0.059, FP_FRONT - 0.055,
              lo + 0.006, hi - 0.006, bevel=0.0008)


def ups_2u(b, u):
    lo, hi = faceplate(b, u, 2, "Plastic", chassis_depth=0.62)
    zc = (lo + hi) / 2
    b.box("Chassis", -0.205, -0.105, FP_FRONT - 0.002, FP_FRONT, lo + 0.008, hi - 0.008, bevel=0.0008)
    b.box("Screen", -0.195, -0.135, FP_FRONT - 0.0028, FP_FRONT - 0.002, zc - 0.002, zc + 0.020)
    for k in range(3):
        b.cyl("Plastic", (-0.188 + k * 0.012, FP_FRONT - 0.0035, zc - 0.014), 0.0035, 0.003, seg=10)
    b.box(led_mat(), -0.125, -0.120, FP_FRONT - 0.0028, FP_FRONT - 0.002, zc + 0.014, zc + 0.019)
    for k in range(7):
        z = lo + 0.009 + k * 0.0105
        b.box("Port", -0.085, 0.215, FP_FRONT - 0.0005, FP_FRONT, z, z + 0.0045)


# ---------------------------------------------------------------- rack body
def perforated_door(b, y_out, y_in, x0, x1, z0, z1, handle_x):
    """Framed perforated panel lying in the XZ plane between y_out and y_in."""
    t = 0.04
    lo_y, hi_y = min(y_out, y_in), max(y_out, y_in)
    b.box("Frame", x0, x1, lo_y, hi_y, z0, z0 + t, bevel=0.002)
    b.box("Frame", x0, x1, lo_y, hi_y, z1 - t, z1, bevel=0.002)
    b.box("Frame", x0, x0 + t, lo_y, hi_y, z0 + t, z1 - t, bevel=0.002)
    b.box("Frame", x1 - t, x1, lo_y, hi_y, z0 + t, z1 - t, bevel=0.002)
    mid = (lo_y + hi_y) / 2
    b.box("Perforated", x0 + t, x1 - t, mid - 0.0015, mid + 0.0015, z0 + t, z1 - t)
    # swing handle + lock
    out = -1 if y_out < y_in else 1
    hz = (z0 + z1) / 2 + 0.05
    face = y_out
    b.box("Plastic", handle_x - 0.014, handle_x + 0.014, *sorted((face, face + out * 0.004)),
          hz - 0.11, hz + 0.11, bevel=0.003)
    b.box("Steel", handle_x - 0.008, handle_x + 0.008, *sorted((face + out * 0.004, face + out * 0.020)),
          hz - 0.085, hz + 0.085, bevel=0.003)
    b.cyl("Steel", (handle_x, face + out * 0.006, hz - 0.095), 0.006, 0.006, seg=12)


def build_rack(mats):
    b = MeshBuilder()
    hx, hy = W / 2, D / 2

    # casters
    for sx in (-1, 1):
        for sy in (-1, 1):
            cx, cy = sx * (hx - 0.05), sy * (hy - 0.06)
            b.box("Steel", cx - 0.03, cx + 0.03, cy - 0.03, cy + 0.03, 0.050, CASTER_TOP, bevel=0.002)
            b.box("Steel", cx - 0.016, cx + 0.016, cy - 0.022, cy + 0.012, 0.022, 0.050)
            b.cyl("Plastic", (cx, cy - 0.005, 0.024), 0.024, 0.022, axis="X", seg=16)

    # base plinth with vent slots
    b.box("Frame", -hx, hx, -hy, hy, CASTER_TOP, BASE_TOP, bevel=0.003)
    for k in range(10):
        x = -0.225 + k * 0.05
        for y in (-hy, hy):
            b.box("Port", x, x + 0.03, y - 0.0005, y + 0.0005, CASTER_TOP + 0.012, BASE_TOP - 0.012)

    # posts, top, cross beams
    pw = 0.04
    for sx in (-1, 1):
        for sy in (-1, 1):
            x0 = sx * hx - (pw if sx > 0 else 0)
            y0 = sy * hy - (pw if sy > 0 else 0)
            b.box("Frame", x0, x0 + pw, y0, y0 + pw, BASE_TOP, POST_TOP, bevel=0.002)
    for sy in (-1, 1):
        y0 = sy * hy - (pw if sy > 0 else 0)
        b.box("Frame", -hx + pw, hx - pw, y0, y0 + pw, POST_TOP - 0.03, POST_TOP)
        b.box("Frame", -hx + pw, hx - pw, y0, y0 + pw, BASE_TOP, BASE_TOP + 0.03)
    b.box("Frame", -hx, hx, -hy, hy, POST_TOP, TOP_TOP, bevel=0.003)
    b.box("Port", -0.15, 0.15, -0.05, 0.05, TOP_TOP, TOP_TOP + 0.001)        # cable entry brush
    for sx in (-1, 1):                                                         # roof fan grilles
        b.cyl("Port", (sx * 0.14, 0.27, TOP_TOP + 0.0005), 0.055, 0.001, axis="Z", seg=24)

    # split side panels with latch
    for sx in (-1, 1):
        xo = sx * hx
        x0, x1 = sorted((xo, xo - sx * 0.012))
        mid = (BASE_TOP + POST_TOP) / 2
        for z0, z1 in ((BASE_TOP + 0.01, mid - 0.002), (mid + 0.002, POST_TOP - 0.01)):
            b.box("Frame", x0, x1, -hy + 0.045, hy - 0.045, z0, z1, bevel=0.002)
            b.box("Plastic", *sorted((xo, xo + sx * 0.004)), -0.04, 0.04, z1 - 0.06, z1 - 0.03, bevel=0.002)

    # mounting rails (front + rear) with square holes on the front pair
    for ry0 in (-0.420, 0.300):
        for sx in (-1, 1):
            x0, x1 = sorted((sx * 0.2265, sx * 0.2565))
            b.box("Steel" if ry0 < 0 else "Chassis", x0, x1, ry0, ry0 + 0.02, Z0 - 0.002, Z0 + RACK_UNITS * RU + 0.002)
            if ry0 < 0:
                hx_c = sx * 0.2465
                for u in range(RACK_UNITS):
                    for off in (0.00635, 0.022225, 0.0381):
                        z = Z0 + u * RU + off
                        b.box("Port", hx_c - 0.0045, hx_c + 0.0045, ry0 - 0.0004, ry0, z - 0.0045, z + 0.0045)

    # fixed rear perforated door
    perforated_door(b, hy + 0.02, hy, -DOOR_HALF_W, DOOR_HALF_W, DOOR_Z0, DOOR_Z1, handle_x=-0.255)

    # equipment, bottom (U index 0) to top. Gaps are deliberate: pulled servers.
    ups_2u(b, 0)
    ups_2u(b, 2)
    blank(b, 4, 1)
    server_2u(b, 5)
    server_2u(b, 7, dead_bias=0.4)
    # 9-10 empty: the missing box
    server_2u(b, 11)
    server_2u(b, 13, dead_bias=0.55)
    blank(b, 15, 1)
    for u in range(16, 22):
        server_1u(b, u, dead_bias=0.3 if u == 19 else 0.0)
    blank(b, 22, 2)
    server_2u(b, 24)
    server_2u(b, 26)
    server_1u(b, 28)
    server_1u(b, 29, dead_bias=0.55)
    blank(b, 30, 2)
    # 32 empty
    cable_manager_1u(b, 33)
    switch_1u(b, 34)
    cable_manager_1u(b, 35)
    patch_panel_1u(b, 36)
    switch_1u(b, 37)
    patch_panel_1u(b, 38)
    cable_manager_1u(b, 39)
    # 40-41 empty

    return b.finish("SM_ServerRack", mats)


def build_door(mats):
    """Front door built in hinge-local space: hinge axis at origin, door extends +X."""
    b = MeshBuilder()
    width = 2 * DOOR_HALF_W
    perforated_door(b, -0.02, 0.0, 0.0, width, 0.0, DOOR_Z1 - DOOR_Z0, handle_x=width - 0.035)
    for z in (0.25, (DOOR_Z1 - DOOR_Z0) / 2, DOOR_Z1 - DOOR_Z0 - 0.25):
        b.cyl("Steel", (-0.002, -0.01, z), 0.008, 0.07, axis="Z", seg=12)
    ob = b.finish("SM_ServerRack_Door", mats)
    return ob


# ---------------------------------------------------------------- export / preview
def export_fbx(path, objects):
    bpy.ops.object.select_all(action="DESELECT")
    for o in objects:
        o.select_set(True)
    bpy.context.view_layer.objects.active = objects[0]
    bpy.ops.export_scene.fbx(filepath=path, use_selection=True, object_types={"MESH"},
                             mesh_smooth_type="FACE", apply_unit_scale=True,
                             add_leaf_bones=False, bake_anim=False, path_mode="AUTO")


def setup_preview_scene():
    scn = bpy.context.scene
    for eng in ("BLENDER_EEVEE_NEXT", "BLENDER_EEVEE"):
        try:
            scn.render.engine = eng
            break
        except TypeError:
            continue
    scn.render.resolution_x, scn.render.resolution_y = 1100, 1400
    world = bpy.data.worlds.new("World")
    world.use_nodes = True
    world.node_tree.nodes["Background"].inputs["Color"].default_value = (0.02, 0.022, 0.026, 1)
    scn.world = world

    floor_me = bpy.data.meshes.new("Floor")
    bm = bmesh.new()
    bmesh.ops.create_grid(bm, x_segments=1, y_segments=1, size=6)
    bm.to_mesh(floor_me)
    bm.free()
    floor = bpy.data.objects.new("PreviewFloor", floor_me)
    fm = bpy.data.materials.new("PreviewFloor")
    fm.use_nodes = True
    fm.node_tree.nodes["Principled BSDF"].inputs["Base Color"].default_value = (0.12, 0.12, 0.13, 1)
    fm.node_tree.nodes["Principled BSDF"].inputs["Roughness"].default_value = 0.6
    floor_me.materials.append(fm)
    scn.collection.objects.link(floor)

    def light(name, kind, loc, energy, size=1.0, color=(1, 1, 1)):
        ld = bpy.data.lights.new(name, kind)
        ld.energy = energy
        ld.color = color
        if kind == "AREA":
            ld.size = size
        o = bpy.data.objects.new(name, ld)
        o.location = loc
        o.rotation_euler = (Vector((0, 0, 1.0)) - Vector(loc)).to_track_quat("-Z", "Y").to_euler()
        scn.collection.objects.link(o)
        return o

    light("Key", "AREA", (2.2, -2.4, 3.0), 900, 2.0, (1.0, 0.96, 0.9))
    light("Fill", "AREA", (-2.5, -1.5, 1.5), 250, 2.5, (0.75, 0.85, 1.0))
    light("Rim", "AREA", (0.5, 2.8, 2.6), 500, 1.5)

    cam_d = bpy.data.cameras.new("Cam")
    cam_d.lens = 40
    cam = bpy.data.objects.new("PreviewCam", cam_d)
    scn.collection.objects.link(cam)
    scn.camera = cam
    return cam, [floor]


def aim(cam, loc, target):
    cam.location = loc
    cam.rotation_euler = (Vector(target) - Vector(loc)).to_track_quat("-Z", "Y").to_euler()


def main():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scn = bpy.context.scene
    scn.unit_settings.system = "METRIC"
    scn.unit_settings.scale_length = 1.0

    perf = make_perforation_texture(os.path.join(OUT, "T_ServerRack_Perforation.png"))
    mats = build_materials(perf)

    rack = build_rack(mats)
    rack_col = collision_box("UCX_SM_ServerRack_00", -W / 2, W / 2, -D / 2, D / 2, 0.0, TOP_TOP)

    door = build_door(mats)
    door_col = collision_box("UCX_SM_ServerRack_Door_00", 0.0, 2 * DOOR_HALF_W, -0.02, 0.0,
                             0.0, DOOR_Z1 - DOOR_Z0)
    hinge = Vector((-DOOR_HALF_W, -D / 2, DOOR_Z0))

    export_fbx(os.path.join(OUT, "SM_ServerRack.fbx"), [rack, rack_col])
    export_fbx(os.path.join(OUT, "SM_ServerRack_Door.fbx"), [door, door_col])

    door.location = door_col.location = hinge
    door_col.parent = None
    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(OUT, "SM_ServerRack.blend"))

    tris = sum(len(p.vertices) - 2 for o in (rack, door) for p in o.data.polygons)
    print(f"[rack] triangles: {tris}")
    print(f"[rack] door hinge offset (UE cm, X fwd flip may apply): "
          f"{hinge.x * 100:.1f}, {hinge.y * 100:.1f}, {hinge.z * 100:.1f}")

    cam, _ = setup_preview_scene()
    rack_col.hide_render = door_col.hide_render = True
    door.rotation_euler.z = math.radians(-105)
    aim(cam, (1.75, -2.55, 1.45), (0.0, -0.3, 0.98))
    scn.render.filepath = os.path.join(OUT, "preview_front.png")
    bpy.ops.render.render(write_still=True)

    door.rotation_euler.z = 0
    aim(cam, (-1.6, 2.7, 1.5), (0.0, 0.0, 0.95))
    scn.render.filepath = os.path.join(OUT, "preview_rear.png")
    bpy.ops.render.render(write_still=True)


main()
