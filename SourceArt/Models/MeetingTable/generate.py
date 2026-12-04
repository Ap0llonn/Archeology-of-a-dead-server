"""Procedural office meeting table for Archeology of a Dead Server.

Run headless from the repo root:
    /Applications/Blender.app/Contents/MacOS/Blender --background --factory-startup \
        --python SourceArt/Models/MeetingTable/generate.py

Outputs (next to this script):
    SM_MeetingTable.blend   editable scene
    SM_MeetingTable.fbx     table + UCX collision, pivot at floor centre
    preview.png

Conventions: Blender metres (UE imports as cm). 3.0 x 1.3 m top, 0.75 m tall,
long side on X. Material slots are named M_MeetingTable_* (Wood, Edge, Metal,
Plastic). Two steel frame legs, an apron, and a centre cable grommet with
a flip-up lid (it is an IT company after all).
"""

import math
import os

import bmesh
import bpy
from mathutils import Vector

OUT = os.path.dirname(os.path.abspath(__file__))

L, W = 3.00, 1.30          # top size
H = 0.75                   # floor to top surface
TOP_T = 0.028              # top thickness
EDGE = 0.003               # edge band thickness (wraps the top)
R = 0.08                   # top corner radius
LEG_INSET_X = 0.32         # leg frame centre distance from table end
LEG_TUBE = 0.06            # square steel tube
FOOT_W = 1.10              # leg frame width (along Y)
APRON_H = 0.08
APRON_INSET = 0.12
GROMMET = (0.32, 0.12)     # cable box opening (X, Y)

MATS = {
    "Wood":    (0.300, 0.190, 0.110, 0.0, 0.45),
    "Edge":    (0.035, 0.035, 0.038, 0.0, 0.50),
    "Metal":   (0.120, 0.125, 0.130, 0.9, 0.35),
    "Plastic": (0.020, 0.020, 0.022, 0.0, 0.60),
}


def build_materials():
    out = {}
    for name, (r, g, b, metal, rough) in MATS.items():
        m = bpy.data.materials.new("M_MeetingTable_" + name)
        m.use_nodes = True
        bsdf = m.node_tree.nodes["Principled BSDF"]
        bsdf.inputs["Base Color"].default_value = (r, g, b, 1)
        bsdf.inputs["Metallic"].default_value = metal
        bsdf.inputs["Roughness"].default_value = rough
        m.diffuse_color = (r, g, b, 1)
        out[name] = m
    return out


def rounded_rect(x0, x1, y0, y1, r, seg=8):
    corners = [((x0 + r, y0 + r), 180), ((x1 - r, y0 + r), 270),
               ((x1 - r, y1 - r), 0), ((x0 + r, y1 - r), 90)]
    pts = []
    for (ox, oy), start in corners:
        for i in range(seg + 1):
            a = math.radians(start + 90 * i / seg)
            pts.append((ox + r * math.cos(a), oy + r * math.sin(a)))
    return pts


def link_mesh(name, bm, mat):
    me = bpy.data.meshes.new(name)
    bm.to_mesh(me)
    bm.free()
    me.materials.append(mat)
    ob = bpy.data.objects.new(name, me)
    bpy.context.scene.collection.objects.link(ob)
    return ob


def prism(name, outlines, z0, z1, mat):
    """Extrude outline(s) between z0 and z1; outlines[1:] are holes."""
    cu = bpy.data.curves.new(name, "CURVE")
    cu.dimensions = "2D"
    cu.fill_mode = "BOTH"
    cu.extrude = (z1 - z0) / 2
    cu.resolution_u = 1
    for pts in outlines:
        sp = cu.splines.new("POLY")
        sp.points.add(len(pts) - 1)
        for p, (x, y) in zip(sp.points, pts):
            p.co = (x, y, 0, 1)
        sp.use_cyclic_u = True
    cu.materials.append(mat)
    ob = bpy.data.objects.new(name, cu)
    bpy.context.scene.collection.objects.link(ob)
    ob.location.z = (z0 + z1) / 2
    bpy.ops.object.select_all(action="DESELECT")
    bpy.context.view_layer.objects.active = ob
    ob.select_set(True)
    bpy.ops.object.convert(target="MESH")
    return bpy.context.view_layer.objects.active


def box(name, cx, cy, cz, sx, sy, sz, mat):
    bm = bmesh.new()
    bmesh.ops.create_cube(bm, size=1.0)
    for v in bm.verts:
        v.co = Vector((cx + v.co.x * sx, cy + v.co.y * sy, cz + v.co.z * sz))
    return link_mesh(name, bm, mat)


def rect(cx, cy, sx, sy):
    x0, x1, y0, y1 = cx - sx / 2, cx + sx / 2, cy - sy / 2, cy + sy / 2
    return [(x0, y0), (x1, y0), (x1, y1), (x0, y1)]


def build_table(m):
    z_top, z_bot = H, H - TOP_T
    hole = list(reversed(rect(0, 0, *GROMMET)))
    parts = [
        # wood core (slightly inset) + dark edge band around it
        prism("Top", [rounded_rect(-L / 2 + EDGE, L / 2 - EDGE, -W / 2 + EDGE, W / 2 - EDGE, R - EDGE), hole],
              z_bot, z_top, m["Wood"]),
    ]
    band_outer = rounded_rect(-L / 2, L / 2, -W / 2, W / 2, R)
    band_inner = list(reversed(rounded_rect(-L / 2 + EDGE, L / 2 - EDGE, -W / 2 + EDGE, W / 2 - EDGE, R - EDGE)))
    parts.append(prism("EdgeBand", [band_outer, band_inner], z_bot, z_top, m["Edge"]))

    # cable grommet: plastic tray under the opening + lid sitting flush, slightly lifted
    gx, gy = GROMMET
    rim = 0.012
    parts.append(prism("GrommetRim", [rect(0, 0, gx + 2 * rim, gy + 2 * rim), hole],
                       z_top, z_top + 0.002, m["Plastic"]))
    parts.append(box("GrommetTray", 0, 0, z_bot - 0.045, gx + 0.01, gy + 0.01, 0.09, m["Plastic"]))
    parts.append(box("GrommetLid", 0, 0, z_top - 0.003, gx - 0.004, gy - 0.004, 0.004, m["Plastic"]))
    # two power/data sockets visible on the lid edge
    for sx in (-0.07, 0.07):
        parts.append(box("Socket", sx, -gy / 2 + 0.022, z_top - 0.0005, 0.045, 0.028, 0.002, m["Metal"]))

    # leg frames: two uprights + floor foot + top rail per end, all square tube
    t = LEG_TUBE
    for side in (-1, 1):
        x = side * (L / 2 - LEG_INSET_X)
        parts.append(box("Foot", x, 0, t / 2, t, FOOT_W, t, m["Metal"]))
        parts.append(box("Rail", x, 0, z_bot - t / 2, t, FOOT_W, t, m["Metal"]))
        for y in (-FOOT_W / 2 + t / 2, FOOT_W / 2 - t / 2):
            parts.append(box("Upright", x, y, H / 2, t, t, z_bot - 2 * t, m["Metal"]))
        # levelling glides
        for y in (-FOOT_W / 2 + 0.05, FOOT_W / 2 - 0.05):
            parts.append(box("Glide", x, y, -0.004, 0.04, 0.04, 0.008, m["Plastic"]))
    # long aprons tying the frames together
    span = L - 2 * LEG_INSET_X + t
    for y in (-W / 2 + APRON_INSET, W / 2 - APRON_INSET):
        parts.append(box("Apron", 0, y, z_bot - APRON_H / 2, span, 0.02, APRON_H, m["Metal"]))

    # glides sit below z=0; lift everything so the floor is z=0
    for ob in parts:
        ob.location.z += 0.008
    bpy.ops.object.select_all(action="DESELECT")
    for ob in parts:
        ob.select_set(True)
    bpy.context.view_layer.objects.active = parts[0]
    bpy.ops.object.join()
    table = bpy.context.view_layer.objects.active
    bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
    table.name = table.data.name = "SM_MeetingTable"

    # merge duplicate verts per part is unnecessary; flat shading reads fine for hard surfaces
    for p in table.data.polygons:
        p.use_smooth = False
    # box-projected UVs, 1 tile per metre (lets UE wood materials tile sensibly)
    uv = table.data.uv_layers.new(name="UVMap")
    me = table.data
    for poly in me.polygons:
        n = poly.normal
        ax = max(range(3), key=lambda i: abs(n[i]))
        for li in poly.loop_indices:
            co = me.vertices[me.loops[li].vertex_index].co
            uv.data[li].uv = ((co.y, co.z) if ax == 0 else (co.x, co.z) if ax == 1 else (co.x, co.y))
    return table


def collision():
    """Convex hulls: tabletop slab + one box per leg frame."""
    zoff = 0.008
    obs = []
    hulls = [(0, 0, H - TOP_T / 2, L, W, TOP_T + 0.004)]
    for side in (-1, 1):
        x = side * (L / 2 - LEG_INSET_X)
        hulls.append((x, 0, (H - TOP_T) / 2, LEG_TUBE, FOOT_W, H - TOP_T))
    for i, (cx, cy, cz, sx, sy, sz) in enumerate(hulls):
        bm = bmesh.new()
        bmesh.ops.create_cube(bm, size=1.0)
        for v in bm.verts:
            v.co = Vector((cx + v.co.x * sx, cy + v.co.y * sy, cz + zoff + v.co.z * sz))
        me = bpy.data.meshes.new(f"UCX_SM_MeetingTable_{i:02d}")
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


def preview():
    scn = bpy.context.scene
    for eng in ("BLENDER_EEVEE_NEXT", "BLENDER_EEVEE"):
        try:
            scn.render.engine = eng
            break
        except TypeError:
            continue
    scn.render.resolution_x, scn.render.resolution_y = 1400, 800
    scn.view_settings.view_transform = "Standard"
    world = bpy.data.worlds.new("World")
    world.use_nodes = True
    world.node_tree.nodes["Background"].inputs["Color"].default_value = (0.05, 0.055, 0.06, 1)
    world.node_tree.nodes["Background"].inputs["Strength"].default_value = 0.8
    scn.world = world
    floor = bpy.data.meshes.new("Floor")
    floor.from_pydata([(-4, -3, 0), (4, -3, 0), (4, 3, 0), (-4, 3, 0)], [], [(0, 1, 2, 3)])
    fo = bpy.data.objects.new("Floor", floor)
    scn.collection.objects.link(fo)
    fm = bpy.data.materials.new("FloorMat")
    fm.diffuse_color = (0.2, 0.2, 0.2, 1)
    fm.use_nodes = True
    fm.node_tree.nodes["Principled BSDF"].inputs["Base Color"].default_value = (0.18, 0.18, 0.19, 1)
    floor.materials.append(fm)
    for name, loc, e in (("Key", (2.0, -2.5, 3.0), 250), ("Fill", (-3.0, 1.0, 2.0), 80),
                         ("Top", (0.0, 0.0, 3.5), 100)):
        ld = bpy.data.lights.new(name, "AREA")
        ld.energy, ld.size = e, 2.0
        o = bpy.data.objects.new(name, ld)
        o.location = loc
        o.rotation_euler = (Vector((0, 0, 0.5)) - Vector(loc)).to_track_quat("-Z", "Y").to_euler()
        scn.collection.objects.link(o)
    cam = bpy.data.objects.new("Cam", bpy.data.cameras.new("Cam"))
    cam.data.lens = 40
    scn.collection.objects.link(cam)
    scn.camera = cam
    cam.location = (3.2, -3.6, 2.3)
    cam.rotation_euler = (Vector((0, 0, 0.45)) - cam.location).to_track_quat("-Z", "Y").to_euler()
    scn.render.filepath = os.path.join(OUT, "preview.png")
    bpy.ops.render.render(write_still=True)


def main():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    mats = build_materials()
    table = build_table(mats)
    cols = collision()
    export_fbx(os.path.join(OUT, "SM_MeetingTable.fbx"), [table] + cols)
    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(OUT, "SM_MeetingTable.blend"))
    tris = sum(len(p.vertices) - 2 for p in table.data.polygons)
    d = table.dimensions
    print(f"[table] triangles: {tris}  dims: {d.x:.3f} x {d.y:.3f} x {d.z:.3f}  "
          f"slots: {[m.name for m in table.data.materials]}")
    preview()


main()
