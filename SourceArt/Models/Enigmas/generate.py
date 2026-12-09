"""Enigma props: painted pictures in frames, an easel with paint tubes, and a keypad wall safe.
Run:  Blender --background --factory-startup --python generate.py
Outputs SM_Enigma_*.fbx (metres, front faces -Y, pivot at the bottom centre, wall pieces have their back at y=0), Enigmas.blend and previews."""
import math, os, bpy
from mathutils import Vector
OUT = os.path.dirname(os.path.abspath(__file__)); ART = os.path.join(OUT, 'art')
for o in list(bpy.data.objects): bpy.data.objects.remove(o)
MATS = {}
def mat(name, col, rough=.5, metal=0, emit=0):
    if name in MATS: return MATS[name]
    m = bpy.data.materials.new('M_Enigma_' + name); m.use_nodes = True
    b = m.node_tree.nodes['Principled BSDF']; b.inputs['Base Color'].default_value = (*col, 1); b.inputs['Roughness'].default_value = rough; b.inputs['Metallic'].default_value = metal
    if emit: b.inputs['Emission Color'].default_value = (*col, 1); b.inputs['Emission Strength'].default_value = emit
    MATS[name] = m; return m
def picture(name):
    if name in MATS: return MATS[name]
    m = mat(name, (1, 1, 1), .55); n = m.node_tree.nodes.new('ShaderNodeTexImage'); n.image = bpy.data.images.load(f'{ART}/T_Enigma_{name}.png')
    m.node_tree.links.new(n.outputs['Color'], m.node_tree.nodes['Principled BSDF'].inputs['Base Color']); return m
hexc = lambda h: tuple(((int(h[i:i+2], 16)/255)**2.2) for i in (0, 2, 4))
WOOD = mat('FrameWood', (.10, .045, .02), .35); GOLD = mat('FrameGold', (.55, .36, .10), .35, .9); BLACK = mat('FrameBlack', (.015, .015, .017), .4)
PINE = mat('Pine', (.42, .25, .11), .55); BRASS = mat('Brass', (.6, .42, .14), .3, 1); STEEL = mat('SafeSteel', (.10, .115, .13), .42, .8); DARK = mat('SafeDark', (.02, .022, .026), .5, .3)
KEY = mat('Key', (.6, .6, .58), .5); LED = mat('Led', (.9, .12, .05), .4, 0, 3); CAP = mat('Cap', (.02, .02, .02), .4); FOIL = mat('Foil', (.75, .75, .76), .3, 1); INK = mat('Ink', (.01, .01, .012), .6); LABEL = mat('TubeLabel', (.85, .83, .77), .6)
parts = []
def add(o, m, bevel=0):
    if m: o.data.materials.clear(); o.data.materials.append(m)
    if bevel:
        md = o.modifiers.new('b', 'BEVEL'); md.width = bevel; md.segments = 3; md.limit_method = 'ANGLE'
    parts.append(o); return o
def box(x, y, z, sx, sy, sz, m, bevel=.002, rot=(0, 0, 0)):
    bpy.ops.mesh.primitive_cube_add(size=1, location=(x, y, z), rotation=rot); o = bpy.context.object; o.scale = (sx, sy, sz)
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True); return add(o, m, bevel)
def cyl(x, y, z, r, d, m, rot=(0, 0, 0), bevel=.001, v=32):
    bpy.ops.mesh.primitive_cylinder_add(radius=r, depth=d, location=(x, y, z), rotation=rot, vertices=v); return add(bpy.context.object, m, bevel)
def text(s, x, y, z, size, m, rot=(math.pi/2, 0, 0), ex=.0006):
    bpy.ops.object.text_add(location=(x, y, z), rotation=rot); o = bpy.context.object; o.data.body = s; o.data.size = size; o.data.extrude = ex; o.data.align_x = 'CENTER'; o.data.align_y = 'CENTER'
    bpy.ops.object.convert(target='MESH'); return add(bpy.context.object, m)
def canvas(x, y, z, w, h, name, tilt=0):
    me = bpy.data.meshes.new(name); me.from_pydata([(-w/2, 0, -h/2), (w/2, 0, -h/2), (w/2, 0, h/2), (-w/2, 0, h/2)], [], [(0, 1, 2, 3)])
    uv = me.uv_layers.new(); [setattr(uv.data[i], 'uv', c) for i, c in enumerate([(0, 0), (1, 0), (1, 1), (0, 1)])]
    o = bpy.data.objects.new(name, me); bpy.context.collection.objects.link(o); o.location = (x, y, z); o.rotation_euler = (tilt, 0, 0); return add(o, picture(name))
def finish(name):
    global parts
    bpy.ops.object.select_all(action='DESELECT')
    for o in parts:
        o.select_set(True); bpy.context.view_layer.objects.active = o
        for md in list(o.modifiers): bpy.ops.object.modifier_apply(modifier=md.name)
    for o in parts: # one uv layer name, so joining keeps the picture
        if o.data.uv_layers: o.data.uv_layers[0].name = 'UVMap'
    bpy.context.view_layer.objects.active = parts[0]; bpy.ops.object.join(); o = bpy.context.object; o.name = 'SM_Enigma_' + name; o.data.name = o.name
    bpy.context.scene.cursor.location = (0, 0, 0); bpy.ops.object.origin_set(type='ORIGIN_CURSOR'); bpy.ops.object.transform_apply(location=False, rotation=True, scale=True); parts = []
    bpy.ops.export_scene.fbx(filepath=f'{OUT}/SM_Enigma_{name}.fbx', use_selection=True, object_types={'MESH'}, mesh_smooth_type='FACE', axis_forward='-Z', axis_up='Y', apply_unit_scale=True)
    return o
def framed(name, w, h, m, inner=None, fw=.045):
    d = .03; Z = h/2 + fw
    box(0, -.008, Z, w+.01, .012, h+.01, BLACK, 0); canvas(0, -.0165, Z, w, h, name)
    for s in (-1, 1):
        box(s*(w/2+fw/2), -d/2, Z, fw, d, h+2*fw, m, .006); box(0, -d/2, Z+s*(h/2+fw/2), w, d, fw, m, .006)
        if inner: box(s*(w/2-.003), -.019, Z, .008, .012, h, inner, .002); box(0, -.019, Z+s*(h/2-.003), w, .012, .008, inner, .002)
    return finish('Painting_' + name)
P = {}
for s in ('Winter', 'Spring', 'Summer', 'Autumn'): P[s] = framed(s, .5, .4, WOOD, GOLD)
P['Night'] = framed('Night', 1.2, .8, BLACK, None, .03); P['Upside'] = framed('Upside', .8, .6, BLACK, None, .03)
P['Fire'] = framed('Fire', .48, .6, GOLD, WOOD, .04); P['Wall'] = framed('Wall', .48, .6, GOLD, WOOD, .04)
# wall safe: letters W S S A engraved over the display say which painting comes first
box(0, -.07, .2, .40, .14, .40, STEEL, .012); box(0, -.143, .2, .345, .012, .345, DARK, .008); box(0, -.15, .2, .335, .012, .335, STEEL, .008)
box(-.055, -.158, .305, .15, .006, .045, DARK, .003)
for i, c in enumerate('WSSA'):
    x = -.105 + i*.034; text(c, x, -.1575, .347, .022, BRASS); text('-', x, -.1617, .305, .03, LED)
for i, c in enumerate('123456789*0#'):
    x = -.105 + (i % 3)*.05; z = .245 - (i//3)*.044; box(x, -.159, z, .04, .012, .034, KEY, .003); text(c, x, -.1655, z, .02, INK)
cyl(.095, -.165, .2, .045, .02, BRASS, (math.pi/2, 0, 0), .003); box(.095, -.18, .2, .13, .018, .022, BRASS, .006)
for z in (.09, .31): cyl(.178, -.15, z, .012, .06, STEEL)
P['Safe'] = finish('Safe')
# easel and balloon canvas
tilt = math.radians(-10)
for s in (-1, 1): box(s*.21, 0, .78, .035, .022, 1.58, PINE, .003, (tilt, s*math.radians(-6), 0))
box(0, .26, .74, .035, .022, 1.54, PINE, .003, (math.radians(13), 0, 0)); box(0, -.035, .74, .62, .09, .025, PINE, .004); box(0, .115, 1.42, .34, .022, .05, PINE, .003, (tilt, 0, 0))
cz = .755 + .33; cy = -.028 + .05
box(0, cy+.012, cz, .54, .022, .66, LABEL, .002, (tilt, 0, 0)); canvas(0, cy-.0002-.0005, cz, .54, .66, 'Easel', tilt)
P['Easel'] = finish('Easel')
# paint tubes in a box, shuffled; the first letters in the balloon's order spell CANVAS
TUBES = [('VIOLET', '7a3fb0'), ('AZURE', '2f7fe0'), ('SAGE', '8aa67e'), ('CRIMSON', 'c0182e'), ('NUTMEG', '7a4a24'), ('AMBER', 'f0a51e')]
w = .42; dd = .24
box(0, 0, .006, w, dd, .012, PINE, .002)
for s in (-1, 1): box(s*(w/2-.005), 0, .02, .01, dd, .04, PINE, .002); box(0, s*(dd/2-.005), .02, w-.02, .01, .04, PINE, .002)
for i, (n, c) in enumerate(TUBES):
    x = -.165 + i*.066; m = mat('Tube_' + n.title(), hexc(c), .4)
    bpy.ops.mesh.primitive_cylinder_add(radius=.024, depth=.13, location=(x, .01, .034), rotation=(math.pi/2, 0, 0), vertices=32); o = bpy.context.object
    for v in o.data.vertices: v.co.y *= 1 - .72*max(0, (v.co.z*-1 + .065)/.13) if False else 1
    add(o, FOIL, .002); o.scale = (1, .75, 1)
    for part, l, y in ((LABEL, .07, .0), (m, .03, .048)):
        bpy.ops.mesh.primitive_cylinder_add(radius=.0245, depth=l, location=(x, y, .034), rotation=(math.pi/2, 0, 0), vertices=32); q = bpy.context.object; q.scale = (1, .75, 1); add(q, part)
    box(x, .077, .034, .05, .008, .012, FOIL, .002); cyl(x, -.07, .034, .011, .03, CAP, (math.pi/2, 0, 0))
    text(n, x, 0, .0535, .0122, INK, (0, 0, math.pi/2), .0004)
P['Paints'] = finish('PaintBox')

# ---- previews
sc = bpy.context.scene; sc.render.engine = 'CYCLES'; sc.cycles.samples = 48; sc.cycles.use_denoising = True
sc.render.resolution_x, sc.render.resolution_y = 1280, 720; sc.view_settings.view_transform = 'AgX'
try:
    pr = bpy.context.preferences.addons['cycles'].preferences; pr.compute_device_type = 'METAL'; pr.get_devices(); [setattr(d, 'use', True) for d in pr.devices]; sc.cycles.device = 'GPU'
except Exception as e: print(e)
wallm = mat('PreviewWall', (.42, .46, .44), .9); floor = mat('PreviewFloor', (.05, .08, .11), .9)
bpy.ops.mesh.primitive_plane_add(size=12, location=(0, .0, 3), rotation=(math.pi/2, 0, 0)); bpy.context.object.data.materials.append(wallm); wallo = bpy.context.object
bpy.ops.mesh.primitive_plane_add(size=12); bpy.context.object.data.materials.append(floor)
bpy.ops.mesh.primitive_cube_add(size=1); table = bpy.context.object; table.data.materials.append(PINE)
w_ = bpy.data.worlds.new('w'); sc.world = w_; w_.use_nodes = True; w_.node_tree.nodes['Background'].inputs[0].default_value = (.6, .75, .85, 1); w_.node_tree.nodes['Background'].inputs[1].default_value = .35
bpy.ops.object.light_add(type='AREA', location=(-.8, -1.6, 3.0)); l = bpy.context.object; l.data.energy = 70; l.data.size = 1.4; l.rotation_euler = (Vector((0, 0, 1.4)) - l.location).to_track_quat('-Z', 'Y').to_euler()
cam = bpy.data.objects.new('cam', bpy.data.cameras.new('cam')); bpy.context.collection.objects.link(cam); sc.camera = cam
def shot(name, place, frm, to, lens=40, tbl=None):
    for k, o in P.items(): o.hide_render = k not in place
    for k, v in place.items(): P[k].location = v[:3]; P[k].rotation_euler = (0, 0, v[3] if len(v) > 3 else 0)
    table.hide_render = tbl is None
    if tbl: table.location = tbl[0]; table.scale = tbl[1]
    cam.location = frm; cam.rotation_euler = (Vector(to) - cam.location).to_track_quat('-Z', 'Y').to_euler(); cam.data.lens = lens
    sc.render.filepath = f'{OUT}/preview_{name}.png'; bpy.ops.render.render(write_still=True)
shot('1_seasons', {'Summer': (-.95, 0, 1.45), 'Winter': (-.3, 0, 1.45), 'Autumn': (.35, 0, 1.45), 'Spring': (1.0, 0, 1.45), 'Safe': (0, 0, .85)}, (-.25, -2.6, 1.55), (.02, 0, 1.38), 34)
shot('1b_safe', {'Safe': (0, 0, 1.2)}, (-.25, -.95, 1.5), (0, -.1, 1.4), 50)
shot('2_paints', {'Easel': (-.35, -.9, 0, .2), 'Paints': (.48, -1.1, .72, -.15)}, (.15, -2.55, 1.45), (.02, -.9, .98), 34, ((.48, -1.08, .36), (.62, .45, .72)))
shot('2b_tubes', {'Paints': (0, -1, .72)}, (0, -1.32, 1.22), (0, -1, .74), 48, ((0, -1, .36), (.9, .6, .72)))
shot('3_firewall', {'Fire': (-.32, 0, 1.3), 'Wall': (.32, 0, 1.3)}, (-.2, -1.75, 1.6), (0, 0, 1.63), 40)
shot('4_night', {'Night': (0, 0, 1.25)}, (.2, -1.9, 1.65), (0, 0, 1.66), 40)
shot('5_upside', {'Upside': (0, 0, 1.35)}, (-.15, -1.4, 1.65), (0, 0, 1.68), 40)
bpy.ops.wm.save_as_mainfile(filepath=f'{OUT}/Enigmas.blend')
