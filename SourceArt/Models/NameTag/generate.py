"""Desk nameplate: a dark aluminium wedge with a printed card held between two lips on its sloped front.

    /Applications/Blender.app/Contents/MacOS/Blender --background --factory-startup \
        --python SourceArt/Models/NameTag/generate.py

Blender metres, front faces -Y (UE +Y), pivot at the middle of the bottom. 26 x 5 x 6 cm.
Two material slots: Holder, then Card (UVs 0-1 over the card, which is 4:1 like the T_NameTag_* textures).
Outputs SM_NameTag.fbx, materials.json and preview.png (with Dan's card).
"""
import json, math, os
import bpy
import bmesh
from mathutils import Vector

OUT = os.path.dirname(os.path.abspath(__file__))
W = .26                                   # width
FB, BB, TOP = Vector((0, -.025, 0)), Vector((0, .025, 0)), Vector((0, .012, .0606))  # profile: front/back bottom, top
LIP = .0045                               # lip height along the slope
CARD_IN = .006                            # card margin at the left and right ends
MATS = {"Holder": ((.035, .037, .041), .85, .38)}   # base colour, metallic, roughness. Card is textured.

bpy.ops.wm.read_factory_settings(use_empty=True)
M = {}
for n, (c, me, ro) in MATS.items():
    m = M[n] = bpy.data.materials.new("M_NameTag_" + n)
    m.use_nodes = True
    b = m.node_tree.nodes["Principled BSDF"]
    b.inputs["Base Color"].default_value = (*c, 1)
    b.inputs["Metallic"].default_value = me
    b.inputs["Roughness"].default_value = ro
card_mat = M["Card"] = bpy.data.materials.new("M_NameTag_Card")
card_mat.use_nodes = True
tex = card_mat.node_tree.nodes.new("ShaderNodeTexImage")
dan = os.path.join(OUT, "T_NameTag_Dan.png")
if os.path.exists(dan):
    tex.image = bpy.data.images.load(dan)
bsdf = card_mat.node_tree.nodes["Principled BSDF"]
card_mat.node_tree.links.new(tex.outputs["Color"], bsdf.inputs["Base Color"])
bsdf.inputs["Roughness"].default_value = .7
json.dump(MATS, open(os.path.join(OUT, "materials.json"), "w"), indent=1)

slope = (TOP - FB).normalized()           # up the front face
out = Vector((0, -slope.z, slope.y))      # the front face's normal (toward -Y and up)
L = (TOP - FB).length


def at(x, s, o=0.0):
    """A point on the front face: x across, s along the slope from the bottom edge, o out of the face."""
    return Vector((x, 0, 0)) + FB + slope * s + out * o


bm = bmesh.new()
uv = bm.loops.layers.uv.new("UVMap")


def quad(pts, mat, uvs=None):
    f = bm.faces.new([bm.verts.new(p) for p in pts])
    f.material_index = mat
    for loop, t in zip(f.loops, uvs or [(0, 0), (1, 0), (1, 1), (0, 1)]):
        loop[uv].uv = t
    return f


def prism(profile, x0, x1, mat):
    """Extrude a convex profile (list of (y, z), counter-clockwise seen from +X) from x0 to x1."""
    a = [bm.verts.new((x0, y, z)) for y, z in profile]
    b = [bm.verts.new((x1, y, z)) for y, z in profile]
    faces = [bm.faces.new(list(reversed(a))), bm.faces.new(b)]
    n = len(profile)
    for i in range(n):
        j = (i + 1) % n
        faces.append(bm.faces.new((a[i], a[j], b[j], b[i])))
    for f in faces:
        f.material_index = mat
    return faces


# Body: the wedge, its edges softened with a small bevel.
body = prism([(FB.y, FB.z), (BB.y, BB.z), (TOP.y, TOP.z)], -W / 2, W / 2, 0)
bmesh.ops.recalc_face_normals(bm, faces=body)
edges = list({e for f in body for e in f.edges})
bmesh.ops.bevel(bm, geom=edges, offset=.0012, segments=2, affect='EDGES', profile=.5)

# Two lips that hold the card: thin bars along the bottom and top of the front face.
for s0 in (0, L - LIP):
    p = [at(0, s0), at(0, s0, .0018), at(0, s0 + LIP, .0018), at(0, s0 + LIP)]
    f = prism([(v.y, v.z) for v in p], -W / 2 + .001, W / 2 - .001, 0)
    bmesh.ops.recalc_face_normals(bm, faces=f)

# The card, just proud of the face, between the lips. U across (left to right seen from the front), V up the slope.
x0, x1, s0, s1 = -W / 2 + CARD_IN, W / 2 - CARD_IN, LIP, L - LIP
quad([at(x0, s0, .0006), at(x1, s0, .0006), at(x1, s1, .0006), at(x0, s1, .0006)], 1)

me = bpy.data.meshes.new("SM_NameTag")
bm.to_mesh(me)
bm.free()
me.materials.append(M["Holder"])
me.materials.append(card_mat)
ob = bpy.data.objects.new("SM_NameTag", me)
bpy.context.collection.objects.link(ob)
print("NAMETAG card %.4f x %.4f m (aspect %.2f)" % (x1 - x0, s1 - s0, (x1 - x0) / (s1 - s0)))

bpy.ops.object.select_all(action="DESELECT")
ob.select_set(True)
bpy.context.view_layer.objects.active = ob
bpy.ops.export_scene.fbx(filepath=os.path.join(OUT, "SM_NameTag.fbx"), use_selection=True, object_types={"MESH"},
                         mesh_smooth_type="FACE", apply_unit_scale=True, add_leaf_bones=False, bake_anim=False)

# Preview: a desk-ish plane, a key light from the front left, the camera a little above eye level of a seated person.
bpy.ops.mesh.primitive_plane_add(size=1.2, location=(0, .1, 0))
desk = bpy.context.object
dm = bpy.data.materials.new("Desk")
dm.use_nodes = True
dm.node_tree.nodes["Principled BSDF"].inputs["Base Color"].default_value = (.25, .16, .09, 1)
desk.data.materials.append(dm)
bpy.ops.object.light_add(type="AREA", location=(-.4, -.6, .6))
key = bpy.context.object
key.data.energy, key.data.size = 12, .6
key.rotation_euler = (math.radians(50), 0, math.radians(-35))
bpy.ops.object.camera_add(location=(.12, -.42, .2))
cam = bpy.context.object
cam.rotation_euler = (math.radians(70), 0, math.radians(15))
cam.data.lens = 50
sc = bpy.context.scene
sc.camera = cam
sc.world = bpy.data.worlds.new("W")
sc.world.color = (.02, .02, .025)
sc.render.engine = "CYCLES"
sc.cycles.samples = 64
sc.render.resolution_x, sc.render.resolution_y = 1280, 720
sc.render.filepath = os.path.join(OUT, "preview.png")
bpy.ops.render.render(write_still=True)
