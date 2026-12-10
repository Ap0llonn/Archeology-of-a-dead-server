"""Office storage set: two low storage cabinets (credenzas) for the office wall
behind the desks, a multifunction printer and the paper clutter on top.

Run headless from the repo root:
    /Applications/Blender.app/Contents/MacOS/Blender --background --factory-startup \
        --python SourceArt/Models/OfficeStorage/generate.py

Outputs (next to this script):
    cabinets.json                 where each cabinet's doors and drawers go, read by import_ue.py
    SM_OfficeStorage_<Name>.fbx   mesh + UCX collision
    materials.json                palette, read by import_ue.py
    OfficeStorage.blend, preview.png

Conventions (same as BreakRoom/generate.py, whose helpers are copied here):
Blender metres (UE imports as cm), front faces -Y, pivot at the bottom centre
of the footprint. Materials are named M_OfficeStorage_*.
"""

import json
import math
import os
import random

import bmesh
import bpy
from mathutils import Euler, Matrix, Vector

OUT = os.path.dirname(os.path.abspath(__file__))
random.seed(23)

#  name: (linear base colour, metallic, roughness[, emissive strength[, opacity]])
MATS = {
    "Laminate":     ((0.42, 0.43, 0.42), 0.0, 0.55),    # light grey cabinet body
    "Front":        ((0.30, 0.31, 0.31), 0.0, 0.45),    # slightly darker doors
    "Oak":          ((0.36, 0.22, 0.12), 0.0, 0.45),    # top, like the desks
    "Handle":       ((0.03, 0.03, 0.035), 0.3, 0.35),
    "Steel":        ((0.55, 0.56, 0.58), 1.0, 0.32),
    "Plinth":       ((0.03, 0.03, 0.03), 0.0, 0.60),
    "PrinterBody":  ((0.62, 0.63, 0.62), 0.0, 0.42),
    "PrinterDark":  ((0.05, 0.05, 0.055), 0.0, 0.45),
    "Glass":        ((0.02, 0.025, 0.03), 0.0, 0.05),
    "Screen":       ((0.12, 0.45, 0.80), 0.0, 0.30, 1.2),
    "LedGreen":     ((0.10, 0.85, 0.25), 0.0, 0.30, 2.0),
    "LedOrange":    ((0.95, 0.45, 0.05), 0.0, 0.30, 2.0),
    "Paper":        ((0.80, 0.80, 0.77), 0.0, 0.85),
    "PaperOld":     ((0.70, 0.66, 0.55), 0.0, 0.85),
    "ReamWrap":     ((0.78, 0.78, 0.76), 0.0, 0.60),
    "ReamBand":     ((0.06, 0.20, 0.55), 0.0, 0.50),
    "ReamBandRed":  ((0.50, 0.05, 0.04), 0.0, 0.50),
    "Cardboard":    ((0.42, 0.27, 0.13), 0.0, 0.80),
    "Tray":         ((0.025, 0.025, 0.028), 0.0, 0.40),
    "Ink":          ((0.02, 0.02, 0.02), 0.0, 0.60),
    "BinderBlue":   ((0.04, 0.10, 0.32), 0.0, 0.45),
    "BinderRed":    ((0.40, 0.04, 0.03), 0.0, 0.45),
    "BinderBlack":  ((0.025, 0.025, 0.03), 0.0, 0.45),
    "BinderGreen":  ((0.06, 0.22, 0.09), 0.0, 0.45),
    "Label":        ((0.85, 0.84, 0.78), 0.0, 0.80),
    "Red":          ((0.45, 0.04, 0.03), 0.0, 0.40),
}

M = {}


def build_materials():
    for name, spec in MATS.items():
        (r, g, b), metal, rough = spec[:3]
        m = bpy.data.materials.new("M_OfficeStorage_" + name)
        m.use_nodes = True
        bsdf = m.node_tree.nodes["Principled BSDF"]
        bsdf.inputs["Base Color"].default_value = (r, g, b, 1)
        bsdf.inputs["Metallic"].default_value = metal
        bsdf.inputs["Roughness"].default_value = rough
        if len(spec) > 3 and spec[3]:
            bsdf.inputs["Emission Color"].default_value = (r, g, b, 1)
            bsdf.inputs["Emission Strength"].default_value = spec[3] * 0.4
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
        c = box("Plinth", ((h[0]+h[1])/2, (h[2]+h[3])/2, (h[4]+h[5])/2), (h[1]-h[0], h[3]-h[2], h[5]-h[4]))
        c.data.materials.clear()
        c.name = c.data.name = f"UCX_{name}_{i:02d}"
        c.display_type = "WIRE"
        c.hide_render = True
        cols.append(c)
    return ob, cols


# --------------------------------------------------------------------------- props

def handle_bar(x, z, w, yf, vertical=False):
    """Flat bar pull on a front at y=yf."""
    if vertical:
        return [b2("Handle", x - .006, x + .006, yf - .022, yf - .016, z - w/2, z + w/2, .002),
                b2("Handle", x - .005, x + .005, yf - .018, yf, z - w/2 + .006, z - w/2 + .016),
                b2("Handle", x - .005, x + .005, yf - .018, yf, z + w/2 - .016, z + w/2 - .006)]
    return [b2("Handle", x - w/2, x + w/2, yf - .022, yf - .016, z - .006, z + .006, .002),
            b2("Handle", x - w/2 + .006, x - w/2 + .016, yf - .018, yf, z - .005, z + .005),
            b2("Handle", x + w/2 - .016, x + w/2 - .006, yf - .018, yf, z - .005, z + .005)]


W, D, H = 1.83, 0.52, 0.825                # credenza, metres
X0, X1, YF, YB = -W/2, W/2, -D/2, D/2
TOP0, PLINTH = H - .025, .08
FY = YF + .02                              # plane of the cabinet's front edge; doors and drawers lie on it
ZB, ZT = PLINTH + .003, TOP0 - .023        # bottom and top of the fronts
GAP = .003
SHELF = .43                                # top of the shelf behind the doors


def spans(sections):
    """Splits the cabinet's inner width between its sections: [(kind, left, right)]."""
    total = sum(s for _, s in sections)
    inner0, inner1 = X0 + .018, X1 - .018
    out, x = [], inner0
    for kind, share in sections:
        w = (inner1 - inner0) * share / total
        out.append((kind, x, x + w))
        x += w
    return out


def credenza_body(sections):
    """Low storage cabinet, 183 x 52 x 82.5 cm, oak top, without its doors and drawers.
    sections: list of (kind, width share) with kind 'doors' (pair), 'files' (2 drawers), 'drawers' (4 small drawers)."""
    p = [b2("Oak", X0, X1, YF - .005, YB, TOP0, H, .004)]               # top, 5 mm front overhang
    hulls = [(X0, X1, YF, YB, TOP0, H)]

    def panel(*e, mat="Laminate", hull=True):
        p.append(b2(mat, *e))
        if hull:
            hulls.append(e)
    panel(X0, X0 + .018, FY, YB, PLINTH - .01, TOP0)                    # sides
    panel(X1 - .018, X1, FY, YB, PLINTH - .01, TOP0)
    panel(X0 + .018, X1 - .018, YB - .012, YB, PLINTH, TOP0)            # back
    panel(X0, X1, FY, FY + .015, TOP0 - .02, TOP0, hull=False)          # rail
    panel(X0 + .02, X1 - .02, YF + .05, YB - .02, 0, PLINTH - .018, mat="Plinth")
    panel(X0 + .018, X1 - .018, FY, YB - .012, PLINTH - .018, PLINTH)   # floor
    for i, (kind, a, b) in enumerate(spans(sections)):
        if i:                                                           # divider
            panel(a - .009, a + .009, FY + .005, YB - .012, PLINTH, TOP0)
        if kind == "doors":
            panel(a + .009, b - .009, FY + .02, YB - .012, SHELF - .018, SHELF)
    return p, hulls


def credenza_door(width, side):
    """A door of a pair, origin on its hinge: the front bottom outer edge. side 'L' hangs on the left, 'R' on the right."""
    s = 1 if side == "L" else -1
    h = ZT - ZB
    e = sorted((0, s * width))
    p = [b2("Front", e[0], e[1], 0, .018, 0, h, .002)]
    p += handle_bar(s * (width - .035), h - .14, .12, 0, vertical=True)
    if side == "R":       # the pair's small lock
        p.append(cyl("Steel", .008, .006, 12, xform((s * (width - .02), 0, h - .045), (90, 0, 0))))
    return p, [(e[0], e[1], 0, .018, 0, h)]


def credenza_drawer(width, height, files=False, lock=False):
    """A drawer, origin at the bottom centre of its front face. 'files' adds a label holder."""
    x = width / 2
    p = [b2("Front", -x, x, 0, .018, 0, height, .002)]
    p += handle_bar(0, height - min(.05, height * .25), min(.16, width * .45), 0)
    if files:
        p.append(b2("Steel", -.045, .045, -.003, 0, height - .115, height - .085))
        p.append(b2("Label", -.04, .04, -.0035, -.002, height - .112, height - .088))
    if lock:
        p.append(cyl("Steel", .008, .006, 12, xform((0, 0, height - .019), (90, 0, 0))))
    hulls = [(-x, x, 0, .018, 0, height)]
    ix, depth, wall = x - .018, .455, height * .72
    for e in ((-ix, ix, .018, depth, .012, .02), (-ix, -ix + .01, .018, depth, .012, wall),      # floor, sides, back
              (ix - .01, ix, .018, depth, .012, wall), (-ix, ix, depth - .01, depth, .012, wall)):
        p.append(b2("Laminate", *e))
        hulls.append(e)
    return p, hulls


# Cabinets of the office. Doors and drawers are exported apart, so the game can open them.
CABINETS = {
    "Doors": [("doors", 1), ("doors", 1)],
    "Files": [("files", 1), ("doors", 1.25), ("drawers", .8)],
}


def cabinet_parts(name):
    """The doors and drawers of a cabinet: [(component, prop, builder, origin, kind)]. Written to cabinets.json for
    import_ue.py; origins are in metres, in Blender's axes."""
    out = []
    dy = FY - .018                        # front face of the doors and drawers
    doors = 0
    for kind, a, b in spans(CABINETS[name]):
        if kind == "doors":
            width = (b - a) / 2 - GAP * 1.5
            for side, hinge in (("L", a + GAP), ("R", b - GAP)):
                doors += 1
                out.append((f"Door_{doors}", f"Cabinet{name}_Door{side}", lambda w=width, s=side: credenza_door(w, s),
                            (hinge, dy, ZB), "door" + side))
            continue
        n = 2 if kind == "files" else 4
        dh = (ZT - ZB) / n
        for k in range(n):
            lock = k == n - 1
            prop = f"Cabinet{name}_{'FileDrawer' if kind == 'files' else 'SmallDrawer'}{'_Lock' if lock else ''}"
            # drawers count from the top
            out.append((f"{'FileDrawer' if kind == 'files' else 'SmallDrawer'}_{n - k}", prop,
                        lambda w=b - a - 2 * GAP, h=dh - 2 * GAP, f=kind == "files", l=lock: credenza_drawer(w, h, f, l),
                        ((a + b) / 2, dy, ZB + k * dh + GAP), "drawer"))
    return out


def cabinet_props():
    props, layout = [], {}
    for name, sections in CABINETS.items():
        props.append(("Credenza_" + name, lambda s=sections: credenza_body(s)))
        layout[name] = []
        for component, prop, build, origin, kind in cabinet_parts(name):
            if prop not in [q for q, _ in props]:
                props.append((prop, build))
            layout[name].append({"component": component, "mesh": "SM_OfficeStorage_" + prop, "kind": kind,
                                 "location": [round(v * 100, 3) for v in (origin[0], -origin[1], origin[2])]})   # UE cm
    with open(os.path.join(OUT, "cabinets.json"), "w") as f:
        json.dump(layout, f, indent=1)
    return props


# --------------------------------------------------------------------------- things to find in the drawers
# They lie flat, pivot at the bottom centre, what is written on them facing up with its top toward +Y.

def item_sheet():
    """A few stapled sheets, 15 x 20 cm."""
    p = [box("Paper", (random.uniform(-.001, .001), random.uniform(-.001, .001), .0005 + i * .001), (.15, .20, .0008),
             xform(rot=(0, 0, random.uniform(-1, 1)))) for i in range(3)]
    p.append(b2("Steel", -.068, -.056, .088, .0895, .0028, .0034))
    return p, [(-.075, .075, -.10, .10, 0, .004)]


def item_old_sheet():
    """One yellowed sheet."""
    return [b2("PaperOld", -.075, .075, -.10, .10, 0, .001)], [(-.075, .075, -.10, .10, 0, .004)]


def item_slip():
    """A till receipt, 8 x 16 cm."""
    return [b2("Paper", -.04, .04, -.08, .08, 0, .001)], [(-.04, .04, -.08, .08, 0, .004)]


def item_photo():
    """An instant photo: white frame, dim party picture."""
    p = [b2("Label", -.055, .055, -.065, .065, 0, .002),
         b2("PrinterDark", -.047, .047, -.028, .057, .002, .0023),
         b2("Cardboard", -.047, .047, -.028, .004, .0023, .0025)]
    for x, mat in ((-.026, "BinderBlue"), (0, "BinderRed"), (.026, "BinderGreen")):      # three people, two party hats
        p.append(b2(mat, x - .010, x + .010, -.020, .014, .0025, .0027))
        p.append(cyl("ReamWrap" if x else "Cardboard", .007, .0003, 12, xform((x, .023, .0024))))
    return p, [(-.055, .055, -.065, .065, 0, .004)]


def item_envelope():
    """A thick sealed envelope with too much tape."""
    p = [b2("PaperOld", -.10, .10, -.065, .065, 0, .012, .003)]
    for x in (-.085, .085):
        p.append(box("Cardboard", (x, 0, .0122), (.012, .131, .0008)))
    p.append(b2("Cardboard", -.101, .101, .050, .060, .0118, .0126))
    return p, [(-.10, .10, -.065, .065, 0, .013)]


def item_card():
    """A folded greeting card with a coloured border."""
    return [b2("ReamBand", -.08, .08, -.11, .11, 0, .003),
            b2("Label", -.074, .074, -.104, .104, .003, .0035)], [(-.08, .08, -.11, .11, 0, .004)]


def item_pin_box():
    """A little velvet box with a printed label on its lid."""
    return [b2("BinderBlue", -.045, .045, -.045, .045, 0, .03, .003),
            b2("PrinterDark", -.0455, .0455, -.0455, .0455, .017, .018),
            b2("Label", -.037, .037, -.037, .037, .03, .0305)], [(-.045, .045, -.045, .045, 0, .031)]


def item_patch():
    """A round embroidered patch."""
    return [cyl("ReamBandRed", .05, .003, 40), cyl("Label", .044, .0034, 40)], [(-.05, .05, -.05, .05, 0, .004)]


def item_candy():
    """A bag of candy with a label taped on."""
    p = [b2("ReamBandRed", -.06, .06, -.075, .075, 0, .025, .011),
         b2("ReamBandRed", -.06, .06, -.09, -.07, .011, .013), b2("ReamBandRed", -.06, .06, .07, .09, .011, .013),
         b2("Label", -.042, .042, -.042, .042, .025, .0256)]
    return p, [(-.06, .06, -.09, .09, 0, .026)]


def item_binder():
    """An old lever arch binder lying on its back, 25 x 29 cm."""
    p = [b2("BinderBlack", -.125, .125, -.145, .145, 0, .004), b2("BinderBlack", -.125, .125, -.145, .145, .046, .05, .001),
         b2("BinderBlack", -.125, -.121, -.145, .145, 0, .05), b2("PaperOld", -.118, .115, -.14, .14, .004, .028),
         b2("PaperOld", -.08, .08, -.085, .085, .05, .0505)]
    return p, [(-.125, .125, -.145, .145, 0, .051)]


def item_clipboard():
    """A clipboard, 22 x 30 cm."""
    return [b2("Cardboard", -.11, .11, -.15, .15, 0, .004), b2("Paper", -.10, .10, -.14, .125, .004, .006),
            b2("Steel", -.045, .045, .118, .146, .004, .014, .003)], [(-.11, .11, -.15, .15, 0, .008)]


def item_lights_box():
    """A taped cardboard box with a warning on the lid."""
    p = [b2("Cardboard", -.15, .15, -.11, .11, 0, .12, .003), b2("PaperOld", -.0255, .0255, -.1105, .1105, .02, .1205),
         b2("Label", -.085, .085, -.085, .085, .1205, .1212)]
    return p, [(-.15, .15, -.11, .11, 0, .121)]


def printer():
    """Office multifunction laser printer, about 50 x 45 x 47 cm."""
    W, D = .50, .45
    x0, x1, yf, yb = -W/2, W/2, -D/2, D/2
    p = [b2("PrinterBody", x0, x1, yf + .01, yb, .015, .14, .008),          # paper tray base
         b2("PrinterDark", x0 + .02, x1 - .02, yb - .30, yb - .02, 0, .015),   # feet block
         b2("PrinterBody", x0, x1, yf + .01, yb, .14, .26, .008),          # second tray
         b2("PrinterBody", x0, x1, yf + .04, yb, .26, .33, .008),          # engine
         b2("PrinterBody", x0 + .005, x1 - .005, yf + .03, yb, .38, .44, .008),   # scanner unit
         b2("PrinterDark", x0 + .03, x1 - .03, yf + .06, yb - .02, .33, .38),  # output bay (dark recess)
         b2("PrinterBody", x1 - .06, x1, yf + .04, yb, .33, .38, .004),     # right column
         b2("PrinterBody", x0, x0 + .03, yf + .04, yb, .33, .38, .004),     # left column
         b2("Paper", x0 + .07, x1 - .09, yf + .12, yb - .04, .332, .338),   # printed sheets
         b2("Paper", x0 + .075, x1 - .095, yf + .13, yb - .05, .338, .341),
         # scanner lid + document feeder
         b2("PrinterBody", x0 + .01, x1 - .01, yf + .05, yb - .005, .44, .455, .006),
         b2("PrinterDark", x0 + .04, x1 - .12, yf + .10, yb - .04, .455, .475, .006),
         b2("PrinterBody", x0 + .05, x1 - .13, yf + .12, yb - .06, .475, .48),
         ]
    # tray fronts: handle slots
    for z0, z1 in ((.015, .14), (.14, .26)):
        p.append(b2("PrinterDark", -.08, .08, yf + .006, yf + .012, (z0 + z1)/2 - .012, (z0 + z1)/2 + .004))
        p.append(b2("PrinterDark", x0 + .005, x1 - .005, yf + .006, yf + .011, z1 - .002, z1 + .002))
        # paper level gauge
        p.append(b2("PrinterDark", x1 - .06, x1 - .03, yf + .006, yf + .012, z0 + .03, z0 + .05))
    # front door seam
    p.append(b2("PrinterDark", x0 + .005, x1 - .005, yf + .036, yf + .042, .325, .33))
    # control panel, tilted toward the user on the front right
    panel = [b2("PrinterDark", -.11, .11, -.035, .035, -.012, .012, .006),
             b2("Screen", -.09, -.005, -.031, .021, .012, .0135),
             b2("PrinterBody", .015, .095, -.03, .03, .012, .014)]
    for i in range(3):
        for j in range(3):
            panel.append(b2("PrinterDark", .022 + i * .026, .04 + i * .026, -.025 + j * .02, -.012 + j * .02, .014, .018))
    panel.append(cyl("LedGreen", .004, .003, 8, xform((-.10, .024, .012))))
    panel.append(cyl("LedOrange", .004, .003, 8, xform((-.10, .010, .012))))
    tilt = xform((x1 - .16, yf + .01, .405), (25, 0, 0))
    for o in panel:
        o.data.transform(tilt)
    p += panel
    # front logo plate + manual feed slot
    p.append(b2("PrinterDark", x0 + .03, x0 + .13, yf + .036, yf + .04, .29, .305))
    p.append(text("PrinterBody", "MFP 4200", .012, (x0 + .08, yf + .0355, .297), res=4))
    p.append(b2("PrinterDark", x0 + .03, x1 - .03, yb - .003, yb, .05, .12))   # back vents
    return p, [(x0, x1, yf, yb, 0, .48)]


def ream(x, y, z, yaw, band="ReamBand"):
    """One 500-sheet ream: 21.6 x 28 x 5 cm."""
    m = xform((x, y, z), (0, 0, yaw))
    o = [box("ReamWrap", (0, 0, .025), (.216, .28, .05), m, .002),
         box(band, (0, 0, .025), (.2175, .07, .0505), m)]
    return o


def ream_stack():
    """Five reams, not quite aligned, top one opened with loose paper on it."""
    p = []
    z = 0
    for i in range(4):
        p += ream(random.uniform(-.008, .008), random.uniform(-.008, .008), z,
                  random.uniform(-4, 4), "ReamBandRed" if i == 2 else "ReamBand")
        z += .05
    # opened ream: just the stack of sheets with torn wrap at the bottom
    p.append(box("ReamWrap", (0, 0, z + .008), (.217, .281, .016), xform(rot=(0, 0, 3))))
    p.append(box("Paper", (0, 0, z + .03), (.212, .276, .028), xform(rot=(0, 0, 3))))
    p.append(box("Paper", (.01, -.01, z + .0445), (.212, .276, .001), xform(rot=(0, 0, 11))))
    return p, [(-.13, .13, -.16, .16, 0, z + .045)]


def paper_box():
    """Closed case of copy paper (10 reams), 45 x 30 x 26 cm, lid slightly lifted."""
    W, D, H = .45, .30, .255
    p = [b2("Cardboard", -W/2, W/2, -D/2, D/2, 0, H - .03, .003),
         b2("Cardboard", -W/2 - .004, W/2 + .004, -D/2 - .004, D/2 + .004, H - .05, H, .003),
         b2("ReamBand", -W/2 - .005, W/2 + .005, -.05, .05, H - .0499, H + .0005),
         b2("Label", -.12, .12, -D/2 - .006, -D/2 - .004, .06, .15),
         text("Ink", "COPY PAPER", .028, (0, -D/2 - .0065, .125), res=4),
         text("Ink", "A4  80 g/m2  5 x 500", .016, (0, -D/2 - .0065, .085), res=4),
         # hand holes
         b2("PrinterDark", -W/2 - .0005, -W/2 + .002, -.05, .05, .15, .18),
         b2("PrinterDark", W/2 - .002, W/2 + .0005, -.05, .05, .15, .18)]
    return p, [(-W/2, W/2, -D/2, D/2, 0, H)]


def letter_tray():
    """Three stacked black letter trays with paperwork, 26 x 35 x 22 cm."""
    W, D = .26, .35
    p = []
    for k in range(3):
        z = k * .07
        p += [b2("Tray", -W/2, W/2, -D/2, D/2, z, z + .006),
              b2("Tray", -W/2, -W/2 + .005, -D/2 + .03, D/2, z, z + .055),
              b2("Tray", W/2 - .005, W/2, -D/2 + .03, D/2, z, z + .055),
              b2("Tray", -W/2, W/2, D/2 - .005, D/2, z, z + .055),
              b2("Tray", -W/2, W/2, -D/2, -D/2 + .005, z, z + .025)]
        n = (6, 2, 9)[k]
        for i in range(n):
            mat = "PaperOld" if (i + k) % 4 == 0 else "Paper"
            p.append(box(mat, (random.uniform(-.008, .008), random.uniform(-.005, .02), z + .007 + i * .0012),
                         (.21, .297, .001), xform(rot=(0, 0, random.uniform(-4, 4)))))
    for x in (-W/2 + .003, W/2 - .003):            # risers
        for y in (-D/2 + .04, D/2 - .02):
            p.append(b2("Tray", x - .003, x + .003, y - .006, y + .006, 0, .2))
    return p, [(-W/2, W/2, -D/2, D/2, 0, .21)]


def binder(mat, w, h, d, label=True):
    """Lever arch binder standing on its spine edge, spine facing -Y."""
    p = [b2(mat, -w/2, w/2, -d/2, d/2, 0, h, .003),
         b2("Paper", -w/2 + .006, w/2 - .006, -d/2 + .004, d/2 + .002, .01, h - .01)]
    if label:
        p.append(b2("Label", -w/2 + .01, w/2 - .01, -d/2 - .0015, -d/2, h * .45, h * .8))
        p.append(cyl("Steel", .009, .002, 12, xform((0, -d/2, h * .22), (90, 0, 0))))   # finger hole ring
    return p


def binders():
    """A row of six binders leaning on a steel bookend, 26 cm tall (lying low on purpose,
    they sit under the night city painting)."""
    p = []
    x = -.18
    mats = ["BinderBlue", "BinderBlue", "BinderBlack", "BinderRed", "BinderGreen", "BinderBlack"]
    for i, mat in enumerate(mats):
        w = .055 if i != 3 else .08
        parts = binder(mat, w, .26, .28)
        lean = 0 if i < 5 else -14
        m = xform((x + w/2, 0, 0), (0, lean, random.uniform(-2, 2)))
        for o in parts:
            o.data.transform(m)
        p += parts
        x += w + .002
    # bookends
    p += [b2("Steel", -.185, -.183, -.1, .1, 0, .16), b2("Steel", -.24, -.183, -.1, .1, 0, .002)]
    return p, [(-.19, x + .05, -.14, .14, 0, .26)]


def toner_box():
    """Spare toner cartridge in its box, 40 x 15 x 14 cm, lying down."""
    p = [b2("Label", -.2, .2, -.075, .075, 0, .14, .002),
         b2("ReamBand", -.2005, .2005, -.0755, .0755, .1, .14),
         b2("PrinterDark", -.19, -.04, -.0758, -.0754, .02, .08),
         text("Ink", "TONER  BLACK", .024, (.07, -.0765, .05), res=4)]
    return p, [(-.2, .2, -.075, .075, 0, .14)]


def paper_pile():
    """Loose printed sheets fanned out, with a stapler on top."""
    p = []
    for i in range(14):
        mat = "PaperOld" if i % 5 == 0 else "Paper"
        p.append(box(mat, (random.uniform(-.03, .03), random.uniform(-.03, .03), .0005 + i * .0011),
                     (.21, .297, .001), xform(rot=(0, 0, random.uniform(-18, 18)))))
    # stapler
    s = [b2("PrinterDark", -.02, .02, -.09, .09, .016, .018),
         b2("PrinterDark", -.018, .018, -.085, .085, .018, .045, .006),
         b2("Red", -.016, .016, -.083, .07, .045, .06, .006),
         b2("Steel", -.008, .008, -.09, -.08, .02, .045)]
    m = xform((.05, .02, .0155), (0, 0, 35))
    for o in s:
        o.data.transform(m)
    return p + s, [(-.15, .15, -.17, .17, 0, .08)]


PROPS = [
    ("Printer", printer),
    ("ReamStack", ream_stack),
    ("PaperBox", paper_box),
    ("LetterTray", letter_tray),
    ("Binders", binders),
    ("TonerBox", toner_box),
    ("PaperPile", paper_pile),
] + cabinet_props() + [
    ("Item_Sheet", item_sheet),
    ("Item_OldSheet", item_old_sheet),
    ("Item_Slip", item_slip),
    ("Item_Photo", item_photo),
    ("Item_Envelope", item_envelope),
    ("Item_Card", item_card),
    ("Item_PinBox", item_pin_box),
    ("Item_Patch", item_patch),
    ("Item_Candy", item_candy),
    ("Item_Binder", item_binder),
    ("Item_Clipboard", item_clipboard),
    ("Item_LightsBox", item_lights_box),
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
    # preview layout: both cabinets side by side, dressed as in the level; the rest in front
    where = {"Credenza_Files": (-1.0, 0, 0), "Credenza_Doors": (1.0, 0, 0),
             "Printer": (-1.2, .02, .825), "ReamStack": (-.75, 0, .825), "TonerBox": (-1.65, -.05, .825),
             "PaperBox": (-.65, .05, 0), "LetterTray": (.35, .03, .825), "Binders": (1.55, .05, .825),
             "PaperPile": (.85, -.03, .825)}
    cabinets = json.load(open(os.path.join(OUT, "cabinets.json")))
    loose = -2.0
    for name, fn in PROPS:
        sm = "SM_OfficeStorage_" + name
        parts, hulls = fn()
        ob, cols = finish(sm, parts, hulls)
        export_fbx(os.path.join(OUT, sm + ".fbx"), [ob] + cols)
        tris = sum(len(q.vertices) - 2 for q in ob.data.polygons)
        d = ob.dimensions
        print(f"[{sm}] tris {tris} dims cm {d.x*100:.0f} x {d.y*100:.0f} x {d.z*100:.0f}")
        if name not in where and name.startswith("Item_"):
            where[name] = (loose, -1.0, 0)
            loose += .36
        for o in [ob] + cols:
            o.location = where.get(name, (0, 0, -5))
        # a copy of each door and drawer on its cabinet, opened
        for cabinet, parts_ in cabinets.items():
            for i, part in enumerate(q for q in parts_ if q["mesh"] == sm):
                c = ob.copy()
                scn = bpy.context.scene.collection
                scn.objects.link(c)
                x, y, z = [v / 100 for v in part["location"]]
                home = where["Credenza_" + cabinet]
                c.location = (home[0] + x, home[1] - y, z)
                if part["kind"] == "drawer":
                    c.location.y -= .2
                else:
                    c.rotation_euler.z = math.radians(-70 if part["kind"] == "doorL" else 70)
    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(OUT, "OfficeStorage.blend"))
    preview()


main()
