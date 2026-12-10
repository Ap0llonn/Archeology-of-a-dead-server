"""Sound polish: computer hum and login, tension music, door sounds at the door. Safe to run again.

With the editor closed:
UnrealEditor-Cmd <project>.uproject -run=pythonscript -script=SourceArt/Sounds/Polish/import_ue.py -EnablePlugins=PythonScriptPlugin -unattended -nullrhi

1. Imports S_ComputerHum (loop) and S_ComputerLogin into /Game/Sounds/Computer, S_TensionDrone (loop) into
   /Game/Sounds/Music. The hum gets ATT_ComputerHum: heard only near a desk, duller with distance.
   UOperatingSystemComponent and UTensionMusicSubsystem load these by path.
2. BP_WoodDoor: the open and close sounds played at (0, 0, 0), the middle of the map, because nothing fed their
   Location. They now play at the door, with ATT_Drawer, like the locked rattle.
3. Logs what the footsteps and the office ambience are set to, to check they work.
"""
import os
import unreal
from editor_toolset.toolsets.blueprint import BlueprintTools as BT

HERE = os.path.dirname(os.path.abspath(__file__))
eal = unreal.EditorAssetLibrary


def log(msg):
    unreal.log_warning("POLISH " + str(msg))


# 1. sounds -----------------------------------------------------------------
def import_wav(name, dst, looping):
    t = unreal.AssetImportTask()
    t.filename, t.destination_path, t.destination_name = os.path.join(HERE, name + ".wav"), dst, name
    t.automated = t.replace_existing = True
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([t])
    w = unreal.load_asset(f"{dst}/{name}")
    w.set_editor_property("looping", looping)
    return w


sfx_class = unreal.load_asset("/Game/Sounds/Drawer/S_Drawer_Locked").get_editor_property("sound_class_object")
music_class = unreal.load_asset("/Game/Features/MainMenu/S_MenuMusic").get_editor_property("sound_class_object")

att_path = "/Game/Sounds/Computer/ATT_ComputerHum"
att = unreal.load_asset(att_path) if eal.does_asset_exist(att_path) else unreal.AssetToolsHelpers.get_asset_tools().create_asset(
    "ATT_ComputerHum", "/Game/Sounds/Computer", unreal.SoundAttenuation, unreal.SoundAttenuationFactory())
s = att.get_editor_property("attenuation")
s.set_editor_property("attenuate", True)
s.set_editor_property("spatialize", True)
s.set_editor_property("distance_algorithm", unreal.AttenuationDistanceModel.NATURAL_SOUND)
s.set_editor_property("attenuation_shape", unreal.AttenuationShape.SPHERE)
s.set_editor_property("attenuation_shape_extents", unreal.Vector(60.0, 0.0, 0.0))  # full volume right at the desk
s.set_editor_property("falloff_distance", 650.0)
s.set_editor_property("attenuate_with_lpf", True)
s.set_editor_property("lpf_radius_min", 150.0)
s.set_editor_property("lpf_radius_max", 650.0)
s.set_editor_property("lpf_frequency_at_min", 20000.0)
s.set_editor_property("lpf_frequency_at_max", 2500.0)
att.set_editor_property("attenuation", s)
eal.save_loaded_asset(att, False)

hum = import_wav("S_ComputerHum", "/Game/Sounds/Computer", True)
login = import_wav("S_ComputerLogin", "/Game/Sounds/Computer", False)
drone = import_wav("S_TensionDrone", "/Game/Sounds/Music", True)
hum.set_editor_property("attenuation_settings", att)
for w, cls in ((hum, sfx_class), (login, sfx_class), (drone, music_class)):
    w.set_editor_property("sound_class_object", cls)
    eal.save_loaded_asset(w, False)
    log(f"{w.get_name()} {w.get_editor_property('duration'):.2f}s looping={w.get_editor_property('looping')} class={cls.get_name() if cls else None}")


# helpers -------------------------------------------------------------------
def pin(node, name, out=False):
    info = BT._get_node_info(node)
    for p in (info.output_pins if out else info.input_pins):
        if str(p.name).lower() == name.lower():
            return p.pin_id
    raise RuntimeError(f"no pin {name} on {node.get_name()}")


def linked(node, name, out=False):
    info = BT._get_node_info(node)
    for p in (info.output_pins if out else info.input_pins):
        if str(p.name).lower() == name.lower():
            return [c.node for c in p.connected_pins]
    return []


# 2. door -------------------------------------------------------------------
door_att = unreal.load_asset("/Game/Sounds/Drawer/ATT_Drawer")
for path in ("/Game/Sounds/Ambiences/S_DoorOpen", "/Game/Sounds/Ambiences/S_DoorClosing"):
    w = unreal.load_asset(path)
    log(f"{w.get_name()} was att={w.get_editor_property('attenuation_settings')} class={w.get_editor_property('sound_class_object')}")
    w.set_editor_property("attenuation_settings", door_att)
    if not w.get_editor_property("sound_class_object"):
        w.set_editor_property("sound_class_object", sfx_class)
    eal.save_loaded_asset(w, False)

door = unreal.load_asset("/Game/World/Components/BP_WoodDoor")
fixed = 0
for g in BT.list_graphs(door):
    for n in BT.find_nodes(g):
        title = str(n.get_node_title())
        try:
            sound = str(BT.get_pin_value(pin(n, "Sound")))
        except Exception:
            continue
        if "S_DoorOpen" not in sound and "S_DoorClosing" not in sound:
            continue
        log(f"door node {n.get_name()} '{title}' sound={sound}")
        try:
            loc_pin = pin(n, "Location")
        except RuntimeError:
            raise RuntimeError(f"{n.get_name()} has no Location pin ('{title}'): replace it with PlaySoundAtLocation by hand")
        if linked(n, "Location"):
            log("  already has a location")
            continue
        p = n.get_node_pos()
        loc = BT.create_node(g, "Transformation|GetActorLocation", unreal.IntPoint(p.x - 260, p.y + 160))
        BT.connect_pins(pin(loc, "ReturnValue", True), loc_pin)
        fixed += 1
BT.compile_blueprint(door, True)
if not eal.save_loaded_asset(door, False):
    raise RuntimeError("could not save BP_WoodDoor")
log(f"BP_WoodDoor: {fixed} door sounds now play at the door")


# 3. report -----------------------------------------------------------------
player = unreal.load_asset("/Game/Core/Player/BP_Player")
sds = unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem)
lib = unreal.SubobjectDataBlueprintFunctionLibrary
comps = [lib.get_object(lib.get_data(h)) for h in sds.k2_gather_subobject_data_for_blueprint(player)]
log(f"BP_Player components: {[c.get_class().get_name() for c in comps if c]}")
for path in ("/Game/Sounds/Ambiences/S_OfficeAmbience", "/Game/Sounds/Footsteps/S_Footstep_Carpet_01",
             "/Game/Sounds/Computer/S_ServerRoom"):
    w = unreal.load_asset(path)
    log(f"{w.get_name()} {w.get_editor_property('duration'):.2f}s vol={w.get_editor_property('volume')} "
        f"att={w.get_editor_property('attenuation_settings')} class={w.get_editor_property('sound_class_object')}")
log("done")
