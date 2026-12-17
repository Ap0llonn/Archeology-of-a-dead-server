"""Elevator landing door for Archeology of a Dead Server.

Run headless from the repo root:
    /Applications/Blender.app/Contents/MacOS/Blender --background --factory-startup \
        --python SourceArt/Models/ElevatorDoor/generate.py

Outputs (next to this script):
    SM_ElevatorDoor_Frame.fbx      casing, jamb returns, header, sill, floor indicator
    SM_ElevatorDoor_DoorLeft.fbx   left sliding panel (slides toward -X to open)
    SM_ElevatorDoor_DoorRight.fbx  right sliding panel (slides toward +X to open)
    SM_ElevatorDoor_CallPanel.fbx  wall call station with up/down buttons
    ElevatorDoor.blend, materials.json, preview*.png

Conventions: Blender metres (UE imports as cm). Every mesh shares ONE pivot:
floor level, centre of the opening, on the corridor wall face. Drop all four
at the same transform and they line up. The wall face is Y=0, the corridor is
-Y (front), the wall is WALL_T thick (+Y). Centre-opening doors, 1.07 m x
2.13 m clear opening (a common office passenger elevator), sitting just behind
the wall so they slide into the wall pocket: move each door by up to
DOOR_W along X to open fully. Material slots are M_ElevatorDoor_*.
"""

import json
import math
import os

import bmesh
import bpy
from mathutils import Matrix, Vector

OUT = os.path.dirname(os.path.abspath(__file__))

OPEN_W, OPEN_H = 1.07, 2.13   # clear opening
WALL_T = 0.20                 # corridor wall thickness the frame wraps
CASE_W = 0.10                 # casing face width
CASE_T = 0.014                # casing projection from the wall face
DOOR_T = 0.028
DOOR_Y = WALL_T + 0.012       # door front face (behind the wall)
DOOR_W = OPEN_W / 2 + 0.03    # each leaf laps 3 cm behind the jamb
DOOR_H = OPEN_H + 0.02
SILL_D = WALL_T + 0.075       # sill runs under the doors

# name: [linear colour, metallic, roughness, emissive strength]
MATS = {
    "Steel":     [(0.70, 0.70, 0.71), 1.0, 0.24, 0],   # satin stainless frame
    "DoorSteel": [(0.54, 0.55, 0.57), 1.0, 0.34, 0],   # brushed stainless doors
    "Aluminium": [(0.40, 0.40, 0.41), 1.0, 0.50, 0],   # sill
    "Dark":      [(0.015, 0.015, 0.017), 0.0, 0.6, 0],  # grooves, shadow gaps
    "Rubber":    [(0.02, 0.02, 0.02), 0.0, 0.85, 0],
    "Glass":     [(0.004, 0.004, 0.005), 0.0, 0.08, 0],  # black display glass
    "LedRed":    [(1.0, 0.06, 0.02), 0.0, 0.3, 12],
    "LedDim":    [(0.08, 0.01, 0.01), 0.0, 0.3, 0],     # unlit arrow
    "LedAmber":  [(1.0, 0.45, 0.05), 0.0, 0.3, 6],
    "Engrave":   [(0.05, 0.05, 0.05), 0.6, 0.6, 0],
}


def build_materials():
    out = {}
    for name, (c, metal, rough, emit) in MATS.items():
        m = bpy.data.materials.new("M_ElevatorDoor_" + name)
        m.use_nodes = True
        bsdf = m.node_tree.nodes["Principled BSDF"]
        bsdf.inputs["Base Color"].default_value = (*c, 1)
        bsdf.inputs["Metallic"].default_value = metal
        bsdf.inputs["Roughness"].default_value = rough
        if emit:
            bsdf.inputs["Emission Color"].default_value = (*c, 1)
            bsdf.inputs["Emission Strength"].default_value = 2.0
        m.diffuse_color = (*c, 1)
        out[name] = m
    with open(os.path.join(OUT, "materials.json"), "w") as f:
        json.dump({k: [list(v[0]), v[1], v[2], v[3]] for k, v in MATS.items()}, f, indent=1)
    return out


# ---------------------------------------------------------------- helpers
def obj(name, bm, mat):
    me = bpy.data.meshes.new(name)
    bm.to_mesh(me)
    bm.free()
    me.materials.append(mat)
    ob = bpy.data.objects.new(name, me)
    bpy.context.scene.collection.objects.link(ob)
    return ob


def box(name, mat, x0, x1, y0, y1, z0, z1, bevel=0.0015):
    bm = bmesh.new()
    bmesh.ops.create_cube(bm, size=1.0)
    bmesh.ops.scale(bm, vec=(x1 - x0, y1 - y0, z1 - z0), verts=bm.verts)
    bmesh.ops.translate(bm, vec=((x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2), verts=bm.verts)
    if bevel:
        bmesh.ops.bevel(bm, geom=bm.edges[:], offset=bevel, segments=1, affect="EDGES", profile=0.5)
    return obj(name, bm, mat)


def cyl_y(name, mat, x, z, r, y0, y1, seg=24, bevel=0.0):
    """Cylinder along Y (faces the corridor), from y0 (front) to y1."""
    bm = bmesh.new()
    bmesh.ops.create_cone(bm, cap_ends=True, segments=seg, radius1=r, radius2=r, depth=y1 - y0)
    bmesh.ops.rotate(bm, verts=bm.verts, cent=(0, 0, 0), matrix=Matrix.Rotation(math.radians(90), 3, "X"))
    bmesh.ops.translate(bm, vec=(x, (y0 + y1) / 2, z), verts=bm.verts)
    if bevel:
        bmesh.ops.bevel(bm, geom=[e for e in bm.edges if e.calc_face_angle(0) > 1.0],
                        offset=bevel, segments=2, affect="EDGES", profile=0.5)
    return obj(name, bm, mat)


def plate_xz(name, mat, pts, y0, y1):
    """Extrude an (x, z) polygon (front view, CCW) from y0 to y1."""
    bm = bmesh.new()
    vs = [bm.verts.new((x, y0, z)) for x, z in pts]
    f = bm.faces.new(vs)
    res = bmesh.ops.extrude_face_region(bm, geom=[f])
    top = [g for g in res["geom"] if isinstance(g, bmesh.types.BMVert)]
    bmesh.ops.translate(bm, vec=(0, y1 - y0, 0), verts=top)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
    return obj(name, bm, mat)


def tri(cx, cz, s, up=True):
    h = s * 0.87
    if up:
        return [(cx - s / 2, cz - h / 2), (cx + s / 2, cz - h / 2), (cx, cz + h / 2)]
    return [(cx - s / 2, cz + h / 2), (cx, cz - h / 2), (cx + s / 2, cz + h / 2)]


SEG7 = {  # segments a..g lit for each digit
    "0": "abcdef", "1": "bc", "2": "abdeg", "3": "abcdg", "4": "bcfg",
    "5": "acdfg", "6": "acdefg", "7": "abc", "8": "abcdefg", "9": "abcdfg",
}


def seven_seg(prefix, mat, digit, cx, cz, h, y0, y1):
    w, t = h * 0.5, h * 0.12
    hx, hz = w / 2, h / 2
    seg = {
        "a": (cx - hx + t, cx + hx - t, cz + hz - t, cz + hz),
        "g": (cx - hx + t, cx + hx - t, cz - t / 2, cz + t / 2),
        "d": (cx - hx + t, cx + hx - t, cz - hz, cz - hz + t),
        "f": (cx - hx, cx - hx + t, cz + t / 2, cz + hz - t),
        "b": (cx + hx - t, cx + hx, cz + t / 2, cz + hz - t),
        "e": (cx - hx, cx - hx + t, cz - hz + t, cz - t / 2),
        "c": (cx + hx - t, cx + hx, cz - hz + t, cz - t / 2),
    }
    out = []
    for s in SEG7[digit]:
        x0, x1, z0, z1 = seg[s]
        out.append(box(f"{prefix}_{s}", mat, x0, x1, y0, y1, z0, z1, bevel=0))
    return out


def join(objs, name):
    bpy.ops.object.select_all(action="DESELECT")
    for o in objs:
        o.select_set(True)
    bpy.context.view_layer.objects.active = objs[0]
    bpy.ops.object.join()
    ob = bpy.context.view_layer.objects.active
    ob.name = ob.data.name = name
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.uv.cube_project(cube_size=1.0)   # world-scale UVs: brushed grain stays even
    bpy.ops.object.mode_set(mode="OBJECT")
    bpy.ops.object.material_slot_remove_unused()
    for p in ob.data.polygons:
        p.use_smooth = False
    return ob


def ucx(mesh_name, boxes):
    obs = []
    for i, (x0, x1, y0, y1, z0, z1) in enumerate(boxes):
        bm = bmesh.new()
        bmesh.ops.create_cube(bm, size=1.0)
        bmesh.ops.scale(bm, vec=(x1 - x0, y1 - y0, z1 - z0), verts=bm.verts)
        bmesh.ops.translate(bm, vec=((x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2), verts=bm.verts)
        me = bpy.data.meshes.new(f"UCX_{mesh_name}_{i:02d}")
        bm.to_mesh(me)
        bm.free()
        ob = bpy.data.objects.new(me.name, me)
        bpy.context.scene.collection.objects.link(ob)
        ob.display_type = "WIRE"
        ob.hide_render = True
        obs.append(ob)
    return obs


# ---------------------------------------------------------------- parts
def frame(m):
    hx = OPEN_W / 2
    ox = hx + CASE_W
    top = OPEN_H + CASE_W
    p = []
    # front casing: two jamb legs and a header, mitred look via a dark hairline
    p.append(box("CaseL", m["Steel"], -ox, -hx, -CASE_T, 0.0, 0.0, top, 0.003))
    p.append(box("CaseR", m["Steel"], hx, ox, -CASE_T, 0.0, 0.0, top, 0.003))
    p.append(box("CaseH", m["Steel"], -hx + 0.001, hx - 0.001, -CASE_T, 0.0, OPEN_H, top, 0.003))
    # small raised bead on the casing inner edge
    for s in (-1, 1):
        x = s * (hx + 0.006)
        p.append(box(f"Bead{s}", m["Steel"], x - 0.006, x + 0.006, -CASE_T - 0.004, -CASE_T, 0.0, OPEN_H + 0.012, 0.002))
    p.append(box("BeadH", m["Steel"], -hx, hx, -CASE_T - 0.004, -CASE_T, OPEN_H, OPEN_H + 0.012, 0.002))
    # jamb returns lining the wall opening, and the header soffit (inside the
    # opening so they never z-fight with a wall cut exactly OPEN_W x OPEN_H)
    p.append(box("ReturnL", m["Steel"], -hx, -hx + 0.002, 0.0, WALL_T, 0.0, OPEN_H, 0))
    p.append(box("ReturnR", m["Steel"], hx - 0.002, hx, 0.0, WALL_T, 0.0, OPEN_H, 0))
    p.append(box("Soffit", m["Steel"], -hx, hx, 0.0, WALL_T, OPEN_H - 0.002, OPEN_H, 0))
    # dark fascia behind the doors, seen above them when they open
    p.append(box("Fascia", m["Dark"], -OPEN_W - 0.1, OPEN_W + 0.1, DOOR_Y + DOOR_T + 0.01, DOOR_Y + DOOR_T + 0.02,
                 OPEN_H - 0.02, OPEN_H + 0.40, 0))
    # sill: aluminium threshold with the door guide groove
    gy0, gy1 = DOOR_Y + 0.004, DOOR_Y + DOOR_T - 0.004
    sx = OPEN_W + 0.05
    p.append(box("SillFront", m["Aluminium"], -ox, ox, -0.02, gy0, -0.02, 0.004, 0.001))
    p.append(box("SillGroove", m["Dark"], -sx, sx, gy0, gy1, -0.02, -0.004, 0))
    p.append(box("SillBack", m["Aluminium"], -sx, sx, gy1, SILL_D, -0.02, 0.004, 0.001))
    p.append(box("SillPocket", m["Aluminium"], -sx, -ox, gy0 - 0.01, gy0, -0.02, 0.004, 0))
    p.append(box("SillPocketR", m["Aluminium"], ox, sx, gy0 - 0.01, gy0, -0.02, 0.004, 0))
    # anti-slip ribs on the sill front
    for i in range(6):
        y = -0.014 + i * ((gy0 - 0.006 + 0.014) / 5)
        p.append(box(f"Rib{i}", m["Aluminium"], -ox + 0.01, ox - 0.01, y - 0.0015, y + 0.0015, 0.004, 0.0065, 0))
    # floor indicator (hall position indicator) above the header
    iz0, iz1 = top + 0.06, top + 0.06 + 0.13
    iw = 0.20
    p.append(box("IndHousing", m["Steel"], -iw, iw, -CASE_T - 0.018, 0.0, iz0, iz1, 0.004))
    p.append(box("IndGlass", m["Glass"], -iw + 0.015, iw - 0.015, -CASE_T - 0.020, -CASE_T - 0.018,
                 iz0 + 0.015, iz1 - 0.015, 0))
    gy = -CASE_T - 0.0215
    cz = (iz0 + iz1) / 2
    p += seven_seg("Digit", m["LedRed"], "3", 0.0, cz, 0.075, gy, gy + 0.0016)
    p.append(plate_xz("ArrowUp", m["LedRed"], tri(-0.11, cz, 0.05, True), gy, gy + 0.0016))
    p.append(plate_xz("ArrowDn", m["LedDim"], tri(0.11, cz, 0.05, False), gy, gy + 0.0016))
    ob = join(p, "SM_ElevatorDoor_Frame")
    cols = ucx("SM_ElevatorDoor_Frame", [
        (-ox, -hx, -CASE_T - 0.004, WALL_T, 0.0, top),
        (hx, ox, -CASE_T - 0.004, WALL_T, 0.0, top),
        (-hx, hx, -CASE_T - 0.004, WALL_T, OPEN_H, top),
        (-iw, iw, -CASE_T - 0.022, 0.0, iz0, iz1),
    ])
    return ob, cols


def door(m, side):
    """side -1 = left leaf, +1 = right leaf. Leading edge at X=0."""
    x_in = 0.0
    x_out = side * DOOR_W
    x0, x1 = min(x_in, x_out), max(x_in, x_out)
    y0, y1 = DOOR_Y, DOOR_Y + DOOR_T
    p = []
    lead = 0.006  # rubber astragal on the meeting edge
    if side < 0:
        p.append(box("Leaf", m["DoorSteel"], x0, x1 - lead, y0, y1, 0.0, DOOR_H, 0.002))
        p.append(box("Astragal", m["Rubber"], x1 - lead, x1 - 0.0005, y0 + 0.004, y1 - 0.004, 0.01, DOOR_H - 0.01, 0.001))
    else:
        p.append(box("Leaf", m["DoorSteel"], x0 + lead, x1, y0, y1, 0.0, DOOR_H, 0.002))
        p.append(box("Astragal", m["Rubber"], x0 + 0.0005, x0 + lead, y0 + 0.004, y1 - 0.004, 0.01, DOOR_H - 0.01, 0.001))
    # two shallow horizontal reveal lines across the face (panel seams)
    for z in (0.72, 1.44):
        p.append(box(f"Seam{z}", m["Dark"], x0 + 0.01, x1 - 0.01, y0 - 0.0006, y0 + 0.0004, z - 0.0015, z + 0.0015, 0))
    # bottom guide shoe running in the sill groove
    p.append(box("Gib", m["Rubber"], x0 + 0.06, x1 - 0.06, y0 + 0.008, y1 - 0.008, -0.012, 0.0, 0))
    name = "SM_ElevatorDoor_DoorLeft" if side < 0 else "SM_ElevatorDoor_DoorRight"
    ob = join(p, name)
    cols = ucx(name, [(x0, x1, y0, y1, 0.0, DOOR_H)])
    return ob, cols


def call_panel(m):
    cx = OPEN_W / 2 + CASE_W + 0.25
    cz = 1.07                      # button height in common accessibility codes
    w, h = 0.065, 0.15
    yb = -0.008
    p = [box("Plate", m["Steel"], cx - w, cx + w, yb, 0.0, cz - h, cz + h, 0.003)]
    # fixing screws
    for sz in (-1, 1):
        p.append(cyl_y(f"Screw{sz}", m["Engrave"], cx, cz + sz * (h - 0.018), 0.004, yb - 0.0015, yb, 12))
    for s, up in ((1, True), (-1, False)):
        bz = cz + s * 0.045
        p.append(cyl_y(f"Ring{s}", m["LedAmber" if up else "Steel"], cx, bz, 0.024, yb - 0.003, yb, 32))
        p.append(cyl_y(f"Btn{s}", m["Steel"], cx, bz, 0.019, yb - 0.008, yb, 32, bevel=0.002))
        p.append(plate_xz(f"Arrow{s}", m["Engrave"], tri(cx, bz, 0.018, up), yb - 0.0085, yb - 0.0078))
    # small key switch (fire service) at the bottom
    p.append(cyl_y("Key", m["Aluminium"], cx, cz - h + 0.035, 0.009, yb - 0.004, yb, 20, bevel=0.001))
    p.append(box("KeySlot", m["Dark"], cx - 0.0012, cx + 0.0012, yb - 0.0042, yb - 0.0038,
                 cz - h + 0.03, cz - h + 0.04, 0))
    ob = join(p, "SM_ElevatorDoor_CallPanel")
    cols = ucx("SM_ElevatorDoor_CallPanel", [(cx - w, cx + w, yb - 0.008, 0.0, cz - h, cz + h)])
    return ob, cols


# ---------------------------------------------------------------- output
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
    scn.render.resolution_x, scn.render.resolution_y = 1100, 1300
    scn.view_settings.view_transform = "AgX"
    if not scn.world:
        world = bpy.data.worlds.new("World")
        world.use_nodes = True
        world.node_tree.nodes["Background"].inputs["Color"].default_value = (0.30, 0.31, 0.33, 1)
        world.node_tree.nodes["Background"].inputs["Strength"].default_value = 0.8
        scn.world = world
        wm = bpy.data.materials.new("WallMat")
        wm.use_nodes = True
        wm.node_tree.nodes["Principled BSDF"].inputs["Base Color"].default_value = (0.55, 0.55, 0.52, 1)
        fm = bpy.data.materials.new("FloorMat")
        fm.use_nodes = True
        fm.node_tree.nodes["Principled BSDF"].inputs["Base Color"].default_value = (0.12, 0.12, 0.13, 1)
        hx = OPEN_W / 2
        # a stand-in wall with the opening, and the floor
        box("PrevWallL", wm, -2.5, -hx, 0.0, WALL_T, 0.0, 3.0, 0)
        box("PrevWallR", wm, hx, 2.5, 0.0, WALL_T, 0.0, 3.0, 0)
        box("PrevWallT", wm, -hx, hx, 0.0, WALL_T, OPEN_H, 3.0, 0)
        box("PrevFloor", fm, -2.5, 2.5, -3.0, 0.5, -0.03, -0.02, 0)
        for lname, loc, e in (("Key", (1.2, -2.0, 2.6), 300), ("Fill", (-1.6, -1.6, 1.6), 90),
                              ("Top", (0.0, -1.0, 2.9), 120)):
            ld = bpy.data.lights.new(lname, "AREA")
            ld.energy, ld.size = e, 1.5
            o = bpy.data.objects.new(lname, ld)
            o.location = loc
            o.rotation_euler = (Vector((0, 0, 1.0)) - Vector(loc)).to_track_quat("-Z", "Y").to_euler()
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
    parts = [frame(m), door(m, -1), door(m, 1), call_panel(m)]
    for ob, cols in parts:
        export_fbx(os.path.join(OUT, ob.name + ".fbx"), [ob] + cols)
        tris = sum(len(p.vertices) - 2 for p in ob.data.polygons)
        d = ob.dimensions
        print(f"[elevator] {ob.name}: tris {tris} dims {d.x:.3f} x {d.y:.3f} x {d.z:.3f} "
              f"slots {[s.material.name for s in ob.material_slots]} hulls {len(cols)}")
    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(OUT, "ElevatorDoor.blend"))
    for _, cols in parts:
        for c in cols:
            bpy.data.objects.remove(c)
    preview("preview.png", (1.6, -3.2, 1.55), (0.15, 0.0, 1.2), 35)
    # half-open look: slide the leaves into the pocket
    left = bpy.data.objects["SM_ElevatorDoor_DoorLeft"]
    right = bpy.data.objects["SM_ElevatorDoor_DoorRight"]
    left.location.x, right.location.x = -0.30, 0.30
    preview("preview_open.png", (0.9, -2.4, 1.5), (0.0, 0.1, 1.15), 35)
    left.location.x = right.location.x = 0.0
    preview("preview_panel.png", (0.95, -0.55, 1.15), (0.785, 0.0, 1.07), 50)


main()
