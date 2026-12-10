"""CatSensor cat feeding station for Archeology of a Dead Server.

Run headless from the repo root:
    /Applications/Blender.app/Contents/MacOS/Blender --background --factory-startup \
        --python SourceArt/Models/CatFeeder/generate.py

Outputs (next to this script):
    SM_CatFeeder.blend   editable scene
    SM_CatFeeder.fbx     feeder + UCX collision, pivot at floor centre
    materials.json       colours for import_ue.py
    preview.png

Conventions: Blender metres (UE imports as cm). 28 cm wide (X), 46 cm deep
(Y, front with the steps at -Y), 25.5 cm tall. White body, two side walls
whose sloped top edge carries a bamboo trim, two brushed-steel step plates,
a tower with a bamboo top and a steel bowl, a blue ring LED and "CatSensor"
on the tower front, and a round steel panel with an engraved sitting cat on
each side. Material slots are M_CatFeeder_*.
"""

import json
import math
import os

import bmesh
import bpy
from mathutils import Vector

OUT = os.path.dirname(os.path.abspath(__file__))

W, L = 0.28, 0.46          # width (X), depth (Y)
T = 0.022                  # side wall thickness
TOWER_D = 0.27             # tower front, measured from the front
TOWER_H = 0.24             # white tower / wall top
TOP_T = 0.015              # bamboo top thickness
STEP1_H, STEP2_H = 0.03, 0.105
STEP2_D = 0.16             # upper step front
TRIM = 0.007               # bamboo trim thickness
BOWL_D = 0.385             # bowl centre, from the front
BOWL_R = 0.068             # hole radius in the top

# name: [linear colour, metallic, roughness, emissive strength]
MATS = {
    "White":   [(0.80, 0.80, 0.78), 0.0, 0.35, 0],
    "Bamboo":  [(0.56, 0.31, 0.12), 0.0, 0.5, 0],
    "Steel":   [(0.72, 0.72, 0.73), 0.6, 0.42, 0],
    "Engrave": [(0.10, 0.10, 0.10), 0.6, 0.55, 0],
    "Text":    [(0.02, 0.02, 0.025), 0.0, 0.5, 0],
    "LED":     [(0.10, 0.35, 1.00), 0.0, 0.3, 8],
    "Rubber":  [(0.02, 0.02, 0.02), 0.0, 0.8, 0],
}


def y_of(d):
    """Depth from the front -> Blender Y (front faces -Y)."""
    return d - L / 2


def build_materials():
    out = {}
    for name, (c, metal, rough, emit) in MATS.items():
        m = bpy.data.materials.new("M_CatFeeder_" + name)
        m.use_nodes = True
        bsdf = m.node_tree.nodes["Principled BSDF"]
        bsdf.inputs["Base Color"].default_value = (*c, 1)
        bsdf.inputs["Metallic"].default_value = metal
        bsdf.inputs["Roughness"].default_value = rough
        if emit:
            bsdf.inputs["Emission Color"].default_value = (*c, 1)
            bsdf.inputs["Emission Strength"].default_value = 1.5  # UE uses emit (bloom)
        m.diffuse_color = (*c, 1)
        out[name] = m
    with open(os.path.join(OUT, "materials.json"), "w") as f:
        json.dump({k: [list(v[0]), v[1], v[2], v[3]] for k, v in MATS.items()}, f, indent=1)
    return out


# ---------------------------------------------------------------- helpers
def link(name, bm, mat, smooth_angle=None):
    if smooth_angle is not None:
        for f in bm.faces:
            f.smooth = True
        for e in bm.edges:
            if len(e.link_faces) == 2 and e.calc_face_angle(0) > math.radians(smooth_angle):
                e.smooth = False
    me = bpy.data.meshes.new(name)
    bm.to_mesh(me)
    bm.free()
    me.materials.append(mat)
    ob = bpy.data.objects.new(name, me)
    bpy.context.scene.collection.objects.link(ob)
    return ob


def arc(cx, cy, r, a0, a1, seg=8):
    return [(cx + r * math.cos(math.radians(a0 + (a1 - a0) * i / seg)),
             cy + r * math.sin(math.radians(a0 + (a1 - a0) * i / seg))) for i in range(seg + 1)]


def bezier(p0, p1, p2, seg=10):
    out = []
    for i in range(seg + 1):
        t = i / seg
        out.append(tuple((1 - t) ** 2 * p0[k] + 2 * (1 - t) * t * p1[k] + t * t * p2[k] for k in range(2)))
    return out


def dedupe(pts, eps=1e-6):
    out = []
    for p in pts:
        if not out or (abs(out[-1][0] - p[0]) > eps or abs(out[-1][1] - p[1]) > eps):
            out.append(p)
    if abs(out[0][0] - out[-1][0]) < eps and abs(out[0][1] - out[-1][1]) < eps:
        out.pop()
    return out


def side_prism(profile, x0, x1):
    """Extrude a (depth, z) profile between x0 and x1."""
    profile = dedupe(profile)
    bm = bmesh.new()
    a = [bm.verts.new((x0, y_of(d), z)) for d, z in profile]
    b = [bm.verts.new((x1, y_of(d), z)) for d, z in profile]
    n = len(profile)
    fa = bm.faces.new(a)
    fb = bm.faces.new(b[::-1])
    for i in range(n):
        j = (i + 1) % n
        bm.faces.new((a[i], a[j], b[j], b[i]))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
    bmesh.ops.triangulate(bm, faces=[fa, fb])
    return bm


def plan_prism(pts, z0, z1):
    """Extrude an (x, y) outline between z0 and z1."""
    bm = bmesh.new()
    a = [bm.verts.new((x, y, z0)) for x, y in pts]
    b = [bm.verts.new((x, y, z1)) for x, y in pts]
    bm.faces.new(a[::-1])
    bm.faces.new(b)
    n = len(pts)
    for i in range(n):
        j = (i + 1) % n
        bm.faces.new((a[i], a[j], b[j], b[i]))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
    return bm


def rounded_rect(x0, x1, y0, y1, r, seg=6):
    pts = []
    for (ox, oy), start in (((x0 + r, y0 + r), 180), ((x1 - r, y0 + r), 270),
                            ((x1 - r, y1 - r), 0), ((x0 + r, y1 - r), 90)):
        pts += arc(ox, oy, r, start, start + 90, seg)
    return pts


def cylinder(center, axis, radius, length, seg=24):
    """Disc / cylinder; axis is 'x', 'y' or 'z' and the shape grows along +axis."""
    bm = bmesh.new()
    bmesh.ops.create_cone(bm, cap_ends=True, segments=seg, radius1=radius, radius2=radius, depth=length)
    bmesh.ops.translate(bm, verts=bm.verts, vec=(0, 0, length / 2))
    if axis == "x":
        bmesh.ops.rotate(bm, verts=bm.verts, cent=(0, 0, 0), matrix=__import__("mathutils").Matrix.Rotation(math.pi / 2, 3, "Y"))
    elif axis == "-x":
        bmesh.ops.rotate(bm, verts=bm.verts, cent=(0, 0, 0), matrix=__import__("mathutils").Matrix.Rotation(-math.pi / 2, 3, "Y"))
    elif axis == "-y":
        bmesh.ops.rotate(bm, verts=bm.verts, cent=(0, 0, 0), matrix=__import__("mathutils").Matrix.Rotation(math.pi / 2, 3, "X"))
    bmesh.ops.translate(bm, verts=bm.verts, vec=center)
    return bm


# ---------------------------------------------------------------- parts
def wall_profile():
    """Side wall outline (depth from front, z); top edge first, front to back."""
    top = [(0.0, 0.0), (0.0, 0.018)]
    top += arc(0.012, 0.018, 0.012, 180, 90, 6)                       # front lip
    top += bezier((0.012, 0.03), (0.072, 0.03), (0.10, 0.0574), 10)   # concave sweep
    top += bezier((0.272, 0.2238), (0.290, 0.2410), (0.31, TOWER_H), 6)  # ease into the top
    back = [(L - 0.006, TOWER_H)] + arc(L - 0.006, TOWER_H - 0.006, 0.006, 90, 0, 4)[1:] + [(L, 0.0)]
    return top, back


def walls(m):
    top, back = wall_profile()
    obs = []
    for side in (-1, 1):
        x0, x1 = (-W / 2, -W / 2 + T) if side < 0 else (W / 2 - T, W / 2)
        obs.append(link(f"Wall{side}", side_prism(top + back, x0, x1), m["White"], 35))
        # bamboo trim: a band laid over the front lip and the slope
        pts = dedupe(top)
        outer = []
        for i, p in enumerate(pts):
            a, b = pts[max(i - 1, 0)], pts[min(i + 1, len(pts) - 1)]
            t = Vector((b[0] - a[0], b[1] - a[1])).normalized()
            n = Vector((-t.y, t.x))
            outer.append((p[0] + n.x * TRIM, p[1] + n.y * TRIM))
        bm = bmesh.new()
        xa, xb = x0 - 0.0012, x1 + 0.0012
        ring = []
        for (d, z), (od, oz) in zip(pts, outer):
            ring.append([bm.verts.new((xa, y_of(d), z)), bm.verts.new((xa, y_of(od), oz)),
                         bm.verts.new((xb, y_of(od), oz)), bm.verts.new((xb, y_of(d), z))])
        for r0, r1 in zip(ring, ring[1:]):
            for k in range(4):
                bm.faces.new((r0[k], r0[(k + 1) % 4], r1[(k + 1) % 4], r1[k]))
        bm.faces.new(ring[0][::-1])
        bm.faces.new(ring[-1])
        bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
        obs.append(link(f"Trim{side}", bm, m["Bamboo"], 35))
        # bamboo strip along the bottom of the outer face
        xo = -W / 2 if side < 0 else W / 2
        xs = (xo - 0.002, xo + 0.0005) if side < 0 else (xo - 0.0005, xo + 0.002)
        bm = bmesh.new()
        bmesh.ops.create_cube(bm, size=1)
        bmesh.ops.scale(bm, verts=bm.verts, vec=(xs[1] - xs[0], L - 0.004, 0.007))
        bmesh.ops.translate(bm, verts=bm.verts, vec=((xs[0] + xs[1]) / 2, y_of(L / 2 + 0.002), 0.0035))
        obs.append(link(f"Base{side}", bm, m["Bamboo"]))
        # round steel side panel with an engraved cat
        obs.append(link(f"Panel{side}", cylinder((xo - side * 0.0006, y_of(0.37), 0.125),
                                                 "x" if side > 0 else "-x", 0.084, 0.0016, 64),
                        m["Steel"], 30))
        obs.append(cat_engraving(m, xo + side * 0.0016, side))  # panel face is at xo + 0.001
    return obs


CAT = [(0.18, 0.00), (0.20, 0.10), (0.21, 0.35), (0.19, 0.50), (0.20, 0.62), (0.165, 0.69),
       (0.17, 0.75), (0.21, 0.82), (0.25, 0.86), (0.27, 1.00), (0.34, 0.89), (0.43, 0.97),
       (0.42, 0.84), (0.40, 0.72), (0.44, 0.56), (0.53, 0.38), (0.59, 0.20), (0.585, 0.07),
       (0.68, 0.06), (0.78, 0.09), (0.83, 0.15), (0.80, 0.16), (0.76, 0.12), (0.66, 0.025),
       (0.50, 0.0)]


def chaikin(pts, it):
    """Round the outline, keeping the ear tips sharp."""
    sharp = {(0.27, 1.00), (0.43, 0.97), (0.34, 0.89)}
    for _ in range(it):
        out = []
        n = len(pts)
        for i in range(n):
            a, b = pts[i], pts[(i + 1) % n]
            if a in sharp:
                out.append(a)
            else:
                out.append((0.75 * a[0] + 0.25 * b[0], 0.75 * a[1] + 0.25 * b[1]))
            if b not in sharp:
                out.append((0.25 * a[0] + 0.75 * b[0], 0.25 * a[1] + 0.75 * b[1]))
        pts = out
        sharp = sharp & set(pts)
    return pts


def cat_engraving(m, x, side):
    """Thin dark outline of a sitting cat on the side panel."""
    h, wline = 0.115, 0.0022
    cd, cz = 0.37, 0.125 - h / 2
    pts = [(cd + (u - 0.5) * h * side * -1, cz + v * h) for u, v in chaikin(CAT, 2)]
    n = len(pts)
    bm = bmesh.new()
    inner, outer = [], []
    for i in range(n):
        p = Vector(pts[i])
        a, b = Vector(pts[i - 1]), Vector(pts[(i + 1) % n])
        t = (b - a).normalized()
        nrm = Vector((-t.y, t.x)) * (wline / 2)
        inner.append(bm.verts.new((x, y_of(p.x - nrm.x), p.y - nrm.y)))
        outer.append(bm.verts.new((x, y_of(p.x + nrm.x), p.y + nrm.y)))
    for i in range(n):
        j = (i + 1) % n
        f = bm.faces.new((inner[i], inner[j], outer[j], outer[i]))
        f.normal_update()  # new faces have no normal yet
        if (f.normal.x > 0) != (side > 0):
            f.normal_flip()
    return link(f"Cat{side}", bm, m["Engrave"])


def body(m):
    obs = []
    xi0, xi1 = -W / 2 + T - 0.001, W / 2 - T + 0.001
    r = 0.012
    # lower platform, upper step, tower: one stepped profile between the walls
    prof = [(0.012, 0.0), (0.012, STEP1_H)]
    prof += [(STEP2_D - 0.001, STEP1_H)]
    prof += [(STEP2_D, STEP1_H)] + arc(STEP2_D + r, STEP2_H - r, r, 180, 90, 6)
    prof += [(TOWER_D - 0.0005, STEP2_H)] + arc(TOWER_D + 0.015, TOWER_H - 0.015, 0.015, 180, 90, 6)
    prof += [(L - 0.004, TOWER_H), (L - 0.004, 0.0)]
    obs.append(link("Body", side_prism(prof, xi0, xi1), m["White"], 35))
    # brushed steel plates with screws
    for d0, d1, z in ((0.035, 0.150, STEP1_H), (STEP2_D + 0.016, TOWER_D - 0.012, STEP2_H)):
        x0, x1 = -W / 2 + T + 0.016, W / 2 - T - 0.016
        obs.append(link("Plate", plan_prism(rounded_rect(x0, x1, y_of(d0), y_of(d1), 0.012), z, z + 0.0025),
                        m["Steel"], 40))
        for sx in (x0 + 0.012, x1 - 0.012):
            for sd in (d0 + 0.010, d1 - 0.010):
                obs.append(link("Screw", cylinder((sx, y_of(sd), z + 0.0025), "z", 0.0028, 0.0008, 12),
                                m["Steel"], 40))
    # bamboo top with the bowl hole
    top = link("Top", plan_prism(rounded_rect(-W / 2 + 0.001, W / 2 - 0.001, y_of(TOWER_D - 0.004),
                                              y_of(L - 0.001), 0.01), TOWER_H, TOWER_H + TOP_T),
               m["Bamboo"])
    cut = bpy.data.objects.new("Cut", bpy.data.meshes.new("Cut"))
    bm = cylinder((0, y_of(BOWL_D), TOWER_H - 0.02), "z", BOWL_R, 0.06, 64)
    bm.to_mesh(cut.data)
    bm.free()
    bpy.context.scene.collection.objects.link(cut)
    mod = top.modifiers.new("Hole", "BOOLEAN")
    mod.object, mod.operation, mod.solver = cut, "DIFFERENCE", "EXACT"
    dg = bpy.context.evaluated_depsgraph_get()
    me = bpy.data.meshes.new_from_object(top.evaluated_get(dg))
    top.modifiers.clear()
    top.data = me
    bpy.data.objects.remove(cut)
    obs.append(top)
    # steel bowl: a lathed shell with a rolled rim
    z0 = TOWER_H + TOP_T
    prof = [(0.0005, -0.058), (0.050, -0.058), (0.0665, -0.003), (0.077, 0.001), (0.078, 0.004),
            (0.0665, 0.004), (0.0485, -0.0555), (0.0005, -0.0555)]
    bm = bmesh.new()
    seg = 64
    rings = []
    for i in range(seg):
        a = 2 * math.pi * i / seg
        rings.append([bm.verts.new((r_ * math.cos(a), y_of(BOWL_D) + r_ * math.sin(a), z0 + z))
                      for r_, z in prof])
    for i in range(seg):
        r0, r1 = rings[i], rings[(i + 1) % seg]
        for k in range(len(prof)):
            kk = (k + 1) % len(prof)
            bm.faces.new((r0[k], r0[kk], r1[kk], r1[k]))
    bm.faces.new([r[0] for r in rings][::-1])
    bm.faces.new([r[-1] for r in rings])
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
    obs.append(link("Bowl", bm, m["Steel"], 40))
    # blue ring LED and the CatSensor label on the tower front
    yf = y_of(TOWER_D)
    bm = bmesh.new()
    bmesh.ops.create_circle(bm, segments=32, radius=0.0085)
    outer = bm.verts[:]
    bmesh.ops.create_circle(bm, segments=32, radius=0.0060)
    inner = bm.verts[len(outer):]
    for i in range(32):
        j = (i + 1) % 32
        bm.faces.new((outer[i], outer[j], inner[j], inner[i]))
    bmesh.ops.rotate(bm, verts=bm.verts, cent=(0, 0, 0),
                     matrix=__import__("mathutils").Matrix.Rotation(math.pi / 2, 3, "X"))
    bmesh.ops.translate(bm, verts=bm.verts, vec=(0, yf - 0.0006, 0.195))
    for f in bm.faces:
        f.normal_update()
        if f.normal.y > 0:
            f.normal_flip()
    obs.append(link("LED", bm, m["LED"]))
    cu = bpy.data.curves.new("Label", "FONT")
    cu.body = "CatSensor"
    cu.size = 0.0165
    cu.align_x, cu.align_y = "CENTER", "CENTER"
    cu.extrude = 0.0003
    cu.resolution_u = 6
    try:
        cu.font = bpy.data.fonts.load("/System/Library/Fonts/Supplemental/Arial Bold.ttf")
    except Exception:
        pass
    tob = bpy.data.objects.new("Label", cu)
    bpy.context.scene.collection.objects.link(tob)
    tob.rotation_euler = (math.pi / 2, 0, 0)
    tob.location = (0, yf - 0.0004, 0.168)
    dg = bpy.context.evaluated_depsgraph_get()
    me = bpy.data.meshes.new_from_object(tob.evaluated_get(dg))
    me.transform(tob.matrix_world)
    bpy.data.objects.remove(tob)
    me.materials.clear()
    me.materials.append(m["Text"])
    lab = bpy.data.objects.new("LabelMesh", me)
    bpy.context.scene.collection.objects.link(lab)
    obs.append(lab)
    # rubber feet
    for fx in (-W / 2 + 0.03, W / 2 - 0.03):
        for fd in (0.03, L - 0.03):
            obs.append(link("Foot", cylinder((fx, y_of(fd), -0.004), "z", 0.012, 0.004, 16), m["Rubber"]))
    return obs


def join(objs, name):
    bpy.ops.object.select_all(action="DESELECT")
    for o in objs:
        o.select_set(True)
    bpy.context.view_layer.objects.active = objs[0]
    bpy.ops.object.join()
    ob = bpy.context.view_layer.objects.active
    ob.name = ob.data.name = name
    # merge slots that share a material
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.uv.smart_project(angle_limit=math.radians(66), island_margin=0.02)
    bpy.ops.object.mode_set(mode="OBJECT")
    bpy.ops.object.material_slot_remove_unused()
    # lift so the feet rest on the floor
    for v in ob.data.vertices:
        v.co.z += 0.004
    return ob


def collision():
    """Two convex hulls: the stepped ramp and the tower."""
    obs = []
    top, back = wall_profile()
    hulls = [[(0.0, 0.0), (0.0, 0.03), (0.10, 0.06), (TOWER_D, 0.225), (TOWER_D, 0.0)],
             [(TOWER_D, 0.0), (TOWER_D, TOWER_H + TOP_T), (L, TOWER_H + TOP_T), (L, 0.0)]]
    for i, prof in enumerate(hulls):
        bm = bmesh.new()
        for d, z in prof:
            for x in (-W / 2 - 0.002, W / 2 + 0.002):
                bm.verts.new((x, y_of(d), z + 0.004 if z > 0 else 0.0))
        bmesh.ops.convex_hull(bm, input=bm.verts[:])
        me = bpy.data.meshes.new(f"UCX_SM_CatFeeder_{i:02d}")
        bm.to_mesh(me)
        bm.free()
        ob = bpy.data.objects.new(me.name, me)
        bpy.context.scene.collection.objects.link(ob)
        ob.display_type = "WIRE"
        ob.hide_render = True
        obs.append(ob)
    return obs


def export_fbx(path, objects):
    bpy.ops.object.select_all(action="DESELECT")
    for o in objects:
        o.select_set(True)
    bpy.context.view_layer.objects.active = objects[0]
    bpy.ops.export_scene.fbx(filepath=path, use_selection=True, object_types={"MESH"},
                             mesh_smooth_type="FACE", apply_unit_scale=True,
                             add_leaf_bones=False, bake_anim=False)


def preview(name, cam_loc, target, lens):
    scn = bpy.context.scene
    for eng in ("BLENDER_EEVEE_NEXT", "BLENDER_EEVEE"):
        try:
            scn.render.engine = eng
            break
        except TypeError:
            continue
    scn.render.resolution_x, scn.render.resolution_y = 1400, 1000
    scn.view_settings.view_transform = "AgX"
    if not scn.world:
        world = bpy.data.worlds.new("World")
        world.use_nodes = True
        world.node_tree.nodes["Background"].inputs["Color"].default_value = (0.32, 0.33, 0.35, 1)
        world.node_tree.nodes["Background"].inputs["Strength"].default_value = 0.9
        scn.world = world
        floor = bpy.data.meshes.new("Floor")
        floor.from_pydata([(-3, -3, 0), (3, -3, 0), (3, 3, 0), (-3, 3, 0)], [], [(0, 1, 2, 3)])
        fo = bpy.data.objects.new("Floor", floor)
        scn.collection.objects.link(fo)
        fm = bpy.data.materials.new("FloorMat")
        fm.use_nodes = True
        fm.node_tree.nodes["Principled BSDF"].inputs["Base Color"].default_value = (0.25, 0.25, 0.26, 1)
        floor.materials.append(fm)
        for lname, loc, e in (("Key", (0.8, -1.0, 1.2), 22), ("Fill", (-1.0, -0.3, 0.8), 6),
                              ("Top", (0.0, 0.0, 1.4), 10)):
            ld = bpy.data.lights.new(lname, "AREA")
            ld.energy, ld.size = e, 0.8
            o = bpy.data.objects.new(lname, ld)
            o.location = loc
            o.rotation_euler = (Vector((0, 0, 0.12)) - Vector(loc)).to_track_quat("-Z", "Y").to_euler()
            scn.collection.objects.link(o)
        cam = bpy.data.objects.new("Cam", bpy.data.cameras.new("Cam"))
        scn.collection.objects.link(cam)
        scn.camera = cam
    cam = scn.camera
    cam.data.lens = lens
    cam.location = cam_loc
    cam.rotation_euler = (Vector(target) - cam.location).to_track_quat("-Z", "Y").to_euler()
    scn.render.filepath = os.path.join(OUT, name)
    bpy.ops.render.render(write_still=True)


def main():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    m = build_materials()
    feeder = join(walls(m) + body(m), "SM_CatFeeder")
    cols = collision()
    export_fbx(os.path.join(OUT, "SM_CatFeeder.fbx"), [feeder] + cols)
    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(OUT, "SM_CatFeeder.blend"))
    tris = sum(len(p.vertices) - 2 for p in feeder.data.polygons)
    d = feeder.dimensions
    print(f"[feeder] triangles: {tris}  dims: {d.x:.3f} x {d.y:.3f} x {d.z:.3f}  "
          f"slots: {[s.material.name for s in feeder.material_slots]}")
    for c in cols:  # hide_render alone does not keep the hulls out of Eevee
        bpy.data.objects.remove(c)
    preview("preview.png", (0.55, -0.75, 0.55), (0.0, -0.02, 0.10), 45)
    preview("preview_side.png", (0.85, 0.15, 0.30), (0.0, 0.0, 0.11), 45)


main()
