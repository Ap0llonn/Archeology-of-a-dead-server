"""Places the story's notes, signs and passwords in MainOffice. Safe to run again: it replaces what it placed before.
Run with rendering and the editor closed (the pythonscript commandlet can't spawn actors):
    UnrealEditor <uproject> -RenderOffscreen -EnablePlugins=PythonScriptPlugin -ExecCmds="py <this file>"
Set STORY_SHOTS=<folder> to also take screenshots.
"""
import os
import re
import traceback

import unreal

HERE = os.path.dirname(os.path.abspath(__file__))
SHOTS = os.environ.get('STORY_SHOTS')
ASSETS = '/Game/World/Story'
V = unreal.Vector
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
lib = unreal.EditorAssetLibrary

PASSWORDS = {'Computer.Alex': 'liftoff', 'Computer.Ludovick': 'hello', 'Computer.William': 'Hello-BCL', 'Computer.Nicolas': 'awake'}

# label, location, rotation (pitch, yaw, roll), name, text: at most 4 lines of 18 characters, or it gets cut off.
# Roll 90 hangs a note up, facing yaw + 90. Roll 0 lays it flat, with the text running along yaw.
NOTES = [
    ('Legacy', V(-412, -893, 128), (0, 0, 90), 'Note on the old server', "This one.\nDON'T TOUCH.\nDon't even dust it.\n- Dave"),
    ('Lunch', V(25, 48, 138), (0, 90, 90), "Ludovick's note", "DROP TABLE thief;\nNext time I run it.\nLeave my lunch!\n- Ludovick"),
    ('Dan', V(-948, -85, 75.4), (0, 90, 0), "Dan's old note", "June 12, 2009\nRay's last day. Ask\nwhere the code is\nBEFORE the cake"),
]

# The label on each rack: location, yaw it faces, server, asset tag. inv-new01's tag is its password.
LABEL_Z = 150
FRONT_ROW = [(-412, 'legacy01', '0001'), (-352, 'dns-01', '1120'), (-293, 'dns-02', '1121'), (-233, 'db01', '1804'), (-173, 'db02', '1805'),
    (-113, 'web-01', '2210'), (-53, 'inv-new01', '4207'), (7, 'cache-01', '3316'), (67, 'cache-02', '3317')]
BACK_ROW = [(67, 'crm-db-01', '2745'), (7, 'files-01', '2950'), (-53, 'mail-01', '1402'), (-113, 'backup-01', '2951'), (-173, '(empty)', '0000')]
LABELS = [(V(x, -891.5, LABEL_Z), 90, name, number) for x, name, number in FRONT_ROW] + \
    [(V(x, -766.5, LABEL_Z), -90, name, number) for x, name, number in BACK_ROW]

# name, image, width, height, centre, facing
SIGNS = [
    ('Whiteboard', 150, 90, V(-511.5, -806, 151), V(-1, 0, 0)),
    ('VlanMap', 80, 60, V(-320, -505.5, 160), V(0, -1, 0)),
    ('Calendar', 45, 60, V(-115, -187.5, 160), V(0, 1, 0)),
    ('OutageSign', 60, 40, V(-60, -505.5, 160), V(0, -1, 0)),
]


def sign_material(name):
    path = '%s/M_%s' % (ASSETS, name)
    tools = unreal.AssetToolsHelpers.get_asset_tools()
    task = unreal.AssetImportTask()
    for key, value in {'filename': '%s/T_%s.png' % (HERE, name), 'destination_path': ASSETS, 'automated': True, 'save': True, 'replace_existing': True}.items():
        task.set_editor_property(key, value)
    tools.import_asset_tasks([task])
    texture = unreal.load_asset('%s/T_%s' % (ASSETS, name))
    assert texture, name
    if lib.does_asset_exist(path):
        return unreal.load_asset(path)
    material = tools.create_asset('M_' + name, ASSETS, unreal.Material, unreal.MaterialFactoryNew())
    edit = unreal.MaterialEditingLibrary
    sample = edit.create_material_expression(material, unreal.MaterialExpressionTextureSample, -400, 0)
    sample.set_editor_property('texture', texture)
    edit.connect_material_property(sample, 'RGB', unreal.MaterialProperty.MP_BASE_COLOR)
    rough = edit.create_material_expression(material, unreal.MaterialExpressionConstant, -400, 300)
    rough.set_editor_property('r', 0.6)
    edit.connect_material_property(rough, '', unreal.MaterialProperty.MP_ROUGHNESS)
    edit.recompile_material(material)
    lib.save_loaded_asset(material)
    return material


def keep(actor, label):
    actor.set_actor_label(label)
    actor.tags = list(actor.tags) + ['StoryClues']
    actor.set_folder_path('Story')


def build():
    levels.load_level('/Game/Maps/MainOffice')
    template = None
    for actor in actors.get_all_level_actors():
        if actor.actor_has_tag('StoryClues'):
            actors.destroy_actor(actor)
    found = set()
    for actor in actors.get_all_level_actors():
        kind = actor.get_class().get_name()
        if actor.get_actor_label() == 'BP_PostIt':
            template = actor
        if 'ComputerScreen' in kind:
            system = actor.get_component_by_class(unreal.OperatingSystemComponent)
            computer = system.get_editor_property('ComputerId').export_text().split('"')[1]
            if computer in PASSWORDS:
                system.set_editor_property('LoginPassword', PASSWORDS[computer])
                found.add(computer)
    assert found == set(PASSWORDS), found
    for label, location, (pitch, yaw, roll), name, text in NOTES:
        note = actors.duplicate_actor(template)
        note.set_actor_location_and_rotation(location, unreal.Rotator(pitch=pitch, yaw=yaw, roll=roll), False, False)
        keep(note, 'Note_' + label)
        note.set_editor_property('PostItText', text)
        item = note.get_editor_property('InventoryItem')
        raw = item.export_text()
        assert '"DanPassword"' in raw, raw
        raw = raw.replace('"DanPassword"', '"Note%s"' % label)
        raw = re.sub(r'(Displayname_\w+=)NSLOCTEXT\(.*?"\),Desc', lambda m: m.group(1) + '"%s",Desc' % name, raw)
        raw = re.sub(r'(Description_\w+=)NSLOCTEXT\(.*?"\),Icon', lambda m: m.group(1) + '"A handwritten note",Icon', raw)
        item.import_text(raw)
        note.set_editor_property('InventoryItem', item)
        unreal.log_warning('NOTE %s %s' % (label, note.get_editor_property('InventoryItem').export_text()[:150]))
    for location, yaw, name, number in LABELS:
        label = actors.spawn_actor_from_class(unreal.TextRenderActor, location, unreal.Rotator(pitch=0, yaw=yaw, roll=0))
        text = label.text_render
        text.set_text('%s<br>BCL-%s' % (name, number))
        text.set_world_size(5.0)
        text.set_horizontal_alignment(unreal.HorizTextAligment.EHTA_CENTER)
        text.set_vertical_alignment(unreal.VerticalTextAligment.EVRTA_TEXT_CENTER)
        text.set_text_render_color(unreal.Color(255, 255, 255, 255))
        text.set_editor_property('cast_shadow', False)
        keep(label, 'Label_' + name)
    plane = unreal.load_asset('/Engine/BasicShapes/Plane')
    for name, width, height, location, facing in SIGNS:
        right = unreal.MathLibrary.cross_vector_vector(V(0, 0, 1), unreal.MathLibrary.negate_vector(facing))
        sign = actors.spawn_actor_from_class(unreal.StaticMeshActor, location, unreal.MathLibrary.make_rot_from_zx(facing, right))
        sign.set_actor_scale3d(V(width / 100, height / 100, 1))
        mesh = sign.static_mesh_component
        mesh.set_static_mesh(plane)
        mesh.set_material(0, sign_material(name))
        mesh.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
        keep(sign, 'Sign_' + name)
    unreal.log_warning('SAVED %s' % levels.save_current_level())


VIEWS = [  # name, camera, target
    ('whiteboard', V(-660, -806, 160), V(-506, -806, 151)), ('calendar', V(-115, -60, 165), V(-115, -188, 160)), ('calendar_far', V(-200, 60, 165), V(-150, -188, 150)),
    ('label_new', V(-53, -810, 165), V(-53, -892, 150)), ('label_row', V(-20, -790, 165), V(-120, -892, 150)), ('label_back', V(-53, -860, 165), V(-53, -766, 150)),
    ('label_legacy', V(-412, -810, 165), V(-412, -892, 142)), ('fridge', V(-70, 70, 160), V(25, 72, 150)), ('alex', V(-800, -125, 140), V(-855, -95, 75)),
]
ticks = 0
busy = False  # importing a texture runs editor ticks inside build()
camera = None
target = None


def on_tick(_):
    global ticks, busy, camera, target
    if busy:
        return
    ticks += 1
    try:
        if ticks == 60:
            busy = True
            build()
            busy = False
            if not SHOTS:
                raise SystemExit
            target = unreal.RenderingLibrary.create_render_target2d(unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world(), 960, 540, unreal.TextureRenderTargetFormat.RTF_RGBA8)
            camera = actors.spawn_actor_from_class(unreal.SceneCapture2D, V(0, 0, 0))
            c = camera.capture_component2d
            c.texture_target = target
            c.capture_source = unreal.SceneCaptureSource.SCS_FINAL_COLOR_LDR
            c.set_editor_property('fov_angle', 75)
            unreal.SystemLibrary.execute_console_command(None, 'r.TextureStreaming 0')
            c.set_editor_property('always_persist_rendering_state', True)
        if ticks > 100:
            step, phase = divmod(ticks - 101, 50)
            if step >= len(VIEWS):
                raise SystemExit
            name, at, look = VIEWS[step]
            if phase == 0:
                camera.set_actor_location_and_rotation(at, unreal.MathLibrary.find_look_at_rotation(at, look), False, True)
            if phase == 45:
                camera.capture_component2d.capture_scene()
                unreal.RenderingLibrary.export_render_target(camera, target, SHOTS, name + '.png')
    except SystemExit:
        unreal.unregister_slate_post_tick_callback(handle)
        unreal.SystemLibrary.quit_editor()
    except Exception:
        unreal.log_error(traceback.format_exc())
        unreal.unregister_slate_post_tick_callback(handle)
        unreal.SystemLibrary.quit_editor()


handle = unreal.register_slate_post_tick_callback(on_tick)
