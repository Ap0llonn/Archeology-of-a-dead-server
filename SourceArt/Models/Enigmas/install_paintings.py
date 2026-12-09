"""Puts Sam's picked paintings in the game: imports them, hangs them in MainOffice, sets the two passwords they give and Jeremy's hint mail.
Touches nothing else, and is safe to run again. Run with the editor closed:
    UnrealEditor <uproject> -RenderOffscreen -EnablePlugins=PythonScriptPlugin -ExecCmds="py <this file>"
Set ENIGMA_SHOTS=<folder> to also take screenshots.
The city (Night) is Nicolas's password, the abstract (Upside) is Ludovick's. Fire and Wall are a joke: decoration only.
"""
import json
import os
import re
import traceback

import unreal

HERE = os.path.dirname(os.path.abspath(__file__))
SHOTS = os.environ.get('ENIGMA_SHOTS')
DST = '/Game/World/Story/Paintings'
V = unreal.Vector
P = unreal.MaterialProperty
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
tools = unreal.AssetToolsHelpers.get_asset_tools()
edit = unreal.MaterialEditingLibrary
lib = unreal.EditorAssetLibrary

PASSWORDS = {'Computer.Ludovick': 'hello', 'Computer.Nicolas': 'awake'}
MAIL_LINES = {
    'Ludovick': "it's your painting in the hallway. You hung it upside down, by the way.",
    'Nicolas': 'the painting of the city, near the printer. Take a few steps back and look at the windows.',
}
FRAMES = {'FrameWood': ((.10, .045, .02), .35, 0), 'FrameGold': ((.55, .36, .10), .35, .9), 'FrameBlack': ((.015, .015, .017), .4, 0)}
GLOW = .12
# name, bottom centre, yaw (0 faces +Y, 90 faces -X, 180 faces -Y)
PAINTINGS = [
    ('Night', V(-402.5, 243, 115), 90),
    ('Upside', V(-50, -204.5, 125), 180),
    ('Fire', V(-425, -487.5, 120), 0),
    ('Wall', V(-362, -487.5, 120), 0),
]


def run_import(path, options=None):
    task = unreal.AssetImportTask()
    for key, value in {'filename': path, 'destination_path': DST, 'automated': True, 'save': True, 'replace_existing': True}.items():
        task.set_editor_property(key, value)
    if options:
        task.set_editor_property('options', options)
    tools.import_asset_tasks([task])


def material(name):
    path = '%s/M_Enigma_%s' % (DST, name)
    if lib.does_asset_exist(path):
        return unreal.load_asset(path)
    m = tools.create_asset('M_Enigma_' + name, DST, unreal.Material, unreal.MaterialFactoryNew())
    rough, metal = .55, 0
    if name in FRAMES:
        colour, rough, metal = FRAMES[name]
        e = edit.create_material_expression(m, unreal.MaterialExpressionConstant3Vector, -400, 0)
        e.set_editor_property('constant', unreal.LinearColor(*colour, 1))
        edit.connect_material_property(e, '', P.MP_BASE_COLOR)
    else:
        run_import('%s/art/T_Enigma_%s.png' % (HERE, name))
        e = edit.create_material_expression(m, unreal.MaterialExpressionTextureSample, -400, 0)
        e.set_editor_property('texture', unreal.load_asset('%s/T_Enigma_%s' % (DST, name)))
        edit.connect_material_property(e, 'RGB', P.MP_BASE_COLOR)
        if name == 'Night':  # hangs in a dark corner, so its windows glow a little
            glow = edit.create_material_expression(m, unreal.MaterialExpressionMultiply, -200, 450)
            glow.set_editor_property('const_b', GLOW)
            edit.connect_material_expressions(e, 'RGB', glow, 'A')
            edit.connect_material_property(glow, '', P.MP_EMISSIVE_COLOR)
    for value, prop, y in ((rough, P.MP_ROUGHNESS, 300), (metal, P.MP_METALLIC, 150)):
        e = edit.create_material_expression(m, unreal.MaterialExpressionConstant, -400, y)
        e.set_editor_property('r', value)
        edit.connect_material_property(e, '', prop)
    edit.recompile_material(m)
    lib.save_loaded_asset(m)
    return m


def mesh(name):
    asset = 'SM_Enigma_Painting_' + name
    options = unreal.FbxImportUI()
    for key, value in {'import_mesh': True, 'import_as_skeletal': False, 'import_materials': False, 'import_textures': False, 'import_animations': False,
            'mesh_type_to_import': unreal.FBXImportType.FBXIT_STATIC_MESH}.items():
        options.set_editor_property(key, value)
    options.static_mesh_import_data.set_editor_property('combine_meshes', True)
    options.static_mesh_import_data.set_editor_property('auto_generate_collision', True)
    run_import('%s/%s.fbx' % (HERE, asset), options)
    m = unreal.load_asset('%s/%s' % (DST, asset))
    for i, slot in enumerate(m.static_materials):
        m.set_material(i, material(str(slot.material_slot_name).replace('M_Enigma_', '')))
        unreal.log_warning('SLOT %s %s' % (name, slot.material_slot_name))
    lib.save_loaded_asset(m)
    unreal.log_warning('SIZE %s %s' % (name, m.get_bounds().box_extent))
    return m


def fix_mail():
    path = '/Game/Features/Computers/DT_Mails'
    table = unreal.load_asset(path)
    text = unreal.DataTableFunctionLibrary.export_data_table_to_json_string(table)
    rows = json.loads(text[0] if isinstance(text, tuple) else text)
    row = [r for r in rows if r['Name'] == 'Jeremy_Audit'][0]
    for person, hint in MAIL_LINES.items():  # an exported body has its line breaks escaped
        row['Body'], count = re.subn(r'(- %s: ).*?(?=\\n|\n)' % person, lambda m: m.group(1) + hint, row['Body'])
        assert count == 1, person
    assert unreal.DataTableFunctionLibrary.fill_data_table_from_json_string(table, json.dumps(rows, ensure_ascii=True))
    assert len(unreal.DataTableFunctionLibrary.get_data_table_row_names(table)) == len(rows)
    assert lib.save_asset(path, only_if_is_dirty=False)


def build():
    levels.load_level('/Game/Maps/MainOffice')
    found = set()
    for actor in actors.get_all_level_actors():
        if actor.actor_has_tag('StoryPaintings'):
            actors.destroy_actor(actor)
        elif 'ComputerScreen' in actor.get_class().get_name():
            system = actor.get_component_by_class(unreal.OperatingSystemComponent)
            computer = system.get_editor_property('ComputerId').export_text().split('"')[1]
            if computer in PASSWORDS:
                system.set_editor_property('LoginPassword', PASSWORDS[computer])
                found.add(computer)
    assert found == set(PASSWORDS), found
    for name, location, yaw in PAINTINGS:
        actor = actors.spawn_actor_from_class(unreal.StaticMeshActor, location, unreal.Rotator(pitch=0, yaw=yaw, roll=0))
        actor.static_mesh_component.set_static_mesh(mesh(name))
        actor.set_actor_label('Painting_' + name)
        actor.tags = ['StoryPaintings']
        actor.set_folder_path('Story')
    fix_mail()
    unreal.log_warning('SAVED %s' % levels.save_current_level())


VIEWS = [  # name, camera, target
    ('night', V(-590, 243, 165), V(-402, 243, 155)), ('night_far', V(-780, 100, 165), V(-402, 230, 150)),
    ('upside', V(-70, -340, 165), V(-50, -204, 157)), ('upside_far', V(-250, -380, 165), V(-50, -204, 150)),
    ('firewall', V(-380, -340, 165), V(-390, -488, 155)), ('firewall_far', V(-150, -300, 165), V(-390, -488, 150)),
]
ticks = 0
busy = False
camera = target = None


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
            target = unreal.RenderingLibrary.create_render_target2d(unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world(), 1280, 720, unreal.TextureRenderTargetFormat.RTF_RGBA8)
            camera = actors.spawn_actor_from_class(unreal.SceneCapture2D, V(0, 0, 0))
            c = camera.capture_component2d
            c.texture_target = target
            c.capture_source = unreal.SceneCaptureSource.SCS_FINAL_COLOR_LDR
            c.set_editor_property('fov_angle', 80)
            unreal.SystemLibrary.execute_console_command(None, 'r.TextureStreaming 0')
            c.set_editor_property('always_persist_rendering_state', True)
        if ticks > 160:
            step, phase = divmod(ticks - 161, 50)
            if step >= len(VIEWS):
                raise SystemExit
            name, at, look = VIEWS[step]
            if phase == 0:
                camera.set_actor_location_and_rotation(at, unreal.MathLibrary.find_look_at_rotation(at, look), False, True)
            if phase == 45:
                camera.capture_component2d.capture_scene()
                unreal.RenderingLibrary.export_render_target(camera, target, SHOTS, name + '.png')
    except BaseException as error:
        if not isinstance(error, SystemExit):
            unreal.log_error(traceback.format_exc())
        unreal.unregister_slate_post_tick_callback(handle)
        unreal.SystemLibrary.quit_editor()


handle = unreal.register_slate_post_tick_callback(on_tick)
