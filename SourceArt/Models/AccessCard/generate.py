"""Procedural BCL employee access card for Archeology of a Dead Server.

Run headless from the repo root:
    /Applications/Blender.app/Contents/MacOS/Blender --background --factory-startup \
        --python SourceArt/Models/AccessCard/generate.py

Outputs (next to this script):
    SM_AccessCard_BCL.blend   editable scene
    SM_AccessCard_BCL.fbx     card + UCX collision, pivot at card centre
    preview_front.png / preview_back.png

Conventions: Blender metres (UE imports as cm). ISO ID-1 size (85.6 x 54 x 0.76 mm),
lying flat, long side on X, front face +Z. Material slots reuse the existing
/Game/Model3D/M_AccessCard_* materials (PVC, Navy, Teal, Grey, MagneticStripe).
"""

import math
import os

import bpy
from mathutils import Vector

OUT = os.path.dirname(os.path.abspath(__file__))

L, H, T = 0.0856, 0.054, 0.00076   # card size
R = 0.0032                         # corner radius
EPS = 0.00004                      # print layer offset above the PVC
X0, X1, Y0, Y1 = -L / 2, L / 2, -H / 2, H / 2
HEADER_Y = Y1 - 0.0145             # bottom of navy header band
SLOT_W, SLOT_H, SLOT_Y = 0.013, 0.0026, Y1 - 0.0050

MATS = {
    "PVC":            (0.85, 0.85, 0.82, 0.0, 0.45),
    "Navy":           (0.020, 0.040, 0.120, 0.0, 0.40),
    "Teal":           (0.020, 0.330, 0.320, 0.0, 0.40),
    "Grey":           (0.250, 0.260, 0.270, 0.0, 0.55),
    "MagneticStripe": (0.010, 0.010, 0.012, 0.2, 0.30),
}


def build_materials():
    out = {}
    for name, (r, g, b, metal, rough) in MATS.items():
        m = bpy.data.materials.new("M_AccessCard_" + name)
        m.use_nodes = True
        bsdf = m.node_tree.nodes["Principled BSDF"]
        bsdf.inputs["Base Color"].default_value = (r, g, b, 1)
        bsdf.inputs["Metallic"].default_value = metal
        bsdf.inputs["Roughness"].default_value = rough
        m.diffuse_color = (r, g, b, 1)
        out[name] = m
    return out


def rounded_rect(x0, x1, y0, y1, radii, seg=6):
    """CCW outline; radii = (bottom-left, bottom-right, top-right, top-left)."""
    corners = [((x0, y0), (1, 1), 180), ((x1, y0), (-1, 1), 270),
               ((x1, y1), (-1, -1), 0), ((x0, y1), (1, -1), 90)]
    pts = []
    for ((cx, cy), (sx, sy), start), r in zip(corners, radii):
        if r <= 0:
            pts.append((cx, cy))
            continue
        ox, oy = cx + sx * r, cy + sy * r
        for i in range(seg + 1):
            a = math.radians(start + 90 * i / seg)
            pts.append((ox + r * math.cos(a), oy + r * math.sin(a)))
    return pts


def shape(name, outlines, z, extrude=0.0, mat=None):
    """Filled 2D curve (first outline = boundary, rest = holes) -> mesh object."""
    cu = bpy.data.curves.new(name, "CURVE")
    cu.dimensions = "2D"
    cu.fill_mode = "BOTH" if extrude > 0 else "FRONT"
    cu.extrude = extrude
    cu.resolution_u = 1
    for pts in outlines:
        sp = cu.splines.new("POLY")
        sp.points.add(len(pts) - 1)
        for p, (x, y) in zip(sp.points, pts):
            p.co = (x, y, 0, 1)
        sp.use_cyclic_u = True
    ob = bpy.data.objects.new(name, cu)
    bpy.context.scene.collection.objects.link(ob)
    ob.location.z = z
    if mat:
        cu.materials.append(mat)
    bpy.context.view_layer.objects.active = ob
    bpy.ops.object.select_all(action="DESELECT")
    ob.select_set(True)
    bpy.ops.object.convert(target="MESH")
    return bpy.context.view_layer.objects.active


def rect(x0, x1, y0, y1, r=0.0):
    return rounded_rect(x0, x1, y0, y1, (r, r, r, r), seg=3)


def build_card(mats):
    slot = rect(-SLOT_W / 2, SLOT_W / 2, SLOT_Y - SLOT_H / 2, SLOT_Y + SLOT_H / 2, SLOT_H / 2 - 1e-5)
    slot = list(reversed(slot))
    top, bot = T / 2 + EPS, -T / 2 - EPS
    parts = [
        shape("Body", [rounded_rect(X0, X1, Y0, Y1, (R,) * 4), slot], 0.0, T / 2, mats["PVC"]),
        # ---- front
        shape("Header", [rounded_rect(X0, X1, HEADER_Y, Y1, (0, 0, R, R)), slot], top, 0, mats["Navy"]),
        shape("Accent", [rect(X0, X1, HEADER_Y - 0.0018, HEADER_Y)], top, 0, mats["Teal"]),
        shape("Logo", [rect(X0 + 0.0055, X0 + 0.0135, Y1 - 0.0105, Y1 - 0.0025, 0.0012)], top + EPS, 0, mats["Teal"]),
        shape("Photo", [rect(X0 + 0.0055, X0 + 0.0275, Y0 + 0.0055, HEADER_Y - 0.0045, 0.0008)], top, 0, mats["Grey"]),
        shape("Name", [rect(X0 + 0.0330, X1 - 0.0120, HEADER_Y - 0.0110, HEADER_Y - 0.0075, 0.0004)], top, 0, mats["Navy"]),
        shape("Role", [rect(X0 + 0.0330, X1 - 0.0260, HEADER_Y - 0.0165, HEADER_Y - 0.0140, 0.0004)], top, 0, mats["Grey"]),
        shape("IdLine", [rect(X0 + 0.0330, X1 - 0.0340, Y0 + 0.0055, Y0 + 0.0075, 0.0004)], top, 0, mats["Grey"]),
        shape("Chip", [rect(X1 - 0.0170, X1 - 0.0055, Y0 + 0.0055, Y0 + 0.0140, 0.0010)], top, 0, mats["Teal"]),
        # ---- back
        shape("MagStripe", [rect(X0, X1, Y1 - 0.0215, Y1 - 0.0090)], bot, 0, mats["MagneticStripe"]),
        shape("SigPanel", [rect(X0 + 0.0060, X0 + 0.0560, Y0 + 0.0150, Y0 + 0.0230, 0.0004)], bot, 0, mats["Grey"]),
    ]
    # back prints face -Z
    for ob in parts:
        if ob.name in ("MagStripe", "SigPanel"):
            for p in ob.data.polygons:
                p.flip()
    bpy.ops.object.select_all(action="DESELECT")
    for ob in parts:
        ob.select_set(True)
    bpy.context.view_layer.objects.active = parts[0]
    bpy.ops.object.join()
    card = bpy.context.view_layer.objects.active
    bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
    card.name = card.data.name = "SM_AccessCard_BCL"
    for p in card.data.polygons:
        p.use_smooth = False
    # planar UVs, 1 tile per card
    uv = card.data.uv_layers.new(name="UVMap")
    for poly in card.data.polygons:
        for li in poly.loop_indices:
            co = card.data.vertices[card.data.loops[li].vertex_index].co
            uv.data[li].uv = ((co.x - X0) / L, (co.y - Y0) / H)
    # keep slot order stable and drop unused
    return card


def collision():
    me = bpy.data.meshes.new("UCX_SM_AccessCard_BCL_00")
    v = [(x, y, z) for x in (X0, X1) for y in (Y0, Y1) for z in (-T / 2, T / 2)]
    f = [(0, 1, 3, 2), (4, 6, 7, 5), (0, 4, 5, 1), (2, 3, 7, 6), (0, 2, 6, 4), (1, 5, 7, 3)]
    me.from_pydata(v, [], f)
    ob = bpy.data.objects.new(me.name, me)
    bpy.context.scene.collection.objects.link(ob)
    ob.display_type = "WIRE"
    ob.hide_render = True
    return ob


def export_fbx(path, objects):
    bpy.ops.object.select_all(action="DESELECT")
    for o in objects:
        o.select_set(True)
    bpy.context.view_layer.objects.active = objects[0]
    bpy.ops.export_scene.fbx(filepath=path, use_selection=True, object_types={"MESH"},
                             mesh_smooth_type="FACE", apply_unit_scale=True,
                             add_leaf_bones=False, bake_anim=False)


def preview(card):
    scn = bpy.context.scene
    for eng in ("BLENDER_EEVEE_NEXT", "BLENDER_EEVEE"):
        try:
            scn.render.engine = eng
            break
        except TypeError:
            continue
    scn.render.resolution_x, scn.render.resolution_y = 1200, 800
    scn.view_settings.view_transform = "Standard"
    world = bpy.data.worlds.new("World")
    world.use_nodes = True
    world.node_tree.nodes["Background"].inputs["Color"].default_value = (0.05, 0.055, 0.06, 1)
    world.node_tree.nodes["Background"].inputs["Strength"].default_value = 0.6
    scn.world = world
    for name, loc, e in (("Key", (0.15, -0.2, 0.3), 6), ("Fill", (-0.25, 0.1, 0.2), 2.5),
                         ("Under", (0.0, 0.1, -0.3), 5)):
        ld = bpy.data.lights.new(name, "AREA")
        ld.energy, ld.size = e, 0.2
        o = bpy.data.objects.new(name, ld)
        o.location = loc
        o.rotation_euler = (-Vector(loc)).to_track_quat("-Z", "Y").to_euler()
        scn.collection.objects.link(o)
    cam = bpy.data.objects.new("Cam", bpy.data.cameras.new("Cam"))
    cam.data.lens = 85
    scn.collection.objects.link(cam)
    scn.camera = cam

    def shot(loc, fname):
        cam.location = loc
        cam.rotation_euler = (-Vector(loc)).to_track_quat("-Z", "Y").to_euler()
        scn.render.filepath = os.path.join(OUT, fname)
        bpy.ops.render.render(write_still=True)

    shot((0.07, -0.16, 0.22), "preview_front.png")
    shot((0.07, 0.16, -0.22), "preview_back.png")


def main():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    mats = build_materials()
    card = build_card(mats)
    col = collision()
    export_fbx(os.path.join(OUT, "SM_AccessCard_BCL.fbx"), [card, col])
    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(OUT, "SM_AccessCard_BCL.blend"))
    tris = sum(len(p.vertices) - 2 for p in card.data.polygons)
    print(f"[card] triangles: {tris}  slots: {[m.name for m in card.data.materials]}")
    preview(card)


main()
