"""Hang the two clocks in /Game/Maps/MainOffice and save it. Safe to rerun: replaces its own clocks.

Editor closed: UnrealEditor-Cmd <project>.uproject -ExecCmds="py <this file>" -RenderOffscreen
"""
import unreal

TAG, MAP = "WallClockSet", "/Game/Maps/MainOffice"
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
ues = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
w = ues.get_editor_world()
if not w or w.get_path_name().split(".")[0] != MAP:
    les.load_level(MAP)
for a in eas.get_all_level_actors():
    if a.actor_has_tag(TAG):
        eas.destroy_actor(a)
cls = unreal.EditorAssetLibrary.load_blueprint_class("/Game/World/Components/BP_WallClock")
# label, spot on the wall, yaw (clock faces +Y at yaw 0)
for label, spot, yaw in (("WallClock_Office", (-400, 100, 215), 90), ("WallClock_BreakRoom", (-343, 388, 215), 180)):
    c = eas.spawn_actor_from_class(cls, unreal.Vector(*spot), unreal.Rotator(0, 0, yaw))
    c.set_actor_label(label)
    c.tags = [TAG]
    c.set_folder_path("Clocks")
if not les.save_current_level():
    unreal.log_error("could not save " + MAP)
