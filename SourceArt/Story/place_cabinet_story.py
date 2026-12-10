"""Hides the items of cabinet_story.py in MainOffice's desk drawers and cabinets. Safe to run again: it replaces what
it placed before (actors tagged CabinetStory).
Run with rendering and the editor closed (the pythonscript commandlet can't spawn actors):
    UnrealEditor <uproject> -RenderOffscreen -EnablePlugins=PythonScriptPlugin -ExecCmds="py <this file>"
Run SourceArt/Models/OfficeStorage's import_ue.py, blueprints_ue.py and place_ue.py first. After moving a desk or
cabinet there is nothing to do: the items are attached to it.

Each item is a copy of BP_PostIt with another mesh. Its face shows the label, the inventory shows the text
(DocumentText). The tag In.<component> puts it in that drawer when the game starts (UOpenablePartsComponent).
"""
import os
import random
import re
import sys
import traceback

import unreal

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from cabinet_story import ITEMS

TAG = 'CabinetStory'
V = unreal.Vector
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
random.seed(7)

# Look of each item: mesh, then where its label goes on it (x, y, z in cm, y toward the reader) and its scale.
# A scale of 0.0129 fills a sticky note (7.6 cm), which is what no mesh stands for.
LOOKS = {
    'Sticky': (None, (0, 0, .06), .0129),
    'Sheet': ('Item_Sheet', (0, 0, .45), .024),
    'OldSheet': ('Item_OldSheet', (0, 0, .2), .024),
    'Slip': ('Item_Slip', (0, 0, .2), .0145),
    'Photo': ('Item_Photo', (.4, 6.2, .4), .014),
    'Envelope': ('Item_Envelope', (0, 2, 1.35), .022),
    'Card': ('Item_Card', (0, 0, .45), .026),
    'PinBox': ('Item_PinBox', (0, 0, 3.1), .0135),
    'Patch': ('Item_Patch', (.9, 2.4, .45), .0145),
    'Candy': ('Item_Candy', (0, 0, 2.65), .0155),
    'Binder': ('Item_Binder', (0, 0, 5.15), .028),
    'Clipboard': ('Item_Clipboard', (0, 0, .7), .032),
    'LightsBox': ('Item_LightsBox', (0, 0, 12.2), .031),
}

# item: (look, where)
PLACES = {
    'DanPhoto': ('Photo', 'Drawer_Top'), 'DanPin': ('PinBox', 'Drawer_Bottom'),
    # Dave's top drawer is the locked one, with the server room card: nothing else goes in it.
    'DaveTodo': ('Sticky', 'Drawer_Middle'), 'DaveReceipt': ('Slip', 'Drawer_Bottom'),
    'AlexPatch': ('Patch', 'Drawer_Top'), 'AlexProposals': ('Sheet', 'Drawer_Middle'),
    'LudovickLog': ('Sheet', 'Drawer_Top'), 'LudovickChart': ('Sheet', 'Drawer_Middle'),
    'JeremyLabels': ('Slip', 'Drawer_Top'), 'JeremyEnvelope': ('Envelope', 'Drawer_Bottom'),
    'NicolasChecklist': ('Sheet', 'Drawer_Top'), 'NicolasMemo': ('OldSheet', 'Drawer_Bottom'),
    'WilliamScript': ('Card', 'Drawer_Top'), 'WilliamCandy': ('Candy', 'Drawer_Middle'),
    'AminoWelcome': ('Card', 'Drawer_Top'),
    'RayManual': ('Binder', 'Shelf'), 'PrinterLog': ('Clipboard', 'SmallDrawer_1'),
    'RayCard': ('Card', 'ShelfLeft'), 'XmasLights': ('LightsBox', 'FloorRight'),
}

# Where each place is, relative to its desk or cabinet (both open toward +Y).
SPOTS = {
    'Drawer_Top': V(-42.4, 12, 53.4), 'Drawer_Middle': V(-42.4, 12, 38.6), 'Drawer_Bottom': V(-42.4, 3, 7.3),
    'SmallDrawer_1': V(66.2, 3, 62.7), 'Shelf': V(5.9, 8, 43.05), 'ShelfLeft': V(-45, 10, 43.05), 'FloorRight': V(45, 10, 8.05),
}
DRAWERS = ('Drawer_Top', 'Drawer_Middle', 'Drawer_Bottom', 'SmallDrawer_1')
CABINETS = {'CabinetFiles': 'BP_OfficeCabinet_Files_C', 'CabinetDoors': 'BP_OfficeCabinet_Doors_C'}


# When an item is picked up, the player's StartInspection gives it the camera's transform, so its face has to look
# along its own -X, with the top of the page toward +Z. FACE turns a page lying flat (face up, top toward -Y) that way.
M = unreal.MathLibrary
FACE = unreal.Transform(rotation=M.make_rotation_from_axes(V(0, 1, 0), V(0, 0, -1), V(-1, 0, 0)))


def face_camera(component, x=0, y=0, z=0, scale=1):
    flat = unreal.Transform(V(x, y, z), component.get_editor_property('relative_rotation'), V(scale, scale, scale))
    turned = M.compose_transforms(flat, FACE)
    # Not set_editor_property: that makes the actor build its components again, and this one would be a dead copy.
    component.set_relative_location_and_rotation(turned.translation, turned.rotation.rotator(), False, False)
    component.set_relative_scale3d(turned.scale3d)


def find_owners():
    """{owner: the desk or cabinet}. A desk belongs to the station whose screen is nearest."""
    desks, screens, owners = [], {}, {}
    for actor in actors.get_all_level_actors():
        kind = actor.get_class().get_name()
        if kind == 'BP_Office_Desk_C':
            desks.append(actor)
        elif 'BP_ComputerScreen' in kind:
            system = actor.get_component_by_class(unreal.OperatingSystemComponent)
            computer = system.get_editor_property('ComputerId').export_text().split('"')[1]
            screens[computer.replace('Computer.', '')] = actor
        for owner, cabinet in CABINETS.items():
            if kind == cabinet:
                owners[owner] = actor
    for owner, screen in screens.items():
        owners[owner] = min(desks, key=lambda desk: desk.get_distance_to(screen))
    assert len(set(owners.values())) == len(owners) == 10, {k: v.get_actor_label() for k, v in owners.items()}
    return owners


def place(template, furniture, key, name, description, label, text):
    look, spot = PLACES[key]
    item = actors.duplicate_actor(template)
    yaw = furniture.get_actor_rotation().yaw + random.uniform(-7, 7)
    flat = unreal.Transform(furniture.get_actor_transform().transform_location(SPOTS[spot]), unreal.Rotator(pitch=0, yaw=yaw, roll=0))
    lying = M.compose_transforms(M.invert_transform(FACE), flat)
    item.set_actor_location_and_rotation(lying.translation, lying.rotation.rotator(), False, False)
    item.set_actor_label('Story_' + key)
    item.set_folder_path('Story/Drawers')
    item.tags = [TAG] + (['In.' + spot] if spot in DRAWERS else [])
    item.attach_to_actor(furniture, '', unreal.AttachmentRule.KEEP_WORLD, unreal.AttachmentRule.KEEP_WORLD, unreal.AttachmentRule.KEEP_WORLD, False)
    item.set_editor_property('PostItText', label)
    item.set_editor_property('DocumentText', text)

    data = item.get_editor_property('InventoryItem')
    raw = data.export_text()
    assert '"DanPassword"' in raw, raw
    assert '"' not in name + description, key
    raw = raw.replace('"DanPassword"', '"%s"' % key)
    raw = re.sub(r'(Displayname_\w+=)NSLOCTEXT\(.*?"\),Desc', lambda m: m.group(1) + '"%s",Desc' % name, raw)
    raw = re.sub(r'(Description_\w+=)NSLOCTEXT\(.*?"\),Icon', lambda m: m.group(1) + '"%s",Icon' % description, raw)
    data.import_text(raw)
    item.set_editor_property('InventoryItem', data)
    written = item.get_editor_property('InventoryItem').export_text().replace("\\'", "'")
    assert name in written and description in written and '"%s"' % key in written, written

    mesh, (x, y, z), scale = LOOKS[look]
    for component in item.get_components_by_class(unreal.StaticMeshComponent):
        face_camera(component)
        if mesh:
            asset = unreal.load_asset('/Game/Model3D/OfficeStorage/SM_OfficeStorage_' + mesh)
            assert asset, mesh
            component.set_static_mesh(asset)
            for slot in range(component.get_num_materials()):
                component.set_material(slot, asset.get_material(slot))
    # Resized here and not on the actor: an item picked up is put in front of the camera at scale 1.
    for component in item.get_components_by_class(unreal.WidgetComponent):
        face_camera(component, x, y, z, scale)
    unreal.log_warning('STORY %s: %s, %s' % (key, furniture.get_actor_label(), spot))


def build():
    levels.load_level('/Game/Maps/MainOffice')
    for actor in actors.get_all_level_actors():
        if actor.actor_has_tag(TAG):
            actors.destroy_actor(actor)
    template = next(a for a in actors.get_all_level_actors() if a.get_actor_label() == 'BP_PostIt')
    owners = find_owners()
    assert set(PLACES) == {row[0] for row in ITEMS}
    for key, owner, name, description, label, text in ITEMS:
        place(template, owners[owner], key, name, description, label, text)
    unreal.log_warning('STORY saved %s' % levels.save_current_level())


ticks = 0
busy = False


def on_tick(_):
    global ticks, busy
    ticks += 1
    if busy or ticks < 60:      # line traces and spawning need a level that has ticked
        return
    busy = True
    try:
        build()
    except Exception:
        unreal.log_error('STORY ' + traceback.format_exc())
    unreal.unregister_slate_post_tick_callback(handle)
    unreal.SystemLibrary.quit_editor()


handle = unreal.register_slate_post_tick_callback(on_tick)
