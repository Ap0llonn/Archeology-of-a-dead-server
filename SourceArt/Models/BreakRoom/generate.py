"""Break room set: vending machine, fridge, table, chair, kitchen counters with
sink, wall cabinets, small appliances, framed posters and room signs.

Run headless from the repo root:
    /Applications/Blender.app/Contents/MacOS/Blender --background --factory-startup \
        --python SourceArt/Models/BreakRoom/generate.py

Outputs (next to this script):
    SM_BreakRoom_<Name>.fbx   mesh + UCX collision
    Posters/T_Poster_*.jpg    cropped poster textures (sources in Posters/source,
                              licences in Posters/CREDITS.md)
    materials.json            palette, read by import_ue.py
    BreakRoom.blend, preview.png

Conventions: Blender metres (UE imports as cm), front faces -Y, pivot at the
bottom centre of the footprint. Wall-mounted pieces have their back at y=0.
Materials share one palette named M_BreakRoom_*. Helpers match DeskProps.
"""

import json
import math
import os
import random

import bmesh
import bpy
from mathutils import Euler, Matrix, Vector

OUT = os.path.dirname(os.path.abspath(__file__))
POSTERS = os.path.join(OUT, "Posters")
random.seed(11)

#  name: (linear base colour, metallic, roughness[, emissive strength[, opacity]])
MATS = {
    "White":        ((0.72, 0.73, 0.72), 0.0, 0.35),
    "Cabinet":      ((0.50, 0.52, 0.50), 0.0, 0.50),
    "CabinetTop":   ((0.33, 0.20, 0.11), 0.0, 0.50),
    "Countertop":   ((0.045, 0.047, 0.050), 0.0, 0.28),
    "Steel":        ((0.55, 0.56, 0.58), 1.0, 0.32),
    "SteelDark":    ((0.12, 0.125, 0.13), 0.9, 0.35),
    "Black":        ((0.018, 0.018, 0.020), 0.0, 0.50),
    "Grey":         ((0.20, 0.21, 0.22), 0.0, 0.50),
    "Wood":         ((0.30, 0.19, 0.11), 0.0, 0.45),
    "Teal":         ((0.04, 0.26, 0.28), 0.0, 0.40),
    "VendBlue":     ((0.025, 0.075, 0.22), 0.0, 0.35),
    "VendInside":   ((0.60, 0.62, 0.64), 0.0, 0.60),
    "Glow":         ((0.85, 0.93, 1.00), 0.0, 0.40, 3.0),
    "Sign":         ((0.10, 0.45, 0.95), 0.0, 0.40, 1.5),
    "LCD":          ((0.10, 0.80, 0.40), 0.0, 0.30, 1.5),
    "Glass":        ((0.60, 0.75, 0.80), 0.0, 0.05, 0.0, 0.10),
    "PotGlass":     ((0.05, 0.04, 0.035), 0.0, 0.05),
    "Coffee":       ((0.05, 0.025, 0.012), 0.0, 0.08),
    "Paper":        ((0.85, 0.84, 0.80), 0.0, 0.85),
    "NoteYellow":   ((0.90, 0.75, 0.18), 0.0, 0.85),
    "Red":          ((0.55, 0.05, 0.04), 0.0, 0.40),
    "Orange":       ((0.85, 0.27, 0.03), 0.0, 0.40),
    "Green":        ((0.09, 0.36, 0.11), 0.0, 0.40),
    "Purple":       ((0.22, 0.06, 0.36), 0.0, 0.40),
    "Yellow":       ((0.88, 0.62, 0.05), 0.0, 0.40),
    "Blue":         ((0.05, 0.20, 0.60), 0.0, 0.40),
}

#  name: (source file, crop l, t, r, b as fractions, width m)
POSTER_ART = {
    "Mars":        ("Mars.jpg",        0.066, 0.050, 0.934, 0.920, 0.60),
    "Kepler16b":   ("Kepler16b.png",   0.092, 0.060, 0.912, 0.893, 0.60),
    "Yellowstone": ("Yellowstone.jpg", 0.030, 0.032, 0.972, 0.968, 0.60),
    "LooseLips":   ("LooseLips.jpg",   0.020, 0.015, 0.985, 0.985, 0.56),
    "WeCanDoIt":   ("WeCanDoIt.jpg",   0.000, 0.000, 1.000, 1.000, 0.56),
    "Kitten":      ("Kitten.jpg",      0.000, 0.000, 1.000, 1.000, 0.62),
}

M = {}


def build_materials():
    for name, spec in MATS.items():
        (r, g, b), metal, rough = spec[:3]
        m = bpy.data.materials.new("M_BreakRoom_" + name)
        m.use_nodes = True
        bsdf = m.node_tree.nodes["Principled BSDF"]
        bsdf.inputs["Base Color"].default_value = (r, g, b, 1)
        bsdf.inputs["Metallic"].default_value = metal
        bsdf.inputs["Roughness"].default_value = rough
        if len(spec) > 3 and spec[3]:
            bsdf.inputs["Emission Color"].default_value = (r, g, b, 1)
            bsdf.inputs["Emission Strength"].default_value = spec[3] * 0.4
        if len(spec) > 4:
            bsdf.inputs["Alpha"].default_value = spec[4]
        m.diffuse_color = (r, g, b, 1)
        M[name] = m
    with open(os.path.join(OUT, "materials.json"), "w") as f:
        json.dump({n: list(s) for n, s in MATS.items()}, f, indent=1)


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


def b2(mat, x0, x1, y0, y1, z0, z1, bevel=0.0):
    """Box from extents."""
    return box(mat, ((x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2),
               (x1 - x0, y1 - y0, z1 - z0), bevel=bevel)


def text(mat, s, size, loc, rot=(90, 0, 0), depth=0.001, align="CENTER", res=2):
    cu = bpy.data.curves.new("txt", "FONT")
    cu.body, cu.size, cu.align_x, cu.align_y, cu.extrude = s, size, align, "CENTER", depth
    cu.resolution_u = res
    ob = bpy.data.objects.new("txt", cu)
    bpy.context.scene.collection.objects.link(ob)
    bpy.ops.object.select_all(action="DESELECT")
    bpy.context.view_layer.objects.active = ob
    ob.select_set(True)
    bpy.ops.object.convert(target="MESH")
    ob = bpy.context.view_layer.objects.active
    ob.data.transform(xform(loc, rot))
    ob.data.materials.clear()
    ob.data.materials.append(M[mat])
    return ob


def tube(mat, pts, r, seg=10):
    """Round tube through a list of points."""
    bm = bmesh.new()
    pts = [Vector(p) for p in pts]
    up, rings = Vector((0.31, 0.52, 0.79)), []
    for i, p in enumerate(pts):
        d = (pts[min(i + 1, len(pts) - 1)] - pts[max(i - 1, 0)]).normalized()
        u = d.cross(up).normalized()
        v = d.cross(u).normalized()
        rings.append([bm.verts.new(p + u * r * math.cos(2 * math.pi * k / seg)
                                   + v * r * math.sin(2 * math.pi * k / seg)) for k in range(seg)])
    for a, b in zip(rings, rings[1:]):
        for k in range(seg):
            bm.faces.new((a[k], a[(k + 1) % seg], b[(k + 1) % seg], b[k]))
    bm.faces.new(rings[0])
    bm.faces.new(rings[-1])
    return link("tube", bm, mat)


def slab(mat, w, d, r, z0, z1, seg=8):
    """Rounded-corner horizontal slab."""
    bm = bmesh.new()
    pts = []
    for cx, cy, a0 in ((w/2-r, d/2-r, 0), (-w/2+r, d/2-r, 90), (-w/2+r, -d/2+r, 180), (w/2-r, -d/2+r, 270)):
        for i in range(seg + 1):
            a = math.radians(a0 + 90 * i / seg)
            pts.append((cx + r * math.cos(a), cy + r * math.sin(a)))
    lo = [bm.verts.new((x, y, z0)) for x, y in pts]
    hi = [bm.verts.new((x, y, z1)) for x, y in pts]
    bm.faces.new(list(reversed(lo)))
    bm.faces.new(hi)
    n = len(pts)
    for i in range(n):
        j = (i + 1) % n
        bm.faces.new((lo[i], lo[j], hi[j], hi[i]))
    return link("slab", bm, mat)


def finish(name, parts, hulls, keep_uv=False):
    """Join, UVs, smoothing, UCX boxes. hulls = [(x0, x1, y0, y1, z0, z1)]."""
    bpy.ops.object.select_all(action="DESELECT")
    for ob in parts:
        ob.select_set(True)
        if ob.data.uv_layers:
            continue
        uv = ob.data.uv_layers.new(name="UVMap")
        me = ob.data
        for poly in me.polygons:
            n = poly.normal
            ax = max(range(3), key=lambda i: abs(n[i]))
            for li in poly.loop_indices:
                c = me.vertices[me.loops[li].vertex_index].co
                uv.data[li].uv = ((c.y, c.z) if ax == 0 else (c.x, c.z) if ax == 1 else (c.x, c.y))
    bpy.context.view_layer.objects.active = parts[0]
    bpy.ops.object.join()
    ob = bpy.context.view_layer.objects.active
    ob.name = ob.data.name = name
    bpy.ops.object.shade_smooth_by_angle(angle=math.radians(35))
    cols = []
    for i, h in enumerate(hulls):
        c = box("Black", ((h[0]+h[1])/2, (h[2]+h[3])/2, (h[4]+h[5])/2), (h[1]-h[0], h[3]-h[2], h[5]-h[4]))
        c.data.materials.clear()
        c.name = c.data.name = f"UCX_{name}_{i:02d}"
        c.display_type = "WIRE"
        c.hide_render = True
        cols.append(c)
    return ob, cols


# --------------------------------------------------------------------------- props

def vending_machine():
    W, D, H = 0.96, 0.80, 1.83
    x0, x1, yf, yb = -W/2, W/2, -D/2, D/2
    xs = 0.20                      # divider between window and control column
    p = [
        b2("VendBlue", x0, x0+.05, yf, yb, .08, H),            # left side
        b2("VendBlue", xs, x1, yf, yb, .08, H),                # control column
        b2("VendBlue", x0+.05, xs, yb-.04, yb, .08, H),        # back
        b2("VendBlue", x0+.05, xs, yf, yb-.04, .08, .46),      # bottom (below window)
        b2("VendBlue", x0+.05, xs, yf, yb-.04, 1.60, H),       # head
        b2("VendInside", x0+.05, xs, yb-.30, yb-.28, .46, 1.60),
        b2("Glow", x0+.052, x0+.064, yf+.05, yf+.07, .50, 1.58),   # light strips
        b2("Glow", xs-.014, xs-.002, yf+.05, yf+.07, .50, 1.58),
        b2("Glow", x0+.09, xs-.04, yf+.06, yf+.10, 1.585, 1.60),
        b2("Glass", x0+.05, xs, yf+.012, yf+.016, .46, 1.60),
        b2("Black", x0+.03, xs+.02, yf-.012, yf+.01, 1.60, 1.625),  # window frame
        b2("Black", x0+.03, xs+.02, yf-.012, yf+.01, .435, .46),
        b2("Black", x0+.03, x0+.05, yf-.012, yf+.01, .46, 1.60),
        b2("Black", xs, xs+.02, yf-.012, yf+.01, .46, 1.60),
        b2("Sign", x0+.06, x1-.06, yf-.010, yf+.01, 1.655, 1.795, .004),
        text("White", "SNACKS & DRINKS", .085, (0, yf-.012, 1.722)),
        b2("Black", x0+.10, xs-.05, yf-.008, yf+.01, .20, .36),     # delivery flap
        b2("Grey", x0+.12, xs-.07, yf-.014, yf, .215, .345, .004),
        text("White", "PUSH", .04, (x0+.365, yf-.016, .28)),
        b2("Black", x0+.02, x1-.02, yf+.04, yb-.02, .0, .08),       # plinth
    ]
    cx = (xs + x1) / 2 + .01
    p += [b2("Black", cx-.09, cx+.09, yf-.006, yf+.01, 1.00, 1.50, .003),
          b2("LCD", cx-.07, cx+.07, yf-.009, yf, 1.41, 1.47),
          b2("Steel", cx-.07, cx+.07, yf-.012, yf, 1.03, 1.09, .003),    # card reader
          b2("Black", cx-.05, cx+.05, yf-.014, yf, 1.058, 1.064),
          b2("Steel", cx+.02, cx+.06, yf-.012, yf, .86, .94, .003),      # coin slot
          b2("Black", cx+.037, cx+.043, yf-.014, yf, .88, .92),
          b2("Steel", cx-.07, cx-.005, yf-.010, yf, .86, .94, .003),     # note slot
          b2("Black", cx-.06, cx-.015, yf-.012, yf, .897, .903),
          b2("Black", cx-.06, cx+.06, yf-.006, yf, .62, .72)]            # coin return
    for i, k in enumerate("A1B2C3D4E5F6"):
        kx, kz = cx - .05 + .05 * (i % 3), 1.36 - .065 * (i // 3)
        p += [b2("Grey", kx-.019, kx+.019, yf-.012, yf, kz-.022, kz+.022, .002),
              text("White", k, .024, (kx, yf-.0125, kz))]
    # shelves and stock
    cols_ = ["Red", "Orange", "Green", "Purple", "Yellow", "Blue", "Teal"]
    for s in range(5):
        z = .50 + s * .22
        p += [b2("Steel", x0+.05, xs, yf+.10, yb-.30, z-.012, z),
              b2("Black", x0+.05, xs, yf+.092, yf+.10, z-.022, z+.012)]
        n = 6 if s < 2 else 5
        for c in range(n):
            px = x0 + .05 + (xs - x0 - .05) * (c + .5) / n
            p.append(b2("NoteYellow", px-.016, px+.016, yf+.089, yf+.093, z-.018, z+.008))
            if random.random() < .09:
                continue          # sold out slot
            col = cols_[(s * 3 + c) % len(cols_)]
            for row in range(2):
                y = yf + .15 + row * .11
                if s == 0:        # bottles
                    p += [lathe(col, [(0, 0), (.029, 0), (.031, .01), (.031, .115), (.012, .155), (.012, .17)],
                                12, xform((px, y, z))), cyl("White", .014, .016, 10, xform((px, y, z+.165)))]
                elif s == 1:      # cans
                    p += [cyl(col, .031, .112, 14, xform((px, y, z))),
                          cyl("Steel", .031, .008, 14, xform((px, y, z+.112)), r2=.025)]
                else:             # snack bags / bars
                    h = .16 if s == 4 else .145
                    bm = bmesh.new()
                    bmesh.ops.create_cube(bm, size=1.0)
                    for v in bm.verts:
                        v.co = Vector((v.co.x*.085, v.co.y*(.045 if v.co.z < 0 else .006), (v.co.z+.5)*h))
                    p += [link("bag", bm, col, xform((px, y, z), (-4, 0, random.uniform(-5, 5)))),
                          b2("White", px-.03, px+.03, y-.0225, y-.015, z+.05, z+.085)]
    return p, [(x0, x1, yf, yb, 0, H)]


def fridge():
    W, D, H, zs = .72, .70, 1.78, 1.22
    f = -D/2
    p = [b2("White", -W/2, W/2, f+.07, D/2, .06, H, .008),
         b2("Grey", -W/2+.01, W/2-.01, f+.055, f+.075, .07, H-.01),          # seal
         b2("White", -W/2, W/2, f, f+.058, .07, zs-.006, .012),              # fridge door
         b2("White", -W/2, W/2, f, f+.058, zs+.006, H, .012),                # freezer door
         b2("Black", -W/2+.03, W/2-.03, f+.08, D/2-.02, 0, .06)]
    for z0, z1 in ((.74, 1.17), (1.27, 1.55)):
        x = -W/2 + .055
        p += [tube("Steel", [(x, f-.045, z0), (x, f-.045, z1)], .011)]
        p += [tube("Steel", [(x, f-.045, z), (x, f+.01, z)], .009) for z in (z0+.03, z1-.03)]
    p += [b2("NoteYellow", -.02, .14, f-.003, f, 1.36, 1.50),
          text("Black", "LABEL\nYOUR\nFOOD", .032, (.06, f-.004, 1.428)),
          cyl("Red", .012, .01, 14, xform((.06, f-.002, 1.49), (90, 0, 0))),
          b2("Paper", .02, .23, f-.003, f, .80, 1.08),
          text("Black", "CLEANING\nROTA", .030, (.125, f-.004, 1.02)),
          cyl("Blue", .012, .01, 14, xform((.125, f-.002, 1.07), (90, 0, 0)))]
    p += [b2("Grey", .05, .20, f-.004, f-.003, z, z+.004) for z in (.94, .91, .88, .85)]
    p += [cyl(c, .014, .008, 14, xform((x, f, z), (90, 0, 0)))
          for c, x, z in (("Green", -.12, 1.05), ("Orange", .27, 1.12), ("Purple", .22, 1.60))]
    return p, [(-W/2, W/2, f, D/2, 0, H)]


def table():
    L, W, H = 1.60, .80, .745
    p = [slab("Black", L, W, .07, H-.030, H-.006), slab("Wood", L-.004, W-.004, .068, H-.006, H)]
    for s in (-1, 1):
        x = s * .50
        p += [b2("SteelDark", x-.035, x+.035, -.035, .035, .03, H-.03, .006),
              b2("SteelDark", x-.035, x+.035, -.32, .32, 0, .035, .008),
              b2("SteelDark", x-.03, x+.03, -.28, .28, H-.06, H-.03)]
    p.append(b2("SteelDark", -.5, .5, -.02, .02, .30, .34))
    return p, [(-L/2, L/2, -W/2, W/2, H-.03, H)] + [(s*.5-.04, s*.5+.04, -.32, .32, 0, H-.03) for s in (-1, 1)]


def chair():
    """Moulded shell chair. Faces -Y."""
    n, m, t = 12, 10, .012
    prof = [(-.21, .435), (-.18, .452), (-.08, .448), (.04, .442), (.12, .445), (.165, .468),
            (.188, .52), (.205, .62), (.222, .72), (.235, .80), (.240, .825)]
    bm = bmesh.new()
    grid = []
    for i, (y, z) in enumerate(prof):
        back = i >= 6
        hw = .205 if not back else .205 - .010 * (i - 5)
        if i in (0, len(prof) - 1):
            hw -= .03
        row = []
        for j in range(m + 1):
            u = 2 * j / m - 1
            c = u * u * .028
            row.append((u * hw, y - (c if back else 0), z + (0 if back else c)))
        grid.append(row)
    top = [[bm.verts.new(q) for q in r] for r in grid]
    off = [[bm.verts.new((q[0], q[1] + (t if i >= 6 else t*.5 if i >= 5 else 0), q[2] - (0 if i >= 6 else t)))
            for q in r] for i, r in enumerate(grid)]
    R = len(prof)
    for i in range(R-1):
        for j in range(m):
            bm.faces.new((top[i][j], top[i][j+1], top[i+1][j+1], top[i+1][j]))
            bm.faces.new((off[i][j], off[i+1][j], off[i+1][j+1], off[i][j+1]))
    for i in range(R-1):
        for j in (0, m):
            bm.faces.new((top[i][j], top[i+1][j], off[i+1][j], off[i][j]))
    for j in range(m):
        for i in (0, R-1):
            bm.faces.new((top[i][j], off[i][j], off[i][j+1], top[i][j+1]))
    p = [link("shell", bm, "Teal")]
    for sx in (-1, 1):
        p += [tube("Steel", [(sx*.215, -.21, .004), (sx*.165, -.155, .438)], .011),
              tube("Steel", [(sx*.215, .225, .004), (sx*.165, .13, .436)], .011),
              tube("Steel", [(sx*.165, -.165, .433), (sx*.165, .135, .433)], .011)]
        p += [cyl("Black", .014, .012, 10, xform((sx*.215, y, 0))) for y in (-.21, .225)]
    p += [tube("Steel", [(-.165, y, .430), (.165, y, .430)], .009) for y in (-.12, .11)]
    return p, [(-.22, .22, -.22, .24, 0, .455), (-.20, .20, .17, .25, .455, .825)]


def _fronts(p, x0, x1, yf, z0, z1, n, drawer=0.0, handle_top=True, mat="Cabinet"):
    w = (x1 - x0) / n
    for i in range(n):
        a, b = x0 + i*w + .003, x0 + (i+1)*w - .003
        top = z1
        if drawer:
            p.append(b2(mat, a, b, yf, yf+.02, z1-drawer, z1-.004, .002))
            p.append(b2("SteelDark", (a+b)/2-.07, (a+b)/2+.07, yf-.022, yf-.012, z1-drawer/2-.006, z1-drawer/2+.006))
            p += [b2("SteelDark", (a+b)/2+s*.06-.005, (a+b)/2+s*.06+.005, yf-.014, yf, z1-drawer/2-.005, z1-drawer/2+.005) for s in (-1, 1)]
            top = z1 - drawer - .006
        p.append(b2(mat, a, b, yf, yf+.02, z0, top-.004, .002))
        hx = b - .04 if i % 2 == 0 else a + .04
        za, zb = (top-.20, top-.06) if handle_top else (z0+.06, z0+.20)
        p.append(b2("SteelDark", hx-.006, hx+.006, yf-.022, yf-.012, za, zb))
        p += [b2("SteelDark", hx-.005, hx+.005, yf-.014, yf, z, z+.01) for z in (za+.01, zb-.02)]


def counter(length, blind, n, sink_x=None):
    """Base cabinet run; footprint depth 0.62, worktop at 0.90. The last
    `blind` metres at the right end are a blind corner without doors."""
    D, H = .62, .90
    x0, x1, yf, yb = -length/2, length/2, -D/2, D/2
    p = [b2("Cabinet", x0, x1, yf+.04, yb, .10, .70 if sink_x is not None else H-.035),
         b2("Black", x0+.005, x1-.005, yf+.09, yb, 0, .10)]
    if sink_x is not None:
        p += [b2("Cabinet", x0, sink_x-.30, yf+.04, yb, .70, H-.035),
              b2("Cabinet", sink_x+.30, x1, yf+.04, yb, .70, H-.035),
              b2("Cabinet", sink_x-.30, sink_x+.30, yf+.04, yf+.06, .70, H-.035)]
    _fronts(p, x0, x1 - blind, yf+.02, .115, H-.04, n, drawer=.15)
    T0, T1 = H-.035, H
    if sink_x is None:
        p.append(b2("Countertop", x0, x1, yf, yb, T0, T1, .004))
    else:
        a, b, c, d = sink_x-.26, sink_x+.26, yf+.10, yb-.14
        p += [b2("Countertop", x0, a, yf, yb, T0, T1), b2("Countertop", b, x1, yf, yb, T0, T1),
              b2("Countertop", a, b, yf, c, T0, T1), b2("Countertop", a, b, d, yb, T0, T1)]
        zb = H - .19
        p += [b2("Steel", a, b, c, d, zb, zb+.006),
              b2("Steel", a, a+.006, c, d, zb, H), b2("Steel", b-.006, b, c, d, zb, H),
              b2("Steel", a, b, c, c+.006, zb, H), b2("Steel", a, b, d-.006, d, zb, H)]
        rim = .022
        p += [b2("Steel", a-rim, b+rim, c-rim, c, H, H+.004), b2("Steel", a-rim, b+rim, d, d+rim, H, H+.004),
              b2("Steel", a-rim, a, c, d, H, H+.004), b2("Steel", b, b+rim, c, d, H, H+.004),
              cyl("SteelDark", .035, .004, 20, xform((sink_x, (c+d)/2, zb+.006)))]
        fy = d + .065
        arc = [(sink_x, fy, H), (sink_x, fy, H+.20)]
        for i in range(1, 11):
            t = math.pi * i / 10
            arc.append((sink_x, fy - .09 + .09*math.cos(t), H+.20+.09*math.sin(t)))
        arc.append((sink_x, fy-.18, H+.15))
        p += [tube("Steel", arc, .012, 12), cyl("Steel", .026, .03, 18, xform((sink_x, fy, H))),
              tube("Steel", [(sink_x+.02, fy, H+.06), (sink_x+.09, fy-.01, H+.085)], .007),
              # soap bottle and sponge
              cyl("Green", .028, .13, 16, xform((sink_x-.17, fy, H))),
              cyl("White", .010, .04, 10, xform((sink_x-.17, fy, H+.13))),
              b2("White", sink_x-.18, sink_x-.16, fy-.045, fy+.01, H+.165, H+.178),
              b2("Yellow", sink_x+.13, sink_x+.22, fy-.03, fy+.03, H, H+.022, .004),
              b2("Green", sink_x+.13, sink_x+.22, fy-.03, fy+.03, H+.022, H+.030)]
    p.append(b2("Countertop", x0, x1, yb-.015, yb, H, H+.10))
    return p, [(x0, x1, yf, yb, 0, H)]


def wall_cabinet(length, n, blind=0.0):
    """Pivot: bottom centre of the BACK face (y=0). blind = corner on the right."""
    D, H = .33, .70
    x0, x1 = -length/2, length/2
    p = [b2("Cabinet", x0, x1, -D+.02, 0, 0, H)]
    _fronts(p, x0, x1 - blind, -D, .004, H, n, handle_top=False)
    return p, [(x0, x1, -D, 0, 0, H)]


def microwave():
    W, D, H = .50, .36, .29
    f = -D/2
    p = [b2("Black", -W/2, W/2, f+.015, D/2, .012, H, .006),
         b2("Grey", -W/2, .11, f, f+.016, .015, H-.003, .004),
         b2("PotGlass", -W/2+.035, .065, f-.002, f+.004, .055, H-.045),
         b2("Grey", .115, W/2, f, f+.016, .015, H-.003, .004),
         b2("LCD", .135, W/2-.02, f-.002, f+.002, H-.07, H-.035),
         tube("Steel", [(.09, f-.03, .05), (.09, f-.03, H-.04)], .007)]
    p += [tube("Steel", [(.09, f-.03, z), (.09, f, z)], .006) for z in (.065, H-.055)]
    for i in range(12):
        p.append(b2("Black", .135+.033*(i % 3), .159+.033*(i % 3), f-.002, f+.002, .16-.033*(i//3), .18-.033*(i//3)))
    p += [cyl("Black", .012, .013, 10, xform((sx*.2, sy*.13, 0))) for sx in (-1, 1) for sy in (-1, 1)]
    return p, [(-W/2, W/2, f, D/2, 0, H)]


def coffee_maker():
    p = [b2("Black", -.10, .10, -.14, .14, 0, .035, .006), b2("Black", -.10, .10, .04, .14, .03, .34, .006),
         b2("Black", -.10, .10, -.13, .14, .25, .36, .010), b2("Steel", -.101, .101, -.132, .05, .27, .30),
         cyl("SteelDark", .068, .006, 24, xform((0, -.05, .035))),
         b2("LCD", -.03, .03, -.1335, -.13, .315, .34),
         lathe("PotGlass", [(0, 0), (.060, 0), (.070, .02), (.070, .09), (.050, .13), (.050, .15)], 24, xform((0, -.05, .041))),
         cyl("Black", .052, .016, 24, xform((0, -.05, .191))),
         tube("Black", [(0, -.10, .18), (0, -.16, .17), (0, -.165, .10), (0, -.12, .08)], .010)]
    return p, [(-.10, .10, -.17, .14, 0, .36)]


def trash_bin():
    p = [lathe("Grey", [(0, 0), (.15, 0), (.155, .01), (.18, .60), (.17, .60), (.145, .02)], 28),
         lathe("SteelDark", [(.184, .58), (.186, .615), (.17, .63), (.10, .66), (.10, .655), (.165, .615)], 28),
         cyl("Black", .10, .004, 24, xform((0, 0, .60)))]
    return p, [(-.16, .16, -.16, .16, 0, .66)]


def poster(key):
    """Framed poster. Pivot: centre of the BACK face (y=0)."""
    src, l, t, r, b, w = POSTER_ART[key]
    aspect = ART[key]
    h = w * aspect
    fr, d = .022, .018
    p = [b2("Black", -w/2-fr, w/2+fr, -.006, 0, -h/2-fr, h/2+fr),
         b2("Black", -w/2-fr, -w/2, -d, -.006, -h/2-fr, h/2+fr), b2("Black", w/2, w/2+fr, -d, -.006, -h/2-fr, h/2+fr),
         b2("Black", -w/2, w/2, -d, -.006, h/2, h/2+fr), b2("Black", -w/2, w/2, -d, -.006, -h/2-fr, -h/2)]
    me = bpy.data.meshes.new("art")
    me.from_pydata([(-w/2, -.009, -h/2), (w/2, -.009, -h/2), (w/2, -.009, h/2), (-w/2, -.009, h/2)], [], [(0, 1, 2, 3)])
    uv = me.uv_layers.new(name="UVMap")
    for i, q in enumerate(((0, 0), (1, 0), (1, 1), (0, 1))):
        uv.data[i].uv = q
    me.materials.append(M["Poster_" + key])
    ob = bpy.data.objects.new("art", me)
    bpy.context.scene.collection.objects.link(ob)
    return p + [ob], [(-w/2-fr, w/2+fr, -d, 0, -h/2-fr, h/2+fr)]


ART = {}


def build_posters():
    """Crop the sources to 1024x1024 textures (the mesh carries the aspect)."""
    import numpy as np
    kit = kitten_poster()
    for key, (src, l, t, r, b, w) in POSTER_ART.items():
        img = bpy.data.images.load(kit if key == "Kitten" else os.path.join(POSTERS, "source", src))
        W, H = img.size
        px = np.empty(W * H * 4, dtype=np.float32)
        img.pixels.foreach_get(px)
        px = px.reshape(H, W, 4)
        c = px[int(H*(1-b)):int(H*(1-t)), int(W*l):int(W*r)]
        c = np.ascontiguousarray(c)
        ART[key] = c.shape[0] / c.shape[1]
        out = bpy.data.images.new("T_Poster_" + key, c.shape[1], c.shape[0])
        out.pixels.foreach_set(c.ravel())
        out.scale(1024, 1024)
        out.filepath_raw = os.path.join(POSTERS, f"T_Poster_{key}.png")
        out.file_format = "PNG"
        out.save()
        tex = bpy.data.images.load(out.filepath_raw)
        m = bpy.data.materials.new("M_BreakRoom_Poster_" + key)
        m.use_nodes = True
        n = m.node_tree.nodes.new("ShaderNodeTexImage")
        n.image = tex
        bs = m.node_tree.nodes["Principled BSDF"]
        bs.inputs["Roughness"].default_value = .55
        m.node_tree.links.new(n.outputs["Color"], bs.inputs["Base Color"])
        M["Poster_" + key] = m


def kitten_poster():
    """Office motivational poster composed around the CC0 kitten photo."""
    path = os.path.join(POSTERS, "source", "Kitten_composed.png")
    scn = bpy.context.scene
    made = []

    def emis(name, color=None, image=None):
        m = bpy.data.materials.new(name)
        m.use_nodes = True
        nt = m.node_tree
        nt.nodes.clear()
        e, o = nt.nodes.new("ShaderNodeEmission"), nt.nodes.new("ShaderNodeOutputMaterial")
        nt.links.new(e.outputs[0], o.inputs[0])
        if image:
            t = nt.nodes.new("ShaderNodeTexImage")
            t.image = image
            nt.links.new(t.outputs[0], e.inputs[0])
        else:
            e.inputs[0].default_value = (*color, 1)
        return m

    def quad(x0, x1, y0, y1, z, mat):
        me = bpy.data.meshes.new("q")
        me.from_pydata([(x0, y0, z), (x1, y0, z), (x1, y1, z), (x0, y1, z)], [], [(0, 1, 2, 3)])
        uv = me.uv_layers.new()
        for i, q in enumerate(((0, 0), (1, 0), (1, 1), (0, 1))):
            uv.data[i].uv = q
        me.materials.append(mat)
        o = bpy.data.objects.new("q", me)
        scn.collection.objects.link(o)
        made.append(o)

    img = bpy.data.images.load(os.path.join(POSTERS, "source", "Kitten.jpg"))
    white = emis("w", (.9, .9, .86))
    quad(-5, 5, -7, 7, 0, emis("k", (.004, .004, .005)))
    quad(-4.27, 4.27, -2.82, 6.07, .01, white)
    quad(-4.2, 4.2, -2.75, 6.0, .02, emis("i", image=img))
    for s, size, y, mat in (("PERSEVERANCE", .92, -4.1, white),
                            ("Somebody has to be on call.", .46, -5.35, emis("g", (.45, .45, .43)))):
        cu = bpy.data.curves.new("t", "FONT")
        cu.body, cu.size, cu.align_x, cu.align_y = s, size, "CENTER", "CENTER"
        cu.materials.append(mat)
        o = bpy.data.objects.new("t", cu)
        o.location = (0, y, .03)
        scn.collection.objects.link(o)
        made.append(o)
    cam = bpy.data.objects.new("c", bpy.data.cameras.new("c"))
    cam.data.type, cam.data.ortho_scale = "ORTHO", 14
    cam.location = (0, 0, 10)
    scn.collection.objects.link(cam)
    made.append(cam)
    scn.camera = cam
    scn.view_settings.view_transform = "Standard"
    scn.render.resolution_x, scn.render.resolution_y = 1000, 1400
    scn.render.filepath = path
    bpy.ops.render.render(write_still=True)
    for o in made:
        bpy.data.objects.remove(o)
    return path


def sign(label):
    """Small wall plaque. Pivot: centre of the BACK face (y=0)."""
    w, h = .62, .17
    p = [b2("Steel", -w/2, w/2, -.010, 0, -h/2, h/2, .003),
         b2("VendBlue", -w/2+.008, w/2-.008, -.013, -.008, -h/2+.008, h/2-.008),
         b2("Teal", -w/2+.008, w/2-.008, -.0135, -.010, -h/2+.008, -h/2+.026),
         text("White", label, .076, (0, -.0135, .010), res=6)]
    return p, [(-w/2, w/2, -.014, 0, -h/2, h/2)]


PROPS = [
    ("Sign_ServerRoom", lambda: sign("SERVER ROOM")),
    ("Sign_BreakRoom", lambda: sign("BREAK ROOM")),
    ("VendingMachine", vending_machine),
    ("Fridge", fridge),
    ("Table", table),
    ("Chair", chair),
    ("CounterSink_276", lambda: counter(2.76, .62, 4, sink_x=-.28)),
    ("Counter_134", lambda: counter(1.34, 0, 3)),
    ("WallCabinet_276", lambda: wall_cabinet(2.76, 5, blind=.33)),
    ("WallCabinet_163", lambda: wall_cabinet(1.63, 3)),
    ("Microwave", microwave),
    ("CoffeeMaker", coffee_maker),
    ("TrashBin", trash_bin),
] + [("Poster_" + k, (lambda k=k: poster(k))) for k in POSTER_ART]


# --------------------------------------------------------------------------- output

def export_fbx(path, objects):
    bpy.ops.object.select_all(action="DESELECT")
    for o in objects:
        o.select_set(True)
    bpy.context.view_layer.objects.active = objects[0]
    bpy.ops.export_scene.fbx(filepath=path, use_selection=True, object_types={"MESH"},
                             mesh_smooth_type="FACE", apply_unit_scale=True,
                             add_leaf_bones=False, bake_anim=False)


def preview():
    scn = bpy.context.scene
    for eng in ("BLENDER_EEVEE_NEXT", "BLENDER_EEVEE"):
        try:
            scn.render.engine = eng
            break
        except TypeError:
            continue
    scn.render.resolution_x, scn.render.resolution_y = 2000, 1100
    scn.view_settings.view_transform = "Standard"
    world = bpy.data.worlds.new("World")
    world.use_nodes = True
    world.node_tree.nodes["Background"].inputs["Color"].default_value = (.5, .52, .55, 1)
    world.node_tree.nodes["Background"].inputs["Strength"].default_value = .5
    scn.world = world
    f = bpy.data.meshes.new("Floor")
    f.from_pydata([(-9, -6, 0), (9, -6, 0), (9, 5, 0), (-9, 5, 0)], [], [(0, 1, 2, 3)])
    scn.collection.objects.link(bpy.data.objects.new("Floor", f))
    for loc, e in (((3, -5, 5), 500), ((-4, -4, 4), 250)):
        ld = bpy.data.lights.new("L", "AREA")
        ld.energy, ld.size = e, 3
        o = bpy.data.objects.new("L", ld)
        o.location = loc
        o.rotation_euler = (Vector((0, 0, .8)) - Vector(loc)).to_track_quat("-Z", "Y").to_euler()
        scn.collection.objects.link(o)
    cam = bpy.data.objects.new("Cam", bpy.data.cameras.new("Cam"))
    cam.data.lens = 32
    scn.collection.objects.link(cam)
    scn.camera = cam
    cam.location = (0, -7.2, 2.6)
    cam.rotation_euler = (Vector((0, .4, 1.05)) - cam.location).to_track_quat("-Z", "Y").to_euler()
    scn.render.filepath = os.path.join(OUT, "preview.png")
    bpy.ops.render.render(write_still=True)


def main():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    build_materials()
    build_posters()
    where = {"VendingMachine": (-3.2, .2, 0), "Fridge": (-2.1, .2, 0), "CounterSink_276": (-.2, .25, 0),
             "Counter_134": (2.1, .25, 0), "WallCabinet_276": (-.2, .56, 1.5), "WallCabinet_163": (2.2, .56, 1.5),
             "Microwave": (-1.0, .25, .9), "CoffeeMaker": (2.3, .25, .9), "TrashBin": (3.2, .2, 0),
             "Sign_ServerRoom": (-3.3, .2, 2.15), "Sign_BreakRoom": (-3.3, .2, 2.4), "Table": (-1.3, -2.2, 0), "Chair": (.4, -2.3, 0)}
    k = 0
    for name, fn in PROPS:
        sm = "SM_BreakRoom_" + name
        parts, hulls = fn()
        ob, cols = finish(sm, parts, hulls)
        export_fbx(os.path.join(OUT, sm + ".fbx"), [ob] + cols)
        tris = sum(len(q.vertices) - 2 for q in ob.data.polygons)
        d = ob.dimensions
        print(f"[{sm}] tris {tris} dims cm {d.x*100:.0f} x {d.y*100:.0f} x {d.z*100:.0f}")
        loc = where.get(name)
        if loc is None:
            loc = (-2.6 + k * 1.05, 1.5, 2.75)
            k += 1
        for o in [ob] + cols:
            o.location = loc
    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(OUT, "BreakRoom.blend"))
    preview()


main()
