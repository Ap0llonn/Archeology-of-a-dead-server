"""Furnish the break room in /Game/Maps/MainOffice and save it. Safe to rerun:
it replaces whatever it placed before (actors tagged BreakRoomSet).

Spawning needs the real editor, not the pythonscript commandlet. With the editor
closed: UnrealEditor-Cmd <project>.uproject -ExecCmds="py <this file>" -RenderOffscreen
"""
import unreal

DST = "/Game/Model3D/BreakRoom/SM_BreakRoom_"
TAG = "BreakRoomSet"
MAP = "/Game/Maps/MainOffice"
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
if not world or world.get_path_name().split(".")[0] != MAP:   # reloading would drop unsaved edits
    les.load_level(MAP)

for a in eas.get_all_level_actors():
    if a.actor_has_tag(TAG):
        eas.destroy_actor(a)

# Hide (don't delete) the six grey kitchen blockout cubes inside the room
for a in eas.get_all_level_actors():
    if isinstance(a, unreal.StaticMeshActor):
        sm = a.static_mesh_component.static_mesh
        l = a.get_actor_bounds(False)[0]
        if sm and sm.get_name() == "Cube" and l.x > -380 and l.y > -180:
            a.set_actor_hidden_in_game(True)
            a.static_mesh_component.set_editor_property("visible", False)
            a.set_actor_enable_collision(False)
            a.static_mesh_component.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
            a.set_folder_path("BreakRoom/Blockout_hidden")


def put(mesh, x, y, z=0, yaw=0, label=None, folder="BreakRoom"):
    asset = unreal.load_asset(mesh if mesh.startswith("/") else DST + mesh)
    a = eas.spawn_actor_from_object(asset, unreal.Vector(x, y, z), unreal.Rotator(0, 0, yaw))
    a.set_actor_label(label or asset.get_name())
    a.tags = [TAG]
    a.set_folder_path(folder)
    return a


# Meshes face +Y at yaw 0. Yaw 90 faces west (-X), 180 faces south, -90 faces east.
E_, N_, W_, S_ = 98, 386, -386, -188          # inner wall faces
put("CounterSink_276", E_ - 31, N_ - 138, 0, 90)
put("WallCabinet_276", E_, N_ - 138, 150, 90)
put("Counter_134", E_ - 62 - 67, N_ - 31, 0, 180)
put("WallCabinet_163", E_ - 33 - 81.5, N_, 150, 180)
put("Microwave", E_ - 25, N_ - 85, 90, 90)
put("CoffeeMaker", -10, N_ - 22, 90, 180)
put("Fridge", E_ - 38, 70, 0, 90)
put("VendingMachine", E_ - 42, -28, 0, 90)
put("TrashBin", E_ - 25, -105)
put("Table", -215, 95, 0, 90)
for x, y, yaw in ((-283, 55, -94), (-281, 135, -86), (-147, 53, 88), (-128, 140, 112)):
    put("Chair", x, y, 0, yaw)
for k, y in (("Mars", -60), ("Kitten", 40), ("Yellowstone", 140), ("Kepler16b", 240)):
    put("Poster_" + k, W_, y, 165, -90)
put("Poster_WeCanDoIt", -343, S_, 165, 0)
put("Poster_LooseLips", -50, S_, 165, 0)
for x, y, z, n in ((-30, N_ - 25, 90, "Mug"), (-60, N_ - 30, 90, "Mug"), (-215, 120, 74.5, "Plant"), (-205, 60, 74.5, "Mug")):
    put("/Game/Model3D/DeskProps/SM_DeskProp_" + n, x, y, z)
# ceiling light: copy of an office one
for a in eas.get_all_level_actors():
    if a.get_actor_label() == "SM_Office_FluorescentLight3":
        c = eas.duplicate_actor(a, offset=unreal.Vector(690, 110, 0))
        c.set_actor_label("BreakRoom_FluorescentLight")
        c.tags = [TAG]
        c.set_folder_path("BreakRoom")
        break
# corridor side, above each door
put("Sign_BreakRoom", -200, -204, 248, 180, folder="Signs")
put("Sign_ServerRoom", -200, -488, 248, 0, folder="Signs")

if not les.save_current_level():
    unreal.log_error("could not save " + MAP)
