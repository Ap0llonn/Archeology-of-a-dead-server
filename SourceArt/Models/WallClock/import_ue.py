"""Import the wall clock into /Game/Model3D/WallClock and build BP_WallClock (editor closed):

    UnrealEditor-Cmd <project>.uproject -run=pythonscript \
        -script=SourceArt/Models/WallClock/import_ue.py -EnablePlugins=PythonScriptPlugin
"""
import json
import os

import unreal
from editor_toolset.toolsets.blueprint import BlueprintTools as BT

SRC = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), "SourceArt/Models/WallClock")
DST, SND = "/Game/Model3D/WallClock", "/Game/Sounds/Ambiences"
tools = unreal.AssetToolsHelpers.get_asset_tools()
mel, eal = unreal.MaterialEditingLibrary, unreal.EditorAssetLibrary
P = unreal.MaterialProperty


def task(file, dst, name, options=None):
    t = unreal.AssetImportTask()
    t.filename, t.destination_path, t.destination_name = os.path.join(SRC, file), dst, name
    t.automated = t.replace_existing = True
    t.save = False
    if options:
        t.options = options
    tools.import_asset_tasks([t])
    return unreal.load_asset(f"{dst}/{name}")


def asset(name, dst, cls, factory):
    path = f"{dst}/{name}"
    return unreal.load_asset(path) if eal.does_asset_exist(path) else tools.create_asset(name, dst, cls, factory)


for n, (c, metal, rough) in json.load(open(os.path.join(SRC, "materials.json"))).items():
    m = asset("M_WallClock_" + n, DST, unreal.Material, unreal.MaterialFactoryNew())
    mel.delete_all_material_expressions(m)
    e = mel.create_material_expression(m, unreal.MaterialExpressionConstant3Vector, -400, 0)
    e.set_editor_property("constant", unreal.LinearColor(*c, 1))
    mel.connect_material_property(e, "", P.MP_BASE_COLOR)
    e = mel.create_material_expression(m, unreal.MaterialExpressionConstant, -400, 200)
    e.set_editor_property("r", rough)
    mel.connect_material_property(e, "", P.MP_ROUGHNESS)
    mel.recompile_material(m)
    eal.save_loaded_asset(m)

meshes = {}
for part in ("Body", "HourHand", "MinuteHand"):
    n = "SM_WallClock_" + part
    ui = unreal.FbxImportUI()
    ui.import_mesh, ui.import_materials, ui.import_textures, ui.import_as_skeletal = True, False, False, False
    ui.mesh_type_to_import = unreal.FBXImportType.FBXIT_STATIC_MESH
    d = ui.static_mesh_import_data
    d.combine_meshes, d.auto_generate_collision = True, part == "Body"
    d.normal_import_method = unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS
    sm = meshes[part] = task(n + ".fbx", DST, n, ui)
    for i, s in enumerate(sm.static_materials):
        sm.set_material(i, unreal.load_asset(f"{DST}/{s.material_slot_name}"))
    eal.save_loaded_asset(sm)
    b = sm.get_bounding_box()
    unreal.log_warning(f"CK {n} {b.min} {b.max} {[str(s.material_slot_name) for s in sm.static_materials]}")

wave = task("S_Clock_Loop.wav", SND, "S_Clock_Loop")
wave.set_editor_property("looping", True)
wave.set_editor_property("virtualization_mode", unreal.VirtualizationMode.PLAY_WHEN_SILENT)  # both clocks stay in step
eal.save_loaded_asset(wave)

att = asset("ATT_WallClock", SND, unreal.SoundAttenuation, unreal.SoundAttenuationFactory())
a = att.get_editor_property("attenuation")
a.set_editor_property("distance_algorithm", unreal.AttenuationDistanceModel.LINEAR)
a.set_editor_property("attenuation_shape", unreal.AttenuationShape.SPHERE)
a.set_editor_property("attenuation_shape_extents", unreal.Vector(200, 0, 0))
a.set_editor_property("falloff_distance", 1000.0)
att.set_editor_property("attenuation", a)
eal.save_loaded_asset(att)

BP = "/Game/World/Components/BP_WallClock"
if eal.does_asset_exist(BP):
    raise RuntimeError("BP_WallClock already exists; delete it first to rebuild it")
bp = BT.create("/Game/World/Components", "BP_WallClock", unreal.Actor.static_class())
sds = unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem)
lib = unreal.SubobjectDataBlueprintFunctionLibrary
root = sds.k2_gather_subobject_data_for_blueprint(bp)[0]


def add(parent, cls, name):
    h, why = sds.add_new_subobject(unreal.AddNewSubobjectParams(parent_handle=parent, new_class=cls, blueprint_context=bp))
    sds.rename_subobject(h, unreal.Text(name))
    return h, lib.get_object(lib.get_data(h))


scene = None
for name, part, pitch in (("Body", "Body", 0), ("HourHand", "HourHand", -227.0), ("MinuteHand", "MinuteHand", -204.0)):
    h, c = add(scene or root, unreal.StaticMeshComponent, name)
    if scene is None:
        sds.make_new_scene_root(root, h, bp)
        scene = next(x for x in sds.k2_gather_subobject_data_for_blueprint(bp)
                     if lib.get_object(lib.get_data(x)) and lib.get_object(lib.get_data(x)).get_name().startswith("Body"))
        c = lib.get_object(lib.get_data(scene))
    c.set_editor_property("static_mesh", meshes[part])
    c.set_editor_property("relative_rotation", unreal.Rotator(roll=0, pitch=pitch, yaw=0))  # 07:34, shift start
    if part != "Body":
        c.set_editor_property("mobility", unreal.ComponentMobility.MOVABLE)
        c.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
_, au = add(scene, unreal.AudioComponent, "TickSound")
au.set_editor_property("sound", wave)
au.set_editor_property("attenuation_settings", att)
au.set_editor_property("volume_multiplier", 0.5)
au.set_editor_property("relative_location", unreal.Vector(0, 5, 0))
BT.compile_blueprint(bp)

# Event Tick: read the shift clock, turn both hands (negative pitch is clockwise from the front)
g = BT.get_graph(bp, "EventGraph")
ed = unreal.BlueprintGraphEditor.get_graph_editor(g)


def pin(node, name, out=False):
    info = BT._get_node_info(node)
    for p in (info.output_pins if out else info.input_pins):
        if str(p.name).lower() == name.lower():
            return p.pin_id
    raise RuntimeError(f"no pin {name} on {node.get_name()}")


def node(t, x, y):
    return BT.create_node(g, t, unreal.IntPoint(x, y))


for n in BT.find_nodes(g):      # the three default event stubs
    BT.delete_node(n)
tick = node("AddEvent|EventTick", 0, 0)
sub = node("WorldSubsystems|GetShiftClockSubsystem", 0, 220)
now = node("ShiftClock|GetMinuteOfDay", 250, 220)
BT.connect_pins(pin(sub, "ReturnValue", True), pin(now, "self"))
flt = node("Math|Conversions|ToFloat(Integer)", 480, 220)
BT.connect_pins(pin(now, "ReturnValue", True), pin(flt, "InInt"))
prev = pin(tick, "then", True)
for k, (hand, turn) in enumerate((("HourHand", "-720"), ("MinuteHand", "-8640"))):   # degrees in 24 h
    y = k * 420
    deg = node("Math|Float|MapRangeUnclamped", 700, 200 + y)
    for pn, v in (("InRangeA", "0"), ("InRangeB", "1440"), ("OutRangeA", "0"), ("OutRangeB", turn)):
        BT.set_pin_value(pin(deg, pn), v)
    BT.connect_pins(pin(flt, "ReturnValue", True), pin(deg, "Value"))
    rot = node("Math|Rotator|MakeRotator", 950, 200 + y)
    BT.connect_pins(pin(deg, "ReturnValue", True), pin(rot, "Pitch"))
    get = ed.add_get_member_variable_node(hand)
    get.set_node_pos(unreal.IntPoint(950, 90 + y))
    st = BT.create_node(g, "Transformation|SetRelativeRotation", unreal.IntPoint(1250, y),
                        unreal.SceneComponent.static_class())
    BT.connect_pins(pin(get, hand, True), pin(st, "self"))
    BT.connect_pins(pin(rot, "ReturnValue", True), pin(st, "NewRotation"))
    BT.connect_pins(prev, pin(st, "execute"))
    prev = pin(st, "then", True)

cdo = BT.get_default_object(bp)
t = cdo.get_editor_property("primary_actor_tick")
t.set_editor_property("tick_interval", 0.25)
t.set_editor_property("start_with_tick_enabled", True)
cdo.set_editor_property("primary_actor_tick", t)
BT.compile_blueprint(bp, True)
eal.save_loaded_asset(bp)
unreal.log_warning("CK graph " + BT.read_graph_dsl(g).replace("\n", " / "))
unreal.log_warning(f"CK tick {BT.get_default_object(bp).get_editor_property('primary_actor_tick').get_editor_property('tick_interval')}")
