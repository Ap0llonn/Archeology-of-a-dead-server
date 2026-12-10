"""Server room hum that fades with distance and is muffled by walls and closed doors.

Run it in the open editor (Output Log, Cmd box set to Python, or the console):
    py "SourceArt/Sounds/server_room_audio.py"
It can be run again. It:
  1. creates or updates /Game/Sounds/Computer/ATT_ServerRoom (distance falloff, air absorption, occlusion),
  2. points S_ServerRoom at it,
  3. in MainOffice, turns off the per-actor attenuation override on every AmbientSound that plays
     S_ServerRoom, so the asset above is used, then saves the map.
The old override was a box with almost no falloff, which is why the hum switched on and off at its edge.
The box size of that override is kept: full volume inside the room, then a long fade outside it.
"""
import unreal

MAP = "/Game/Maps/MainOffice"
SOUND = "/Game/Sounds/Computer/S_ServerRoom"
ATT_DIR, ATT_NAME = "/Game/Sounds/Computer", "ATT_ServerRoom"

FALLOFF = 1400.0        # cm past the room's box over which the hum fades to silence
OCCLUDED_VOLUME = 0.35  # volume kept behind a wall or a closed door
OCCLUDED_LPF = 700.0    # Hz: a wall lets only the low rumble through
OCCLUSION_BLEND = 0.35  # s: smooth change when a door opens or you step past a doorway

assets = unreal.EditorAssetLibrary
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
sound = unreal.load_asset(SOUND)


def server_room_sounds():
    found = []
    for actor in actors.get_all_level_actors():
        if isinstance(actor, unreal.AmbientSound):
            comp = actor.get_editor_property("audio_component")
            if comp and comp.get_editor_property("sound") == sound:
                found.append((actor, comp))
    return found


def build_settings(old):
    s = unreal.SoundAttenuationSettings()
    s.set_editor_property("attenuate", True)
    s.set_editor_property("spatialize", True)
    # Shape: keep the box Sam sized to the room, if there was one.
    if old is not None and old.get_editor_property("attenuation_shape") == unreal.AttenuationShape.BOX:
        extents = old.get_editor_property("attenuation_shape_extents")
        s.set_editor_property("attenuation_shape", unreal.AttenuationShape.BOX)
        s.set_editor_property("attenuation_shape_extents", extents)
        inner = max(extents.x, extents.y, extents.z)
    else:
        inner = 500.0
        s.set_editor_property("attenuation_shape", unreal.AttenuationShape.SPHERE)
        s.set_editor_property("attenuation_shape_extents", unreal.Vector(inner, 0, 0))
    s.set_editor_property("falloff_distance", FALLOFF)
    # Natural sound: steep at first, long quiet tail, like a real room heard down a hallway.
    s.set_editor_property("distance_algorithm", unreal.AttenuationDistanceModel.NATURAL_SOUND)
    # Air absorption: the far-away hum loses its hiss and keeps its rumble.
    s.set_editor_property("attenuate_with_lpf", True)
    s.set_editor_property("lpf_radius_min", inner)
    s.set_editor_property("lpf_radius_max", inner + FALLOFF)
    s.set_editor_property("lpf_frequency_at_min", 20000.0)
    s.set_editor_property("lpf_frequency_at_max", 2500.0)
    # Occlusion: a trace from the player to the sound; walls and closed doors muffle it.
    s.set_editor_property("enable_occlusion", True)
    s.set_editor_property("occlusion_trace_channel", unreal.CollisionChannel.ECC_VISIBILITY)
    s.set_editor_property("use_complex_collision_for_occlusion", True)
    s.set_editor_property("occlusion_low_pass_filter_frequency", OCCLUDED_LPF)
    s.set_editor_property("occlusion_volume_attenuation", OCCLUDED_VOLUME)
    s.set_editor_property("occlusion_interpolation_time", OCCLUSION_BLEND)
    return s


def run():
    if unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world().get_name() != "MainOffice":
        levels.load_level(MAP)
    found = server_room_sounds()
    if not found:
        unreal.log_error(f"No AmbientSound plays {SOUND} in {MAP}: nothing changed.")
        return
    old = None
    for actor, comp in found:
        if comp.get_editor_property("override_attenuation"):
            old = comp.get_editor_property("attenuation_overrides")
            unreal.log(f"{actor.get_actor_label()}: old override shape "
                       f"{old.get_editor_property('attenuation_shape')}, extents "
                       f"{old.get_editor_property('attenuation_shape_extents')}, falloff "
                       f"{old.get_editor_property('falloff_distance')}")
            break

    path = f"{ATT_DIR}/{ATT_NAME}"
    att = unreal.load_asset(path) if assets.does_asset_exist(path) else \
        unreal.AssetToolsHelpers.get_asset_tools().create_asset(ATT_NAME, ATT_DIR, unreal.SoundAttenuation, unreal.SoundAttenuationFactory())
    att.set_editor_property("attenuation", build_settings(old))
    assets.save_loaded_asset(att)

    sound.set_editor_property("attenuation_settings", att)
    assets.save_loaded_asset(sound)

    for actor, comp in found:
        actor.modify()
        comp.modify()
        comp.set_editor_property("override_attenuation", False)
        comp.set_editor_property("attenuation_settings", att)
        unreal.log(f"{actor.get_actor_label()} now uses {ATT_NAME}")
    unreal.log_warning(f"SERVER ROOM AUDIO: {len(found)} sound(s) updated, map saved: {levels.save_current_level()}")


# Launched headless (Unreal closed): wait for the editor to finish starting, run, then quit.
#   UnrealEditor <uproject> -RenderOffscreen -EnablePlugins=PythonScriptPlugin -ExecCmds="py <this file>"
if "-ExecCmds" in unreal.SystemLibrary.get_command_line():
    ticks = 0

    def on_tick(_):
        global ticks
        ticks += 1
        if ticks != 30:
            return
        unreal.unregister_slate_post_tick_callback(handle)
        try:
            run()
        except Exception:
            import traceback
            unreal.log_error(traceback.format_exc())
        unreal.SystemLibrary.quit_editor()

    handle = unreal.register_slate_post_tick_callback(on_tick)
else:
    run()
