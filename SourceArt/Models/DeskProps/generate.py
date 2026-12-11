"""Small personal desk props for the office stations.

Run headless from the repo root:
    /Applications/Blender.app/Contents/MacOS/Blender --background --factory-startup \
        --python SourceArt/Models/DeskProps/generate.py

Outputs (next to this script):
    SM_DeskProp_<Name>.fbx   one per prop, mesh + UCX box collision,
                             pivot at bottom centre (sits on the desk at z=0)
    DeskProps.blend          all props laid out on a grid
    preview.png

Conventions: Blender metres (UE imports as cm). All props share one material
palette named M_DeskProp_* so the UE import reuses the same material assets.

Props: ClaudeMascot (desk figurine), Mug, PenCup, Plant, PhotoFrame, PaperStack, Binders, Stapler,
RubberDuck, DeskCalendar, SodaCan, WaterBottle, NamePlate, FloppyDisks.
"""

import math
import os
import random

import bmesh
import bpy
from mathutils import Euler, Matrix, Vector

OUT = os.path.dirname(os.path.abspath(__file__))
random.seed(7)

#            base colour             metal rough
MATS = {
    "CeramicWhite": ((0.82, 0.82, 0.79), 0.0, 0.25),
    "CeramicTeal":  ((0.04, 0.32, 0.34), 0.0, 0.30),
    "Coffee":       ((0.05, 0.025, 0.012), 0.0, 0.08),
    "PlasticBlack": ((0.02, 0.02, 0.022), 0.0, 0.50),
    "PlasticGrey":  ((0.22, 0.23, 0.24), 0.0, 0.50),
    "Metal":        ((0.60, 0.60, 0.62), 1.0, 0.30),
    "Brass":        ((0.70, 0.50, 0.22), 1.0, 0.30),
    "Paper":        ((0.85, 0.84, 0.80), 0.0, 0.85),
    "Terracotta":   ((0.45, 0.18, 0.09), 0.0, 0.85),
    "Soil":         ((0.06, 0.04, 0.025), 0.0, 1.00),
    "Leaf":         ((0.18, 0.34, 0.20), 0.0, 0.55),
    "Wood":         ((0.33, 0.20, 0.11), 0.0, 0.50),
    "Photo":        ((0.28, 0.40, 0.52), 0.0, 0.30),
    "DuckYellow":   ((0.95, 0.74, 0.05), 0.0, 0.35),
    "DuckOrange":   ((0.90, 0.32, 0.02), 0.0, 0.40),
    "BinderBlue":   ((0.05, 0.11, 0.33), 0.0, 0.50),
    "BinderRed":    ((0.42, 0.05, 0.05), 0.0, 0.50),
    "PenBlue":      ((0.04, 0.10, 0.50), 0.0, 0.40),
    "PenRed":       ((0.60, 0.05, 0.05), 0.0, 0.40),
    "Pencil":       ((0.90, 0.62, 0.05), 0.0, 0.50),
    "CanPaint":     ((0.10, 0.42, 0.14), 0.6, 0.35),
    "ClearPlastic": ((0.55, 0.70, 0.80), 0.0, 0.08),
    "CalRed":       ((0.62, 0.07, 0.06), 0.0, 0.60),
    "FloppyBlue":   ((0.08, 0.18, 0.42), 0.0, 0.45),
    "Bulb":         ((1.00, 0.92, 0.75), 0.0, 0.20),
    "LCD":          ((0.12, 0.16, 0.12), 0.0, 0.15),
    "NotebookCover": ((0.07, 0.20, 0.16), 0.0, 0.60),
    "TissueBlue":   ((0.35, 0.55, 0.75), 0.0, 0.70),
    "CactusGreen":  ((0.15, 0.38, 0.18), 0.0, 0.60),
    "Tape":         ((0.85, 0.70, 0.35), 0.0, 0.20),
    "CableBlue":    ((0.10, 0.35, 0.75), 0.0, 0.40),
    "CDSilver":     ((0.75, 0.77, 0.80), 1.0, 0.08),
    "ClaudeOrange": ((0.693, 0.184, 0.095), 0.0, 0.45),
}

M = {}


def build_materials():
    for name, ((r, g, b), metal, rough) in MATS.items():
        m = bpy.data.materials.new("M_DeskProp_" + name)
        m.use_nodes = True
        bsdf = m.node_tree.nodes["Principled BSDF"]
        bsdf.inputs["Base Color"].default_value = (r, g, b, 1)
        bsdf.inputs["Metallic"].default_value = metal
        bsdf.inputs["Roughness"].default_value = rough
        m.diffuse_color = (r, g, b, 1)
        M[name] = m


# --------------------------------------------------------------------------- helpers

def xform(loc=(0, 0, 0), rot=(0, 0, 0), scale=(1, 1, 1)):
    return Matrix.LocRotScale(Vector(loc), Euler([math.radians(a) for a in rot]), Vector(scale))


def link(name, bm, mat, mtx=None):
    if mtx is not None:
        bmesh.ops.transform(bm, matrix=mtx, verts=bm.verts)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    me = bpy.data.meshes.new(name)
    bm.to_mesh(me)
    bm.free()
    me.materials.append(M[mat])
    ob = bpy.data.objects.new(name, me)
    bpy.context.scene.collection.objects.link(ob)
    return ob


def box(mat, c, s, mtx=None, bevel=0.0):
    bm = bmesh.new()
    bmesh.ops.create_cube(bm, size=1.0)
    for v in bm.verts:
        v.co = Vector((c[0] + v.co.x * s[0], c[1] + v.co.y * s[1], c[2] + v.co.z * s[2]))
    if bevel > 0:
        bmesh.ops.bevel(bm, geom=list(bm.edges), offset=bevel, segments=2,
                        affect="EDGES", profile=0.5)
    return link("box", bm, mat, mtx)


def cyl(mat, r, depth, seg=16, mtx=None, r2=None):
    """Cylinder (or cone with r2) along +Z, base at z=0."""
    bm = bmesh.new()
    bmesh.ops.create_cone(bm, cap_ends=True, cap_tris=False, segments=seg,
                          radius1=r, radius2=r if r2 is None else r2, depth=depth)
    bmesh.ops.translate(bm, vec=(0, 0, depth / 2), verts=bm.verts)
    return link("cyl", bm, mat, mtx)


def sphere(mat, r, mtx=None, u=12, v=8):
    bm = bmesh.new()
    bmesh.ops.create_uvsphere(bm, u_segments=u, v_segments=v, radius=r)
    return link("sphere", bm, mat, mtx)


def lathe(mat, prof, seg=24, mtx=None, closed=False):
    """Revolve a (radius, z) profile around Z. r=0 points become poles.
    closed=True joins the last profile point back to the first (rings/tubes)."""
    if closed:
        prof = list(prof) + [prof[0]]
    bm = bmesh.new()
    angs = [2 * math.pi * i / seg for i in range(seg)]
    rings = []
    for r, z in prof:
        if r < 1e-6:
            rings.append([bm.verts.new((0, 0, z))])
        else:
            rings.append([bm.verts.new((r * math.cos(a), r * math.sin(a), z)) for a in angs])
    for a, b in zip(rings, rings[1:]):
        for i in range(seg):
            j = (i + 1) % seg
            if len(a) == 1 and len(b) == 1:
                break
            if len(a) == 1:
                bm.faces.new((a[0], b[i], b[j]))
            elif len(b) == 1:
                bm.faces.new((a[i], a[j], b[0]))
            else:
                bm.faces.new((a[i], a[j], b[j], b[i]))
    return link("lathe", bm, mat, mtx)


def torus_arc(mat, R, r, a0, a1, seg=12, tseg=8, mtx=None):
    """Tube following an arc of radius R in the XZ plane, angles in degrees."""
    bm = bmesh.new()
    rings = []
    for i in range(seg + 1):
        t = math.radians(a0 + (a1 - a0) * i / seg)
        radial = Vector((math.cos(t), 0, math.sin(t)))
        c = radial * R
        ring = []
        for k in range(tseg):
            p = 2 * math.pi * k / tseg
            ring.append(bm.verts.new(c + radial * (r * math.cos(p)) + Vector((0, r * math.sin(p), 0))))
        rings.append(ring)
    for a, b in zip(rings, rings[1:]):
        for k in range(tseg):
            kk = (k + 1) % tseg
            bm.faces.new((a[k], a[kk], b[kk], b[k]))
    return link("torus", bm, mat, mtx)


def extrude_x(mat, prof_yz, length, mtx=None):
    """Prism: a closed (y, z) polygon extruded along X, centred on x=0."""
    bm = bmesh.new()
    n = len(prof_yz)
    left = [bm.verts.new((-length / 2, y, z)) for y, z in prof_yz]
    right = [bm.verts.new((length / 2, y, z)) for y, z in prof_yz]
    bm.faces.new(list(reversed(left)))
    bm.faces.new(right)
    for i in range(n):
        j = (i + 1) % n
        bm.faces.new((left[i], left[j], right[j], right[i]))
    return link("prism", bm, mat, mtx)


def finish(name, parts):
    """Join parts, put pivot at bottom centre, UVs, smoothing, UCX collision."""
    bpy.ops.object.select_all(action="DESELECT")
    for ob in parts:
        ob.select_set(True)
    bpy.context.view_layer.objects.active = parts[0]
    bpy.ops.object.join()
    ob = bpy.context.view_layer.objects.active
    ob.name = ob.data.name = name
    me = ob.data

    co = [v.co for v in me.vertices]
    lo = Vector((min(c.x for c in co), min(c.y for c in co), min(c.z for c in co)))
    hi = Vector((max(c.x for c in co), max(c.y for c in co), max(c.z for c in co)))
    shift = Vector((-(lo.x + hi.x) / 2, -(lo.y + hi.y) / 2, -lo.z))
    me.transform(Matrix.Translation(shift))
    lo, hi = lo + shift, hi + shift

    # box-projected UVs, 1 tile per 10 cm (props are small)
    uv = me.uv_layers.new(name="UVMap")
    for poly in me.polygons:
        n = poly.normal
        ax = max(range(3), key=lambda i: abs(n[i]))
        for li in poly.loop_indices:
            c = me.vertices[me.loops[li].vertex_index].co * 10
            uv.data[li].uv = ((c.y, c.z) if ax == 0 else (c.x, c.z) if ax == 1 else (c.x, c.y))

    bpy.ops.object.shade_smooth_by_angle(angle=math.radians(35))

    # single box hull matching the bounds
    bm = bmesh.new()
    bmesh.ops.create_cube(bm, size=1.0)
    ctr, size = (lo + hi) / 2, hi - lo
    for v in bm.verts:
        v.co = Vector((ctr.x + v.co.x * size.x, ctr.y + v.co.y * size.y, ctr.z + v.co.z * size.z))
    cme = bpy.data.meshes.new(f"UCX_{name}_00")
    bm.to_mesh(cme)
    bm.free()
    col = bpy.data.objects.new(cme.name, cme)
    bpy.context.scene.collection.objects.link(col)
    col.display_type = "WIRE"
    col.hide_render = True
    return ob, col


# --------------------------------------------------------------------------- props

def mug():
    prof = [(0, 0), (0.036, 0), (0.040, 0.003), (0.041, 0.010), (0.041, 0.092),
            (0.0405, 0.095), (0.0375, 0.095), (0.037, 0.090), (0.037, 0.012),
            (0.033, 0.008), (0, 0.008)]
    return [
        lathe("CeramicWhite", prof, 28),
        lathe("CeramicTeal", [(0.0413, 0.058), (0.0413, 0.072)], 28),
        cyl("Coffee", 0.0368, 0.002, 28, xform((0, 0, 0.077))),
        torus_arc("CeramicWhite", 0.024, 0.0062, -80, 80, 12, 8,
                  xform((0.040, 0, 0.050), scale=(1, 1, 1.12))),
    ]


def pen_cup():
    prof = [(0, 0), (0.033, 0), (0.034, 0.002), (0.034, 0.105), (0.031, 0.105),
            (0.031, 0.006), (0, 0.006)]
    parts = [lathe("PlasticGrey", prof, 20)]
    pens = [((0.012, 0.008), 0.145, "PenBlue", "cap"),
            ((-0.011, 0.011), 0.140, "PenRed", "cap"),
            ((0.004, -0.013), 0.170, "Pencil", "lead"),
            ((-0.012, -0.007), 0.150, "PlasticBlack", "cap")]
    for (x, y), ln, mat, kind in pens:
        d = Vector((x, y, 0)).normalized()
        t = math.radians(7)
        q = Vector((0, 0, 1)).rotation_difference(Vector((d.x * math.sin(t), d.y * math.sin(t), math.cos(t))))
        m = Matrix.Translation((x, y, 0.007)) @ q.to_matrix().to_4x4()
        if kind == "lead":
            parts.append(cyl(mat, 0.0042, ln - 0.018, 6, m))
            parts.append(cyl("Wood", 0.0042, 0.015, 6, m @ Matrix.Translation((0, 0, ln - 0.018)), r2=0.0012))
            parts.append(cyl("PlasticBlack", 0.0012, 0.003, 6, m @ Matrix.Translation((0, 0, ln - 0.003)), r2=0.0))
        else:
            parts.append(cyl(mat, 0.0045, ln - 0.03, 10, m))
            parts.append(cyl("PlasticBlack" if mat != "PlasticBlack" else "PlasticGrey",
                             0.0050, 0.03, 10, m @ Matrix.Translation((0, 0, ln - 0.03))))
            parts.append(box("Metal", (0.0055, 0, 0.012), (0.0015, 0.002, 0.022),
                             m @ Matrix.Translation((0, 0, ln - 0.03))))
    return parts


def plant():
    prof = [(0, 0), (0.036, 0), (0.038, 0.002), (0.046, 0.068), (0.051, 0.068),
            (0.051, 0.082), (0.047, 0.082), (0.0445, 0.066), (0, 0.066)]
    parts = [lathe("Terracotta", prof, 24),
             cyl("Soil", 0.0452, 0.004, 24, xform((0, 0, 0.070)))]
    rings = [(9, 0.012, 22, (0.024, 0.011, 0.006)),
             (7, 0.006, 42, (0.019, 0.009, 0.005)),
             (5, 0.002, 65, (0.013, 0.007, 0.004))]
    for idx, (count, rad, elev, (L, W, T)) in enumerate(rings):
        for i in range(count):
            phi = 360 * i / count + idx * 20
            m = (xform((0, 0, 0.074)) @ xform(rot=(0, 0, phi)) @ xform((rad, 0, 0))
                 @ xform(rot=(0, -elev, 0)) @ xform((L * 0.85, 0, 0), scale=(L, W, T)))
            parts.append(sphere("Leaf", 1.0, m, 10, 6))
    parts.append(sphere("Leaf", 0.006, xform((0, 0, 0.080)), 8, 6))
    return parts


def photo_frame():
    W, H, T, B = 0.13, 0.18, 0.014, 0.016
    tilt = xform(rot=(-12, 0, 0))
    parts = [
        box("Wood", (-W / 2 + B / 2, 0, H / 2), (B, T, H), tilt, 0.002),
        box("Wood", (W / 2 - B / 2, 0, H / 2), (B, T, H), tilt, 0.002),
        box("Wood", (0, 0, B / 2), (W - 2 * B + 0.002, T, B), tilt, 0.002),
        box("Wood", (0, 0, H - B / 2), (W - 2 * B + 0.002, T, B), tilt, 0.002),
        box("Photo", (0, -0.001, H / 2), (W - 2 * B + 0.002, 0.004, H - 2 * B + 0.002), tilt),
        box("PlasticBlack", (0, 0.004, H / 2), (W - 2 * B + 0.002, 0.004, H - 2 * B + 0.002), tilt),
    ]
    # kickstand from the back panel down to the desk
    top = tilt @ Vector((0, T / 2, 0.12))
    foot = Vector((0, top.y + 0.048, 0.0))
    mid, d = (top + foot) / 2, (top - foot)
    a = math.degrees(math.atan2(-d.y, d.z))
    parts.append(box("PlasticBlack", (0, 0, 0), (0.025, 0.004, d.length), xform(mid, (a, 0, 0))))
    return parts


def paper_stack():
    parts, z = [], 0.0
    for i in range(6):
        th = 0.0035
        m = xform((random.uniform(-0.004, 0.004), random.uniform(-0.004, 0.004), z + th / 2),
                  (0, 0, random.uniform(-3, 3)))
        parts.append(box("Paper", (0, 0, 0), (0.210, 0.297, th), m))
        z += th
    yf = -0.1485 + 0.006
    parts.append(box("PlasticBlack", (0, yf, z / 2), (0.032, 0.016, z + 0.004), bevel=0.001))
    parts.append(torus_arc("Metal", 0.011, 0.0011, 0, 180, 10, 6,
                           xform((0, yf + 0.004, z + 0.003), (90, 0, 0), (1.0, 1.0, 1.4))))
    return parts


def binders():
    parts = []
    for x, mat in ((-0.06, "BinderBlue"), (0.0, "BinderRed"), (0.06, "PlasticGrey")):
        parts.append(box(mat, (x, 0, 0.1575), (0.055, 0.285, 0.315), bevel=0.003))
        parts.append(box("Paper", (x, -0.1425, 0.215), (0.038, 0.002, 0.11)))
        parts.append(cyl("PlasticBlack", 0.012, 0.002, 16,
                         xform((x, -0.1435, 0.06), (90, 0, 0))))
    return parts


def stapler():
    return [
        box("PlasticBlack", (0, 0, 0.006), (0.170, 0.038, 0.012), bevel=0.003),
        box("Metal", (0.004, 0, 0.0175), (0.140, 0.026, 0.011)),
        box("PlasticBlack", (0.004, 0, 0.0325), (0.160, 0.034, 0.020),
            xform(rot=(0, 1.5, 0)), bevel=0.005),
        box("Metal", (0.062, 0, 0.0125), (0.040, 0.030, 0.0015)),
        cyl("Metal", 0.008, 0.040, 12, xform((-0.074, 0.020, 0.020), (90, 0, 0))),
    ]


def rubber_duck():
    return [
        sphere("DuckYellow", 0.04, xform((0, 0, 0.032), scale=(1.2, 1.0, 0.8)), 16, 10),
        sphere("DuckYellow", 0.025, xform((0.026, 0, 0.074)), 14, 10),
        sphere("DuckOrange", 0.012, xform((0.050, 0, 0.070), scale=(1.4, 1.0, 0.45)), 10, 6),
        sphere("PlasticBlack", 0.004, xform((0.042, 0.012, 0.082)), 8, 6),
        sphere("PlasticBlack", 0.004, xform((0.042, -0.012, 0.082)), 8, 6),
        cyl("DuckYellow", 0.014, 0.025, 10, xform((-0.040, 0, 0.040), (0, -50, 0)), r2=0.0),
    ]


def desk_calendar():
    L, half = 0.11, 0.035
    h = math.sqrt(L * L - half * half)
    a = math.degrees(math.asin(half / L))
    parts = []
    for side in (-1, 1):
        m = xform((0, side * half / 2, h / 2), (side * a, 0, 0))
        parts.append(box("PlasticBlack", (0, 0, 0), (0.150, 0.003, L), m))
        parts.append(box("Paper", (0, side * 0.0025, -0.006), (0.140, 0.002, 0.096), m))
        parts.append(box("CalRed", (0, side * 0.0027, 0.033), (0.140, 0.0022, 0.022), m))
    parts.append(cyl("Metal", 0.004, 0.13, 10, xform((-0.065, 0, h), (0, 90, 0))))
    return parts


def soda_can():
    prof = [(0, 0.003), (0.022, 0), (0.029, 0.002), (0.033, 0.012), (0.033, 0.110),
            (0.027, 0.120), (0.0265, 0.122), (0.025, 0.1215), (0.024, 0.119), (0, 0.119)]
    return [
        lathe("Metal", prof, 24),
        lathe("CanPaint", [(0.0333, 0.013), (0.0333, 0.109)], 24),
        box("Metal", (0, 0.008, 0.1195), (0.012, 0.020, 0.001)),
    ]


def water_bottle():
    prof = [(0, 0), (0.030, 0), (0.0325, 0.004), (0.0325, 0.150), (0.031, 0.168),
            (0.020, 0.188), (0.0135, 0.196), (0.0135, 0.205), (0, 0.205)]
    return [
        lathe("ClearPlastic", prof, 24),
        lathe("CeramicTeal", [(0.0328, 0.060), (0.0328, 0.115)], 24),
        cyl("FloppyBlue", 0.0155, 0.020, 16, xform((0, 0, 0.198))),
    ]


def name_plate():
    prof = [(-0.030, 0), (0.020, 0), (0.020, 0.045), (0.012, 0.045)]
    sy, sz = 0.012 - (-0.030), 0.045
    n = Vector((0, -sz, sy)).normalized()
    a = math.degrees(math.atan2(n.z, n.y))
    mid = Vector((0, (-0.030 + 0.012) / 2, 0.0225)) + n * 0.0008
    return [
        extrude_x("Wood", prof, 0.22),
        box("Brass", (0, 0, 0), (0.200, 0.0015, 0.045), xform(mid, (a, 0, 0))),
    ]


def floppy_disks():
    parts, z = [], 0.0
    colours = ["PlasticBlack", "FloppyBlue", "PlasticGrey", "PlasticBlack", "CalRed"]
    for i, col in enumerate(colours):
        th = 0.0033
        m = xform((random.uniform(-0.005, 0.005), random.uniform(-0.005, 0.005), z + th / 2),
                  (0, 0, random.uniform(-12, 12)))
        parts.append(box(col, (0, 0, 0), (0.090, 0.094, th), m, 0.0006))
        parts.append(box("Metal", (0.006, 0.030, 0), (0.046, 0.034, th + 0.0003), m))
        parts.append(box("Paper", (0, -0.016, 0), (0.072, 0.050, th + 0.0002), m))
        z += th + 0.0002
    return parts


# --------------------------------------------------------------------------- batch 2

def desk_lamp():
    j1 = Vector((0, 0, 0.03))
    d1 = Vector((-math.sin(math.radians(20)), 0, math.cos(math.radians(20))))
    j2 = j1 + d1 * 0.30
    d2 = Vector((math.cos(math.radians(15)), 0, -math.sin(math.radians(15))))
    j3 = j2 + d2 * 0.26

    def rod(a, b, r=0.006):
        d = b - a
        q = Vector((0, 0, 1)).rotation_difference(d.normalized())
        return cyl("PlasticBlack", r, d.length, 10, Matrix.Translation(a) @ q.to_matrix().to_4x4())

    shade_rot = xform(rot=(0, -30, 0))
    shade_loc = j3 - shade_rot @ Vector((0, 0, 0.085))
    shade_m = Matrix.Translation(shade_loc) @ shade_rot
    shade = [(0, 0.085), (0.020, 0.080), (0.060, 0.0), (0.057, 0.0), (0.018, 0.075), (0, 0.080)]
    return [
        cyl("PlasticBlack", 0.07, 0.02, 24),
        rod(j1, j2), rod(j2, j3),
        sphere("Metal", 0.011, xform(j1), 10, 8),
        sphere("Metal", 0.011, xform(j2), 10, 8),
        sphere("Metal", 0.010, xform(j3), 10, 8),
        lathe("PlasticGrey", shade, 24, shade_m),
        sphere("Bulb", 0.018, shade_m @ xform((0, 0, 0.040)), 12, 8),
    ]


def headphones():
    parts = [torus_arc("PlasticBlack", 0.085, 0.007, 0, 180, 20, 8,
                       xform((0, 0, 0.030), (90, 0, 0), (1, 1, 1.4)))]
    for x in (-0.085, 0.085):
        parts.append(cyl("PlasticGrey", 0.042, 0.030, 20, xform((x, 0, 0))))
        parts.append(cyl("PlasticBlack", 0.036, 0.012, 20, xform((x, 0, 0.030))))
        parts.append(box("Metal", (x, 0, 0.034), (0.006, 0.050, 0.008)))
    return parts


def desk_phone():
    y0, z0, y1, z1 = -0.09, 0.03, 0.09, 0.06
    th = math.atan2(z1 - z0, y1 - y0)
    L = math.hypot(y1 - y0, z1 - z0)
    n = Vector((0, -math.sin(th), math.cos(th)))
    rot = xform(rot=(math.degrees(th), 0, 0))

    def on_slope(mat, x, s, size, lift=0.0, bevel=0.0):
        p = Vector((x, y0 + s * math.cos(th), z0 + s * math.sin(th))) + n * (size[2] / 2 + lift)
        return box(mat, (0, 0, 0), size, Matrix.Translation(p) @ rot, bevel)

    parts = [extrude_x("PlasticGrey", [(y0, 0), (y1, 0), (y1, z1), (y0, z0)], 0.21),
             on_slope("PlasticBlack", -0.055, L / 2, (0.055, 0.19, 0.035), 0.002, 0.008),
             on_slope("LCD", 0.045, L * 0.80, (0.08, 0.035, 0.002)),
             on_slope("PlasticBlack", 0.045, L * 0.80, (0.09, 0.045, 0.0015))]
    for r in range(4):
        for c in range(3):
            parts.append(on_slope("PlasticBlack", 0.022 + c * 0.023, 0.025 + r * 0.025,
                                  (0.016, 0.016, 0.006), 0, 0.002))
    return parts


def calculator():
    parts = [box("PlasticBlack", (0, 0, 0.006), (0.080, 0.140, 0.012), bevel=0.004),
             box("LCD", (0, 0.045, 0.0125), (0.062, 0.025, 0.002)),
             box("PlasticGrey", (0, 0.064, 0.0122), (0.030, 0.007, 0.0015))]
    for r in range(5):
        for c in range(4):
            col = "CalRed" if (r, c) == (0, 3) else "PlasticGrey"
            parts.append(box(col, (-0.0255 + c * 0.017, 0.020 - r * 0.018, 0.0135),
                             (0.013, 0.012, 0.004), bevel=0.0015))
    return parts


def notebook():
    W, D, H = 0.150, 0.210, 0.012
    parts = [box("NotebookCover", (0, 0, 0.001), (W, D, 0.002)),
             box("NotebookCover", (0, 0, H - 0.001), (W, D, 0.002)),
             box("Paper", (0.0015, 0, H / 2), (W - 0.006, D - 0.006, H - 0.004)),
             box("CalRed", (W / 2 - 0.025, 0, H / 2), (0.005, D + 0.001, H + 0.001))]
    for i in range(14):
        y = -D / 2 + 0.012 + i * (D - 0.024) / 13
        parts.append(torus_arc("Metal", 0.0068, 0.0008, 0, 360, 10, 5,
                               xform((-W / 2 + 0.002, y, H / 2))))
    return parts


def tape_dispenser():
    roll = [(0.013, -0.009), (0.030, -0.009), (0.030, 0.009), (0.013, 0.009)]
    return [
        box("PlasticBlack", (0, 0, 0.016), (0.140, 0.050, 0.032), bevel=0.008),
        box("PlasticBlack", (-0.005, 0, 0.040), (0.070, 0.044, 0.020), bevel=0.006),
        lathe("Tape", roll, 24, xform((0, 0, 0.052), (90, 0, 0)), closed=True),
        box("Tape", (0.050, 0, 0.0595), (0.040, 0.018, 0.0006), xform(rot=(0, 12, 0))),
        box("Metal", (0.068, 0, 0.036), (0.004, 0.022, 0.010)),
    ]


def scissors():
    parts = []
    for side in (-1, 1):
        m = xform((0, 0, 0.0025 + (side + 1) * 0.0012), (0, 0, side * 6))
        parts.append(box("Metal", (0.045, 0, 0), (0.100, 0.007, 0.0018), m))
        parts.append(box("CalRed", (-0.022, 0, 0), (0.028, 0.008, 0.004),
                         m @ xform(rot=(0, 0, side * 14))))
        parts.append(torus_arc("CalRed", 0.013, 0.0035, 0, 360, 16, 6,
                               m @ xform((-0.048, side * 0.012, 0), (90, 0, 0), (1.3, 1, 1))))
    parts.append(cyl("Metal", 0.003, 0.007, 10, xform((0, 0, 0.0005))))
    return parts


def paper_clip_dish():
    prof = [(0, 0), (0.040, 0), (0.046, 0.015), (0.043, 0.015), (0.038, 0.004), (0, 0.004)]
    parts = [lathe("PlasticGrey", prof, 24)]
    for i in range(9):
        r, a = random.uniform(0, 0.022), random.uniform(0, 2 * math.pi)
        parts.append(torus_arc("Metal", 0.0045, 0.0006, 0, 360, 14, 4,
                               xform((r * math.cos(a), r * math.sin(a), 0.0055 + 0.0012 * (i % 3)),
                                     (90 + random.uniform(-8, 8), 0, random.uniform(0, 180)),
                                     (2.4, 1, 1))))
    return parts


def tissue_box():
    return [
        box("TissueBlue", (0, 0, 0.045), (0.240, 0.120, 0.090), bevel=0.002),
        cyl("PlasticBlack", 0.040, 0.0006, 20, xform((0, 0, 0.090), scale=(2.0, 0.45, 1))),
        sphere("Paper", 0.030, xform((0, 0, 0.105), (0, 0, 8), (1.5, 0.45, 1.1)), 12, 8),
    ]


def travel_mug():
    body = [(0, 0), (0.031, 0), (0.033, 0.003), (0.040, 0.150), (0, 0.150)]
    lid = [(0, 0.148), (0.0415, 0.148), (0.042, 0.168), (0.036, 0.176), (0, 0.176)]
    return [
        lathe("Metal", body, 28),
        lathe("PlasticBlack", [(0.0355, 0.035), (0.0385, 0.105)], 28),
        lathe("PlasticBlack", lid, 28),
        box("PlasticBlack", (0.026, 0, 0.178), (0.016, 0.010, 0.006), bevel=0.002),
    ]


def cactus():
    pot = [(0, 0), (0.026, 0), (0.030, 0.050), (0.033, 0.050), (0.033, 0.058),
           (0.029, 0.058), (0.027, 0.046), (0, 0.046)]
    return [
        lathe("CeramicWhite", pot, 20),
        cyl("Soil", 0.028, 0.004, 20, xform((0, 0, 0.050))),
        sphere("CactusGreen", 0.020, xform((0, 0, 0.092), scale=(1, 1, 2.3)), 12, 10),
        sphere("CactusGreen", 0.009, xform((0.020, 0, 0.098), (0, 20, 0), (1, 1, 2.0)), 10, 8),
        sphere("CalRed", 0.006, xform((0, 0, 0.138)), 8, 6),
    ]


def cd_spindle():
    return [
        cyl("PlasticBlack", 0.066, 0.010, 32),
        cyl("PlasticBlack", 0.0068, 0.095, 12, xform((0, 0, 0.010))),
        lathe("CDSilver", [(0.0075, 0.010), (0.060, 0.010), (0.060, 0.038), (0.0075, 0.038)],
              32, closed=True),
        lathe("Paper", [(0.0075, 0.0385), (0.058, 0.0385), (0.058, 0.039), (0.0075, 0.039)],
              32, closed=True),
    ]


def cable_coil():
    parts = []
    for i in range(6):
        parts.append(torus_arc("CableBlue", 0.060 + random.uniform(-0.004, 0.004), 0.003,
                               0, 360, 32, 6,
                               xform((random.uniform(-0.004, 0.004), random.uniform(-0.004, 0.004),
                                      0.003 + 0.0045 * (i % 2)),
                                     (90 + random.uniform(-4, 4), 0, random.uniform(0, 360)))))
    parts.append(box("PlasticBlack", (0.060, 0, 0.006), (0.010, 0.022, 0.014), bevel=0.001))
    parts.append(box("ClearPlastic", (0.035, -0.085, 0.004), (0.014, 0.022, 0.008)))
    parts.append(box("CableBlue", (0.035, -0.068, 0.003), (0.006, 0.014, 0.006)))
    return parts


def letter_tray():
    W, D, H, T = 0.255, 0.330, 0.060, 0.004
    parts = []
    for tier in range(2):
        z, y = tier * 0.075, tier * 0.02
        parts += [box("PlasticBlack", (0, y, z + T / 2), (W, D, T)),
                  box("PlasticBlack", (-W / 2 + T / 2, y, z + H / 2), (T, D, H)),
                  box("PlasticBlack", (W / 2 - T / 2, y, z + H / 2), (T, D, H)),
                  box("PlasticBlack", (0, y + D / 2 - T / 2, z + H / 2), (W, T, H)),
                  box("PlasticBlack", (0, y - D / 2 + T / 2, z + 0.012), (W, T, 0.024))]
        parts.append(box("Paper", (0, y + 0.005, z + T + 0.004 + tier * 0.003),
                         (0.210, 0.297, 0.008 + tier * 0.006)))
    for x in (-W / 2 + T / 2, W / 2 - T / 2):
        parts.append(box("PlasticBlack", (x, D / 2 - 0.01, 0.075), (T, 0.02, 0.15)))
    return parts


def alarm_clock():
    body = xform((0, 0.015, 0.058), (90, 0, 0))
    return [
        cyl("CalRed", 0.045, 0.030, 28, body),
        cyl("Paper", 0.039, 0.001, 28, xform((0, -0.0150, 0.058), (90, 0, 0))),
        box("PlasticBlack", (0, -0.0165, 0.070), (0.003, 0.001, 0.026)),
        box("PlasticBlack", (0.010, -0.0168, 0.058), (0.020, 0.001, 0.003)),
        sphere("Metal", 0.018, xform((-0.026, 0, 0.100), scale=(1, 1, 0.7)), 12, 8),
        sphere("Metal", 0.018, xform((0.026, 0, 0.100), scale=(1, 1, 0.7)), 12, 8),
        box("Metal", (0, 0, 0.108), (0.050, 0.004, 0.003)),
        sphere("PlasticBlack", 0.007, xform((-0.024, 0, 0.012)), 8, 6),
        sphere("PlasticBlack", 0.007, xform((0.024, 0, 0.012)), 8, 6),
    ]


def claude_mascot():
    """Blocky pixel-style Claude critter: wide body, two slit eyes, side nubs, four legs."""
    u = 0.01
    legs = 3 * u
    parts = [box("ClaudeOrange", (0, 0, legs + 3 * u), (10 * u, 6 * u, 6 * u), bevel=0.0015)]
    for x in (-4, -2, 2, 4):
        parts.append(box("ClaudeOrange", (x * u - (0.5 * u if x < 0 else -0.5 * u), 0, legs / 2 + 0.0005),
                         (u, 2 * u, legs + 0.001), bevel=0.001))
    for side in (-1, 1):
        parts.append(box("ClaudeOrange", (side * 5.5 * u, 0, legs + 2.5 * u), (u, 2 * u, 2 * u), bevel=0.001))
        parts.append(box("PlasticBlack", (side * 2.5 * u, -3 * u - 0.0006, legs + 4 * u),
                         (u, 0.0015, 2 * u)))
    return parts


PROPS = [
    ("Mug", mug), ("PenCup", pen_cup), ("Plant", plant), ("PhotoFrame", photo_frame),
    ("PaperStack", paper_stack), ("Binders", binders), ("Stapler", stapler),
    ("RubberDuck", rubber_duck), ("DeskCalendar", desk_calendar), ("SodaCan", soda_can),
    ("WaterBottle", water_bottle), ("NamePlate", name_plate), ("FloppyDisks", floppy_disks),
    # batch 2
    ("DeskLamp", desk_lamp), ("Headphones", headphones), ("DeskPhone", desk_phone),
    ("Calculator", calculator), ("Notebook", notebook), ("TapeDispenser", tape_dispenser),
    ("Scissors", scissors), ("PaperClipDish", paper_clip_dish), ("TissueBox", tissue_box),
    ("TravelMug", travel_mug), ("Cactus", cactus), ("CDSpindle", cd_spindle),
    ("CableCoil", cable_coil), ("LetterTray", letter_tray), ("AlarmClock", alarm_clock),
    ("ClaudeMascot", claude_mascot),
]


# --------------------------------------------------------------------------- output

def export_fbx(path, objects):
    bpy.ops.object.select_all(action="DESELECT")
    for o in objects:
        o.select_set(True)
    bpy.context.view_layer.objects.active = objects[0]
    bpy.ops.export_scene.fbx(filepath=path, use_selection=True, object_types={"MESH"},
                             mesh_smooth_type="FACE", apply_unit_scale=True,
                             add_leaf_bones=False, bake_anim=False)


def preview(layout):
    scn = bpy.context.scene
    for eng in ("BLENDER_EEVEE_NEXT", "BLENDER_EEVEE"):
        try:
            scn.render.engine = eng
            break
        except TypeError:
            continue
    scn.render.resolution_x, scn.render.resolution_y = 2000, 1300
    scn.view_settings.view_transform = "Standard"
    world = bpy.data.worlds.new("World")
    world.use_nodes = True
    world.node_tree.nodes["Background"].inputs["Color"].default_value = (0.05, 0.055, 0.06, 1)
    world.node_tree.nodes["Background"].inputs["Strength"].default_value = 0.8
    scn.world = world

    desk = bpy.data.meshes.new("Desk")
    desk.from_pydata([(-1.8, -1.3, 0), (1.8, -1.3, 0), (1.8, 1.3, 0), (-1.8, 1.3, 0)], [], [(0, 1, 2, 3)])
    do = bpy.data.objects.new("Desk", desk)
    scn.collection.objects.link(do)
    dm = bpy.data.materials.new("DeskMat")
    dm.use_nodes = True
    dm.node_tree.nodes["Principled BSDF"].inputs["Base Color"].default_value = (0.16, 0.16, 0.17, 1)
    desk.materials.append(dm)

    lm = bpy.data.materials.new("LabelMat")
    lm.use_nodes = True
    lm.node_tree.nodes["Principled BSDF"].inputs["Base Color"].default_value = (0.8, 0.8, 0.8, 1)
    for name, (x, y) in layout:
        cu = bpy.data.curves.new("L_" + name, "FONT")
        cu.body = name
        cu.size = 0.028
        cu.align_x = "CENTER"
        t = bpy.data.objects.new("L_" + name, cu)
        t.location = (x, y - 0.17, 0.001)
        cu.materials.append(lm)
        scn.collection.objects.link(t)

    for name, loc, e in (("Key", (1.2, -1.4, 2.0), 70), ("Fill", (-1.6, 0.4, 1.4), 25),
                         ("Top", (0.0, 0.0, 2.2), 35)):
        ld = bpy.data.lights.new(name, "AREA")
        ld.energy, ld.size = e, 1.5
        o = bpy.data.objects.new(name, ld)
        o.location = loc
        o.rotation_euler = (Vector((0, 0, 0.05)) - Vector(loc)).to_track_quat("-Z", "Y").to_euler()
        scn.collection.objects.link(o)
    cam = bpy.data.objects.new("Cam", bpy.data.cameras.new("Cam"))
    cam.data.lens = 30
    scn.collection.objects.link(cam)
    scn.camera = cam
    cam.location = (0.0, -2.45, 2.05)
    cam.rotation_euler = (Vector((0, -0.05, 0.02)) - cam.location).to_track_quat("-Z", "Y").to_euler()
    scn.render.filepath = os.path.join(OUT, "preview.png")
    bpy.ops.render.render(write_still=True)


def main():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    build_materials()
    built = []
    for name, fn in PROPS:
        sm = "SM_DeskProp_" + name
        ob, col = finish(sm, fn())
        export_fbx(os.path.join(OUT, sm + ".fbx"), [ob, col])
        tris = sum(len(p.vertices) - 2 for p in ob.data.polygons)
        d = ob.dimensions
        print(f"[{sm}] tris: {tris}  dims cm: {d.x*100:.1f} x {d.y*100:.1f} x {d.z*100:.1f}  "
              f"slots: {[m.name for m in ob.data.materials]}")
        built.append((name, ob, col))

    cols, sx, sy = 7, 0.42, 0.50
    layout = []
    for i, (name, ob, col) in enumerate(built):
        r, c = divmod(i, cols)
        x = (c - (cols - 1) / 2) * sx
        y = (1.5 - r) * sy
        ob.location = col.location = (x, y, 0)
        layout.append((name, (x, y)))
    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(OUT, "DeskProps.blend"))
    preview(layout)


main()
