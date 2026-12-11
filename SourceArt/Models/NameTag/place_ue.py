"""Puts a nameplate on every station's desk in /Game/Maps/MainOffice and saves it. Safe to run again: it replaces
the nameplates it placed before (actors tagged NameTagSet). Then photographs each one to Saved/NameTagShots.
Run with rendering and the editor closed (the pythonscript commandlet can't spawn actors):
    UnrealEditor <uproject> -RenderOffscreen -EnablePlugins=PythonScriptPlugin -ExecCmds="py <this file>"
Run import_ue.py first. A desk belongs to the station whose screen is nearest. The plate stands on the desk's
free top, as close to the chair side (+Y, where the drawers open) and to a corner as the clutter allows, facing
the chair, and is attached to the desk: after moving a desk there is nothing to do.
"""
import os
import sys
import traceback

import unreal

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from make_cards import STAFF

TAG, MAP, DST = 'NameTagSet', '/Game/Maps/MainOffice', '/Game/Model3D/NameTag'
V = unreal.Vector
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
LAMP = 1.0
HALF = V(13.5, 2.8, 0)          # half footprint of the plate (26 x 5 cm), with a little room
SHOTS = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()), 'NameTagShots')


def stations():
    """{station: (screen, desk)}"""
    desks, screens = [], {}
    for actor in actors.get_all_level_actors():
        kind = actor.get_class().get_name()
        if kind == 'BP_Office_Desk_C':
            desks.append(actor)
        elif 'BP_ComputerScreen' in kind:
            system = actor.get_component_by_class(unreal.OperatingSystemComponent)
            computer = system.get_editor_property('ComputerId').export_text().split('"')[1]
            screens[computer.replace('Computer.', '')] = actor
    out = {k: (s, min(desks, key=lambda d: d.get_distance_to(s))) for k, s in screens.items() if k != 'Test'}
    assert len({d for _, d in out.values()}) == len(out), {k: d.get_actor_label() for k, (_, d) in out.items()}
    return out


def local_box(desk):
    """The desk's frame in its own local frame, as (min, max): its top is the desk top. The drawers and the Blueprint's
    invisible billboard would stretch the actor's bounds. Exact for desks turned by right angles."""
    frame, = [c for c in desk.get_components_by_class(unreal.StaticMeshComponent) if c.get_name() == 'Desk_Frame']
    origin, ext, _ = unreal.SystemLibrary.get_component_bounds(frame)
    t = desk.get_actor_transform()
    pts = [t.inverse_transform_location(origin + V(ext.x * a, ext.y * b, ext.z * c))
           for a in (-1, 1) for b in (-1, 1) for c in (-1, 1)]
    return (V(min(p.x for p in pts), min(p.y for p in pts), min(p.z for p in pts)),
            V(max(p.x for p in pts), max(p.y for p in pts), max(p.z for p in pts)))


def clutter(desk, top):
    """Footprints (local min, max) of everything standing on the desk top, its own story items included."""
    lo, hi = local_box(desk)
    boxes = []
    for a in actors.get_all_level_actors():
        if a == desk or a.actor_has_tag(TAG) or a.get_class().get_name() in ('WorldSettings', 'Brush'):
            continue
        for comp in a.get_components_by_class(unreal.PrimitiveComponent):
            if not comp.is_visible() or comp.get_class().get_name() in ('BillboardComponent', 'ArrowComponent'):
                continue
            o, e, _ = unreal.SystemLibrary.get_component_bounds(comp)
            if e.x > 400 or e.y > 400:          # floors, walls, lights' huge bounds
                continue
            t = desk.get_actor_transform()
            pts = [t.inverse_transform_location(o + V(e.x * i, e.y * j, e.z * k)) for i in (-1, 1) for j in (-1, 1) for k in (-1, 1)]
            bmin = V(min(p.x for p in pts), min(p.y for p in pts), min(p.z for p in pts))
            bmax = V(max(p.x for p in pts), max(p.y for p in pts), max(p.z for p in pts))
            if bmax.z < top + .5 or bmin.z > top + 40:          # under the top, or well above it
                continue
            if bmax.x < lo.x or bmin.x > hi.x or bmax.y < lo.y or bmin.y > hi.y:
                continue
            boxes.append((bmin, bmax, a.get_actor_label()))
    return boxes


def spot(desk, top):
    lo, hi = local_box(desk)
    boxes = clutter(desk, top)
    best = None
    x = lo.x + HALF.x + 3
    while x <= hi.x - HALF.x - 3:
        y = lo.y + HALF.y + 3
        while y <= hi.y - HALF.y - .3:
            free = all(bmax.x < x - HALF.x or bmin.x > x + HALF.x or bmax.y < y - HALF.y or bmin.y > y + HALF.y
                       for bmin, bmax, _ in boxes)
            if free:
                # 2 cm from the edge is close enough; right at the edge only if that's the only free place
                score = min(y, hi.y - HALF.y - 2) * 2 + abs(x - (lo.x + hi.x) / 2)
                if best is None or score > best[0]:
                    best = (score, x, y)
            y += .5
        x += 1
    assert best, 'no room on %s: %s' % (desk.get_actor_label(), [b[2] for b in boxes])
    return V(best[1], best[2], top)


def build():
    for a in actors.get_all_level_actors():
        if a.actor_has_tag(TAG):
            actors.destroy_actor(a)
    mesh = unreal.load_asset(DST + '/SM_NameTag')
    by_station = {station: name for name, (_, station) in STAFF.items()}
    placed = []
    for station, (screen, desk) in sorted(stations().items()):
        name = by_station[station]
        top = local_box(desk)[1].z
        local = spot(desk, top)
        t = desk.get_actor_transform()
        rot = desk.get_actor_rotation()
        plate = actors.spawn_actor_from_class(unreal.StaticMeshActor, t.transform_location(local), unreal.Rotator(0, 0, rot.yaw))
        c = plate.static_mesh_component
        c.set_editor_property('mobility', unreal.ComponentMobility.MOVABLE)
        c.set_static_mesh(mesh)
        c.set_material(1, unreal.load_asset('%s/MI_NameTag_%s' % (DST, name)))
        c.set_collision_profile_name('NoCollision')     # a 6 cm prop, not something to stand on
        plate.set_actor_label('NameTag_' + name)
        plate.set_folder_path('NameTags')
        plate.tags = [TAG]
        plate.attach_to_actor(desk, '', unreal.AttachmentRule.KEEP_WORLD, unreal.AttachmentRule.KEEP_WORLD,
                              unreal.AttachmentRule.KEEP_WORLD, False)
        placed.append(plate)
        unreal.log_warning('NAMETAG %s on %s (station %s) at local %s, top %.1f' % (name, desk.get_actor_label(), station, local, top))
    unreal.log_warning('NAMETAG saved %s' % levels.save_current_level())
    return placed


def shoot(plates):
    """One photo per plate, from where a player leaning over the chair would see it, with a faint lamp so it reads.
    A generator: one step per Slate tick, so each capture gets some frames for its exposure and lights to settle."""
    os.makedirs(SHOTS, exist_ok=True)
    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    for plate in plates:
        f = plate.get_actor_transform()
        eye = f.transform_location(V(10, 55, 32))
        look = unreal.MathLibrary.find_look_at_rotation(eye, f.transform_location(V(5, 0, 3)))
        rt = unreal.RenderingLibrary.create_render_target2d(world, 1280, 720, unreal.TextureRenderTargetFormat.RTF_RGBA8_SRGB)
        cap = actors.spawn_actor_from_class(unreal.SceneCapture2D, eye, look)
        lamp = actors.spawn_actor_from_class(unreal.PointLight, f.transform_location(V(-20, 60, 60)), unreal.Rotator())
        lamp.point_light_component.set_editor_property('mobility', unreal.ComponentMobility.MOVABLE)
        lamp.point_light_component.set_intensity(LAMP)
        cc = cap.capture_component2d
        cc.set_editor_property('texture_target', rt)
        cc.set_editor_property('capture_source', unreal.SceneCaptureSource.SCS_FINAL_COLOR_LDR)
        cc.set_editor_property('fov_angle', 60.0)
        for _ in range(20):
            yield
        unreal.RenderingLibrary.export_render_target(world, rt, SHOTS, plate.get_actor_label() + '.png')
        actors.destroy_actor(lamp)
        actors.destroy_actor(cap)
    unreal.log_warning('NAMETAG shots in ' + SHOTS)


ticks, stage, plates, photos = 0, 0, [], None


def on_tick(_):
    global ticks, stage, plates, photos
    ticks += 1
    try:
        if stage == 0 and ticks >= 60:
            stage, ticks = .5, 0                # set first: loading and saving tick Slate, which calls this again
            levels.load_level(MAP)
        elif stage == .5 and ticks >= 120:      # let the level's actors register
            stage = 'busy'
            plates = build()
            stage, ticks = 1, 0
        elif stage == 1 and ticks >= 120:       # let shaders and textures settle before the photos
            photos, stage = shoot(plates), 'photos'
        elif stage == 'photos':
            if next(photos, 'done') == 'done':
                stage = 2
    except Exception:
        unreal.log_error('NAMETAG ' + traceback.format_exc())
        stage = 2
    if stage == 2:
        unreal.unregister_slate_post_tick_callback(handle)
        unreal.SystemLibrary.quit_editor()


handle = unreal.register_slate_post_tick_callback(on_tick)
