"""Wall clock: body plus separate hour and minute hands.

    /Applications/Blender.app/Contents/MacOS/Blender --background --factory-startup \
        --python SourceArt/Models/WallClock/generate.py

Blender metres, front faces -Y (UE +Y). All three meshes share one pivot: the clock's centre,
against the wall. Hands point at 12; BP_WallClock turns them. Outputs SM_WallClock_*.fbx,
materials.json and preview.png.
"""
import json, math, os
import bmesh, bpy
from mathutils import Matrix

OUT = os.path.dirname(os.path.abspath(__file__))
MATS = {"Rim": ((.018, .018, .020), 0, .35), "Face": ((.78, .77, .72), 0, .55), "Ink": ((.012, .012, .013), 0, .5)}
M = {}
bpy.ops.wm.read_factory_settings(use_empty=True)
for n, (c, me, ro) in MATS.items():
    m = M[n] = bpy.data.materials.new("M_WallClock_" + n)
    m.use_nodes = True
    b = m.node_tree.nodes["Principled BSDF"]
    b.inputs["Base Color"].default_value = (*c, 1)
    b.inputs["Roughness"].default_value = ro
json.dump(MATS, open(os.path.join(OUT, "materials.json"), "w"), indent=1)


def link(bm, mat):
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    me = bpy.data.meshes.new("p"); bm.to_mesh(me); bm.free()
    me.materials.append(M[mat])
    o = bpy.data.objects.new("p", me); bpy.context.scene.collection.objects.link(o)
    return o


def lathe(mat, prof, seg=64):
    """Revolve (radius, distance from wall) around the clock's axis (Y)."""
    bm = bmesh.new(); rings = []
    for r, d in prof:
        rings.append([bm.verts.new((r * math.sin(t), -d, r * math.cos(t)))
                      for t in (2 * math.pi * i / seg for i in range(seg))] if r > 0 else [bm.verts.new((0, -d, 0))])
    for a, b in zip(rings, rings[1:]):
        for i in range(seg):
            j = (i + 1) % seg
            bm.faces.new((a[i], a[j], b[0]) if len(b) == 1 else (a[0], b[i], b[j]) if len(a) == 1 else (a[i], a[j], b[j], b[i]))
    return link(bm, mat)


def bar(mat, pts, d0, d1, ang=0):
    """Flat (x, z) outline extruded from d0 to d1 off the wall, turned clockwise by ang degrees."""
    s, c = math.sin(math.radians(ang)), math.cos(math.radians(ang))
    pts = [(x * c + z * s, z * c - x * s) for x, z in pts]
    bm = bmesh.new()
    A = [bm.verts.new((x, -d0, z)) for x, z in pts]; B = [bm.verts.new((x, -d1, z)) for x, z in pts]
    bm.faces.new(A); bm.faces.new(B)
    for i in range(len(pts)):
        j = (i + 1) % len(pts); bm.faces.new((A[i], A[j], B[j], B[i]))
    return link(bm, mat)


def rect(hw, z0, z1, hw1=None):
    hw1 = hw if hw1 is None else hw1
    return [(-hw, z0), (hw, z0), (hw1, z1), (-hw1, z1)]


def text(s, size, x, z, d):
    cu = bpy.data.curves.new("t", "FONT")
    cu.body, cu.size, cu.align_x, cu.align_y, cu.extrude, cu.offset = s, size, "CENTER", "CENTER", .0004, .0006
    o = bpy.data.objects.new("t", cu); bpy.context.scene.collection.objects.link(o)
    bpy.ops.object.select_all(action="DESELECT"); o.select_set(True); bpy.context.view_layer.objects.active = o
    bpy.ops.object.convert(target="MESH"); o = bpy.context.view_layer.objects.active
    xs = [v.co.y for v in o.data.vertices]; cy = (min(xs) + max(xs)) / 2
    o.data.transform(Matrix.Translation((x, -d, z)) @ Matrix.Rotation(math.pi / 2, 4, "X") @ Matrix.Translation((0, -cy, 0)))
    o.data.materials.clear(); o.data.materials.append(M["Ink"])
    return o


def finish(name, parts, hull=None):
    bpy.ops.object.select_all(action="DESELECT")
    for o in parts:
        o.select_set(True)
        while o.data.uv_layers: o.data.uv_layers.remove(o.data.uv_layers[0])
        uv = o.data.uv_layers.new(name="UVMap")
        for p in o.data.polygons:
            for li in p.loop_indices:
                v = o.data.vertices[o.data.loops[li].vertex_index].co; uv.data[li].uv = (v.x, v.z)
    bpy.context.view_layer.objects.active = parts[0]; bpy.ops.object.join()
    o = bpy.context.view_layer.objects.active; o.name = o.data.name = name
    bpy.ops.object.shade_smooth_by_angle(angle=math.radians(35))
    sel = [o]
    if hull:
        h = bar("Rim", hull, 0, .045); h.data.materials.clear(); h.name = f"UCX_{name}_00"; h.hide_render = True; sel.append(h)
    bpy.ops.object.select_all(action="DESELECT")
    for x in sel: x.select_set(True)
    bpy.context.view_layer.objects.active = o
    bpy.ops.export_scene.fbx(filepath=os.path.join(OUT, name + ".fbx"), use_selection=True, object_types={"MESH"},
                             mesh_smooth_type="FACE", apply_unit_scale=True, add_leaf_bones=False, bake_anim=False)
    return o


R, F = .18, .022                     # outer radius; face distance from wall
body = [lathe("Rim", [(0, 0), (R - .004, 0), (R, .006), (R, .038), (R - .004, .044), (R - .012, .044), (R - .018, .036), (R - .018, F - .002)]),
        lathe("Face", [(R - .016, F - .001), (R - .018, F), (0, F)])]
for k in range(60):
    body.append(bar("Ink", rect(.0030, .143, .157) if k % 5 == 0 else rect(.0010, .150, .157), F - .001, F + .0006, k * 6))
for h in range(1, 13):
    t = math.radians(h * 30); body.append(text(str(h), .038, .118 * math.sin(t), .118 * math.cos(t), F))
octo = [(R * math.sin(math.radians(a)), R * math.cos(math.radians(a))) for a in range(0, 360, 45)]
clock = finish("SM_WallClock_Body", body, octo)
hour = finish("SM_WallClock_HourHand", [bar("Ink", rect(.0065, -.026, .088, .0045), F + .004, F + .006), lathe("Ink", [(.011, F + .003), (.011, F + .0065), (0, F + .0065)], 24)])
minute = finish("SM_WallClock_MinuteHand", [bar("Ink", rect(.0045, -.032, .140, .0028), F + .008, F + .010), lathe("Ink", [(.009, F + .006), (.009, F + .012), (0, F + .012)], 24)])

hour.rotation_euler.y = math.radians((7 * 60 + 34) * .5); minute.rotation_euler.y = math.radians(34 * 6)
sc = bpy.context.scene; sc.render.resolution_x = sc.render.resolution_y = 700
for e in ("BLENDER_EEVEE_NEXT", "BLENDER_EEVEE"):
    try: sc.render.engine = e; break
    except TypeError: pass
w = bpy.data.worlds.new("w"); w.use_nodes = True; w.node_tree.nodes["Background"].inputs[0].default_value = (.5, .5, .5, 1); sc.world = w
l = bpy.data.lights.new("l", "AREA"); l.energy = 12; lo = bpy.data.objects.new("l", l); lo.location = (-.5, -.8, .8); lo.rotation_euler = (math.radians(50), 0, math.radians(-30)); sc.collection.objects.link(lo)
c = bpy.data.cameras.new("c"); co = bpy.data.objects.new("c", c); co.location = (.12, -.75, .05); co.rotation_euler = (math.radians(87), 0, math.radians(9)); sc.collection.objects.link(co); sc.camera = co
sc.view_settings.view_transform = "Standard"; sc.render.filepath = os.path.join(OUT, "preview.png"); bpy.ops.render.render(write_still=True)
