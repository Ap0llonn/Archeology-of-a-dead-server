"""Build /Game/Maps/MainMenu from scratch and save it. Run import_ue.py first.

Spawning needs the real editor, not the pythonscript commandlet. With the editor
closed: UnrealEditor-Cmd <project>.uproject -ExecCmds="py <this file>" -RenderOffscreen

The aisle runs along +X, racks on both sides, a door at the far end.
"""
import unreal

F, ARCH, RACK = "/Game/Features/MainMenu/", "/Game/World/Architecture/", "/Game/Model3D/ServerRack/"
MAP = "/Game/Maps/MainMenu"
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
ues = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
if unreal.EditorAssetLibrary.does_asset_exist(MAP):
    les.load_level(MAP)
    for a in eas.get_all_level_actors():
        eas.destroy_actor(a)
else:
    les.new_level(MAP)


def rot(yaw=0, pitch=0):
    return unreal.Rotator(roll=0, pitch=pitch, yaw=yaw)


def put(mesh, x, y, z=0, yaw=0, folder="Room", mats=None):
    a = eas.spawn_actor_from_object(unreal.load_asset(mesh), unreal.Vector(x, y, z), rot(yaw))
    a.set_folder_path(folder)
    for slot, m in (mats or {}).items():
        a.static_mesh_component.set_material_by_name(slot, unreal.load_asset(m))
    return a


def spawn(cls, x, y, z, yaw=0, pitch=0, folder="Menu", label=None):
    a = eas.spawn_actor_from_class(cls, unreal.Vector(x, y, z), rot(yaw, pitch))
    a.set_folder_path(folder)
    if label:
        a.set_actor_label(label)
    return a


# ------------------------------------------------------------------- room
X0, X1, HALF, H = -200, 1000, 300, 300
floor = put("/Engine/BasicShapes/Plane", (X0 + X1) / 2, 0)
floor.set_actor_scale3d(unreal.Vector((X1 - X0) / 100, HALF * 2 / 100, 1))
floor.static_mesh_component.set_material(0, unreal.load_asset(F + "M_Menu_Floor"))
for x in range(X0, X1, 200):
    for y in range(-HALF, HALF, 200):
        put(ARCH + "SM_CeilingTile_200", x, y + 200, H)
    put(ARCH + "SM_Wall_Server_200", x, -HALF, 0, 0)            # walls show their +Y side
    put(ARCH + "SM_Wall_Server_200", x + 200, HALF, 0, 180)
for y in range(-HALF, HALF, 200):
    put(ARCH + "SM_Wall_Server_200", X0, y + 200, 0, -90)
    if y != -100:
        put(ARCH + "SM_Wall_Server_200", X1, y, 0, 90)
wall = {"MAT_Wall_Preview": ARCH + "MAT_ServerWall_Preview"}
put(ARCH + "SM_Wall_Door_200", X1, -100, 0, 90, mats=wall)
put(ARCH + "SM_DoorFrame_090", X1, -100, 0, 90)
put(ARCH + "SM_Door_090", X1 + 4, -100 + 58.5, 0, 90)
put(ARCH + "SM_AccessCardReader", X1, 65, 120, 90)
put(ARCH + "SM_EmergencyLight", X1, 0, 240, 90)
exit_ = spawn(unreal.PointLight, X1 - 30, 0, 245, folder="Lights", label="EmergencyGlow")
c = exit_.point_light_component
c.set_editor_property("mobility", unreal.ComponentMobility.MOVABLE)
c.set_intensity_units(unreal.LightUnits.LUMENS) if hasattr(c, "set_intensity_units") else None
c.set_editor_property("intensity", 260.0)
c.set_editor_property("light_color", unreal.Color(r=255, g=70, b=30, a=255))
c.set_editor_property("attenuation_radius", 450.0)

# ------------------------------------------------------------------ racks
LIVE = {"M_ServerRack_LED_Green": F + "M_Menu_LED_Green", "M_ServerRack_LED_Amber": F + "M_Menu_LED_Amber"}
DEAD = {"M_ServerRack_LED_Green": RACK + "M_ServerRack_LED_Off", "M_ServerRack_LED_Amber": RACK + "M_ServerRack_LED_Off",
        "M_ServerRack_Screen": RACK + "M_ServerRack_Plastic"}
for side, yaw in ((-1, 0), (1, 180)):
    for k in range(13):
        dead = (side, k) in ((1, 5), (-1, 9))
        put(RACK + "SM_ServerRack", 40 + 60 * k, side * 145, 0, yaw, "Racks", DEAD if dead else LIVE)
        if (side, k) in ((-1, 5), (-1, 10), (1, 7), (1, 11)):           # a few closed doors
            s = 1 if side < 0 else -1
            put(RACK + "SM_ServerRack_Door", 40 + 60 * k - 29 * s, side * 145 + 50 * s, 10.5, yaw, "Racks")

# ----------------------------------------------------------------- lights
flicker = unreal.EditorAssetLibrary.load_blueprint_class(F + "BP_FlickerLight")
# x, lumens, calm (2 = never flickers), seed
for x, lumens, calm, seed in ((90, 350, .2, 11.3), (330, 2200, -.1, 3.7), (810, 900, 0, 27.9)):
    a = spawn(flicker, x, 0, H - 2, folder="Lights", label=f"FlickerLight_{x}")
    for k, v in (("Lumens", lumens), ("Calm", calm), ("Seed", seed), ("Low", .02)):
        a.set_editor_property(k, float(v))
    a.get_component_by_class(unreal.RectLightComponent).set_editor_property("intensity", float(lumens))
tube = put(ARCH + "SM_Office_FluorescentLight", 520, 50, H - 2, 0, "Lights")      # this one is dead
tube.static_mesh_component.set_material(2, unreal.load_asset(F + "M_Menu_Tube"))
tube.static_mesh_component.set_default_custom_primitive_data_float(0, 0.0)
fog = spawn(unreal.ExponentialHeightFog, 0, 0, 0, folder="Lights")
c = fog.get_component_by_class(unreal.ExponentialHeightFogComponent)
c.set_editor_property("fog_density", .03)
c.set_editor_property("fog_inscattering_luminance", unreal.LinearColor(0, 0, 0, 1))
c.set_editor_property("enable_volumetric_fog", True)
c.set_editor_property("volumetric_fog_extinction_scale", 1.2)
pp = spawn(unreal.PostProcessVolume, 0, 0, 0, folder="Lights")
pp.set_editor_property("unbound", True)
s = pp.get_editor_property("settings")
for k, v in (("auto_exposure_min_brightness", 5.0), ("auto_exposure_max_brightness", 5.0), ("vignette_intensity", .6),
             ("bloom_intensity", .6), ("film_grain_intensity", .15), ("motion_blur_amount", 0.0)):
    s.set_editor_property("override_" + k, True)
    s.set_editor_property(k, v)
pp.set_editor_property("settings", s)

# ----------------------------------------------------- camera, sound, rules
cam = spawn(unreal.CameraActor, -45, 30, 150, yaw=-13, pitch=-2, label="MenuCamera")
cam.set_editor_property("auto_activate_for_player", unreal.AutoReceiveInput.PLAYER0)
cc = cam.camera_component
cc.set_editor_property("field_of_view", 78.0)
cc.set_editor_property("constrain_aspect_ratio", False)
for label, sound, vol in (("MenuMusic", F + "S_MenuMusic", .35), ("ServerHum", "/Game/Sounds/Computer/S_ServerRoom", .25)):
    a = spawn(unreal.AmbientSound, -45, 30, 150, label=label)
    au = a.audio_component
    au.set_editor_property("sound", unreal.load_asset(sound))
    au.set_editor_property("volume_multiplier", vol)
    au.set_editor_property("allow_spatialization", False)
    au.set_editor_property("is_ui_sound", True)
ws = ues.get_editor_world().get_world_settings()
ws.set_editor_property("default_game_mode", unreal.EditorAssetLibrary.load_blueprint_class(F + "BP_MainMenuGameMode"))
if not les.save_current_level():
    unreal.log_error("could not save " + MAP)
unreal.log_warning(f"MK placed {len(eas.get_all_level_actors())} actors")
