"""Put the CatSensor feeder in the break room of /Game/Maps/MainOffice and save.
Safe to rerun: it replaces the actor it placed before (tag CatFeederSet).

With the editor closed:
    UnrealEditor <project>.uproject -RenderOffscreen -EnablePlugins=PythonScriptPlugin -ExecCmds="py <this file>"
"""
import unreal

MAP = "/Game/Maps/MainOffice"
TAG = "CatFeederSet"
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
ticks = 0


def place():
    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    if not world or world.get_path_name().split(".")[0] != MAP:
        les.load_level(MAP)
    for a in eas.get_all_level_actors():
        if a.actor_has_tag(TAG):
            eas.destroy_actor(a)
    # Break room: west wall at x=-386, south wall at y=-188, door near x=-200.
    # The feeder faces +Y at yaw 0; yaw -90 turns its steps east, back to the west wall.
    mesh = unreal.load_asset("/Game/Model3D/CatFeeder/SM_CatFeeder")
    a = eas.spawn_actor_from_object(mesh, unreal.Vector(-360, -135, 0), unreal.Rotator(0, 0, -90))
    a.set_actor_label("CatFeeder_CatSensor")
    a.tags = [TAG]
    a.set_folder_path("BreakRoom")
    ok = les.save_current_level()
    unreal.log_warning("CATFEEDER placed at %s saved=%s" % (a.get_actor_location(), ok))


def on_tick(_):
    global ticks
    ticks += 1
    if ticks == 30:
        try:
            place()
        finally:
            unreal.unregister_slate_post_tick_callback(handle)
            unreal.SystemLibrary.quit_editor()


handle = unreal.register_slate_post_tick_callback(on_tick)
