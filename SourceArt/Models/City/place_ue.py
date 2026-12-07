"""Put the city outside the windows of /Game/Maps/MainOffice and save. Safe to rerun: replaces its own actors.

Editor closed: UnrealEditor-Cmd <project>.uproject -ExecCmds="py <this file>" -RenderOffscreen
"""
import unreal

TAG, MAP, DST = "CityView", "/Game/Maps/MainOffice", "/Game/Model3D/City/"
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
w = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
if not w or w.get_path_name().split(".")[0] != MAP:
    les.load_level(MAP)
for a in eas.get_all_level_actors():
    if a.actor_has_tag(TAG):
        eas.destroy_actor(a)


def put(mesh, label, loc=(0, 0, 0), scale=(1, 1, 1)):
    a = eas.spawn_actor_from_object(unreal.load_asset(mesh), unreal.Vector(*loc))
    a.set_actor_label(label)
    a.set_actor_scale3d(unreal.Vector(*scale))
    a.tags = [TAG]
    a.set_folder_path("CityView")
    c = a.static_mesh_component
    c.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
    return c


for n in ("Buildings", "Skyline"):
    c = put(f"{DST}SM_City_{n}", "City_" + n)
    # scenery only: no shadows (it would block the sun coming through the windows), no ray tracing or Lumen cost
    for p, v in (("cast_shadow", False), ("visible_in_ray_tracing", False), ("affect_dynamic_indirect_lighting", False),
                 ("affect_distance_field_lighting", False), ("can_ever_affect_navigation", False)):
        c.set_editor_property(p, v)
    c.set_collision_profile_name("NoCollision")     # after the edits above, which reset it

# The template's 80 m grey floor stays as collision but is no longer drawn
for a in eas.get_all_level_actors():
    if a.get_actor_label() == "Floor" and isinstance(a, unreal.StaticMeshActor):
        a.static_mesh_component.set_editor_property("visible", False)
        a.static_mesh_component.set_editor_property("hidden_in_game", True)
        break
else:
    unreal.log_error("no Floor actor")
# 09:30 sun, matching the shift
for a in eas.get_all_level_actors():
    if isinstance(a, unreal.DirectionalLight):
        a.set_actor_rotation(unreal.Rotator(0, -30, -115), False)
if __name__ == "__main__" and not globals().get("DRY") and not les.save_current_level():
    unreal.log_error("could not save " + MAP)
