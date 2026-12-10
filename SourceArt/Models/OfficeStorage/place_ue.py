"""Swap the two white blockout cubes on the office wall behind the desks (x = -400,
office side) for storage cabinets that open, and dress their tops. Saves /Game/Maps/MainOffice.
Safe to rerun: it replaces the cabinets it placed before (actors tagged OfficeStorageSet). What is on top of
them is only placed if it isn't there yet, because Sam has moved it around since.
Run blueprints_ue.py first, and SourceArt/Story/place_cabinet_story.py after, to fill the new cabinets.

Also removes the five empty SM_Printer_* actors (no mesh) that sat on the left cube.

Spawning needs the real editor, not the pythonscript commandlet. With the editor
closed: UnrealEditor <project>.uproject -ExecCmds="py <this file>" -RenderOffscreen
"""
import unreal

DST = "/Game/Model3D/OfficeStorage/SM_OfficeStorage_"
TAG = "OfficeStorageSet"
MAP = "/Game/Maps/MainOffice"
FOLDER = "OfficeStorage"
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
if not world or world.get_path_name().split(".")[0] != MAP:   # reloading would drop unsaved edits
    les.load_level(MAP)

removed = []
dressed = False
for a in eas.get_all_level_actors():
    label = a.get_actor_label()
    if a.actor_has_tag(TAG):
        if label.startswith(("OfficeStorage_Credenza", "OfficeStorage_Cabinet")):
            eas.destroy_actor(a)
        else:
            dressed = True
        continue
    if not isinstance(a, unreal.StaticMeshActor):
        continue
    sm = a.static_mesh_component.static_mesh
    l = a.get_actor_location()
    blockout = sm and sm.get_name() == "Cube" and abs(l.x + 426) < 5 and l.z < 60 \
        and a.static_mesh_component.get_editor_property("visible")
    empty_printer = label.startswith("SM_Printer_") and sm is None
    if blockout or empty_printer:
        removed.append(label)
        eas.destroy_actor(a)
unreal.log_warning("OfficeStorage removed: " + ", ".join(removed))


def cabinet(name, x, y, yaw=90.0):
    bp = unreal.load_asset("/Game/World/Components/BP_OfficeCabinet_" + name)
    a = eas.spawn_actor_from_class(bp.generated_class(), unreal.Vector(x, y, 0), unreal.Rotator(0, 0, yaw))
    a.set_actor_label("OfficeStorage_Cabinet_" + name)
    a.tags = [TAG]
    a.set_folder_path(FOLDER)


def put(name, x, y, z=0.0, yaw=90.0):
    asset = unreal.load_asset(DST + name)
    a = eas.spawn_actor_from_object(asset, unreal.Vector(x, y, z), unreal.Rotator(0, 0, yaw))
    a.set_actor_label("OfficeStorage_" + name)
    a.tags = [TAG]
    a.set_folder_path(FOLDER)
    return a


# Meshes face +Y at yaw 0, so yaw 90 faces the room (-X). Wall face at x = -400;
# cabinets are 52 cm deep with the back on the wall.
TOP = 82.5
# left cabinet (seen from the desks): files + doors + drawers, printer corner
cabinet("Files", -426, -27)
# right cabinet, under the night city painting: keep everything below ~110 cm
cabinet("Doors", -426, 244)
if not dressed:
    put("Printer", -425, -20, TOP, 90)
    put("ReamStack", -428, 34, TOP, 96)
    put("PaperBox", -417, -150, 0, 84)          # spare case on the floor, past the cabinet end
    put("LetterTray", -424, 178, TOP, 88)
    put("PaperPile", -432, 238, TOP, 101)
    put("Binders", -424, 300, TOP, 90)

if not les.save_current_level():
    unreal.log_error("could not save " + MAP)
