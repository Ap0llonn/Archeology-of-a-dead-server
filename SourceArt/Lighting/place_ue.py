"""Half-lit, empty office lighting in MainOffice: real lights under the lamps, two dead lamps, cold grade.

Run in the editor with rendering (not the pythonscript commandlet, which can't spawn actors):
    UnrealEditor <uproject> -RenderOffscreen -EnablePlugins=PythonScriptPlugin -ExecCmds="py <this file>"
Can be run again: it replaces what it placed before, then saves the map and quits.
PowerInstabilitySubsystem finds the lights by their OfficeLamp tag, so keep it.
"""
import traceback

import unreal

MAP = "/Game/Maps/MainOffice"
MATERIALS = "/Game/World/Materials"
COLOR = (0.84, 0.97, 1.0)
# Panels near these points are dead: one over the desks, one in the break room.
DEAD = [unreal.Vector(-750, -360, 301), unreal.Vector(-251, 45, 301)]

actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
materials = unreal.MaterialEditingLibrary
m_light = unreal.load_asset(MATERIALS + "/M_Light")


def lamp_material(name, strength):
    path = MATERIALS + "/" + name
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        asset = unreal.load_asset(path)
    else:
        asset = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
            name, MATERIALS, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    materials.set_material_instance_parent(asset, m_light)
    materials.set_material_instance_scalar_parameter_value(asset, "EmissiveStength", strength)
    materials.set_material_instance_vector_parameter_value(asset, "LightColor", unreal.LinearColor(*COLOR, 1))
    unreal.EditorAssetLibrary.save_loaded_asset(asset)
    return asset


def place_light(label, location, candelas):
    actor = actors.spawn_actor_from_class(unreal.RectLight, location, unreal.Rotator(pitch=-90, yaw=0, roll=0))
    actor.set_actor_label("Lamp_" + label)
    actor.tags = ["OfficeLamp", "OfficeLighting"]
    actor.set_folder_path("Lighting")
    light = actor.rect_light_component
    light.set_mobility(unreal.ComponentMobility.MOVABLE)
    for key, value in {
        "intensity_units": unreal.LightUnits.CANDELAS,
        "intensity": candelas,
        "light_color": unreal.Color(*[int(255 * c) for c in (COLOR[2], COLOR[1], COLOR[0])], 255),
        "source_width": 76.0,
        "source_height": 54.0,
        "attenuation_radius": 650.0,
        "specular_scale": 0.5,
    }.items():
        light.set_editor_property(key, value)
    c = light.get_editor_property("light_color")
    unreal.log_warning(f"LIGHT {label} rgb={c.r},{c.g},{c.b} {light.get_editor_property('intensity')}")


def place_grade():
    volume = actors.spawn_actor_from_class(unreal.PostProcessVolume, unreal.Vector(0, 0, 0))
    volume.set_actor_label("PP_Office")
    volume.tags = ["OfficeLighting"]
    volume.set_folder_path("Lighting")
    volume.set_editor_property("unbound", True)
    settings = volume.settings
    for key, value in {
        "auto_exposure_min_brightness": -0.9,
        "auto_exposure_max_brightness": 0.1,
        "color_saturation": unreal.Vector4(0.75, 0.75, 0.75, 1),
        "color_contrast": unreal.Vector4(1.07, 1.07, 1.07, 1),
        "color_gain": unreal.Vector4(0.95, 1.0, 1.04, 1),
        "vignette_intensity": 0.5,
        "film_grain_intensity": 0.15,
        "bloom_intensity": 0.35,
    }.items():
        settings.set_editor_property("override_" + key, True)
        settings.set_editor_property(key, value)
    volume.set_editor_property("settings", settings)


def build():
    levels.load_level(MAP)
    for actor in actors.get_all_level_actors():
        if actor.actor_has_tag("OfficeLighting"):
            actors.destroy_actor(actor)
    lit, dead = lamp_material("MI_Light_Cold", 2.5), lamp_material("MI_Light_Dead", 0.02)
    for actor in actors.get_all_level_actors():
        label = actor.get_actor_label()
        if isinstance(actor, unreal.DirectionalLight):
            actor.light_component.set_editor_property("intensity", 4.0)
        elif isinstance(actor, unreal.SkyLight):
            actor.light_component.set_editor_property("intensity", 0.8)
        elif isinstance(actor, unreal.VolumetricCloud):
            # Nearly invisible from inside, and about 1 ms a frame.
            actor.get_component_by_class(unreal.VolumetricCloudComponent).set_visibility(False)
        elif "Fluorescent" in label and isinstance(actor, unreal.StaticMeshActor):
            # Each ceiling fixture actor holds two panels.
            panels = [c for c in actor.get_components_by_class(unreal.StaticMeshComponent) if c.static_mesh]
            for number, mesh in enumerate(panels):
                center = unreal.SystemLibrary.get_component_bounds(mesh)[0]
                is_dead = any(center.distance(point) < 60 for point in DEAD)
                for index, material in enumerate(mesh.get_materials()):
                    if material and material.get_base_material() == m_light:
                        mesh.set_material(index, dead if is_dead else lit)
                if not is_dead:
                    place_light(f"{label}_{number}", unreal.Vector(center.x, center.y, 290), 4.5 if len(panels) > 1 else 8.0)
    place_grade()
    unreal.log_warning(f"SAVED {levels.save_current_level()}")


ticks = 0


def on_tick(_):
    global ticks
    ticks += 1
    if ticks != 60:
        return
    unreal.unregister_slate_post_tick_callback(handle)
    try:
        build()
    except Exception:
        unreal.log_error(traceback.format_exc())
    unreal.log_warning("DONE")
    unreal.SystemLibrary.quit_editor()


handle = unreal.register_slate_post_tick_callback(on_tick)
