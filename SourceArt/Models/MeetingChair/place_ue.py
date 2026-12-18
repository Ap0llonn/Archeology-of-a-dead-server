"""Puts meeting chairs round the meeting table in /Game/Maps/MainOffice and saves it, then photographs the
room to Saved/MeetingChairShots. Safe to run again: it replaces the chairs it placed before (actors tagged
MeetingChairSet). Run with rendering and the editor closed (the pythonscript commandlet can't spawn actors):
    UnrealEditor <uproject> -RenderOffscreen -EnablePlugins=PythonScriptPlugin -ExecCmds="py <this file>"
Run import_ue.py first.

Three chairs on each long side of the table and one at each end where the room leaves space, each a little
askew, as if people had just got up. Older chairs already standing round the table are hidden, not deleted
(folder MeetingRoom/OldChairs_hidden).
"""
import os
import random
import traceback

import unreal

TAG, MAP = "MeetingChairSet", "/Game/Maps/MainOffice"
CHAIR, TABLE = "/Game/Model3D/MeetingChair/SM_MeetingChair", "SM_MeetingTable"
V = unreal.Vector
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
# manual exposure bias(es) for the photos; several, comma separated, give one set of shots each
EXPOSURES = [float(e) for e in os.environ.get("MEETINGCHAIR_EXPOSURE", "3").split(",")]
SHOTS = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()), "MeetingChairShots")

# Table-local spots (cm; the table is 300 x 130, long side on X) and yaw. The chair faces +Y at yaw 0.
SPOTS = [(x, -88, 0) for x in (-95, 0, 95)] + [(x, 88, 180) for x in (-95, 0, 95)] + [(195, 0, 90), (-195, 0, -90)]


def log(msg):
    unreal.log_warning("MEETINGCHAIR " + msg)


def mesh_name(actor):
    for c in actor.get_components_by_class(unreal.StaticMeshComponent):
        if c.static_mesh:
            return c.static_mesh.get_name()
    return ""


def find_table():
    tables = [a for a in actors.get_all_level_actors() if mesh_name(a) == TABLE]
    assert tables, "no SM_MeetingTable in " + MAP
    if len(tables) > 1:
        log("several meeting tables, using " + tables[0].get_actor_label())
    return tables[0]


def blocked(world, table, p, ignore):
    """True if a wall or furniture stands within the chair's reach of p (world, at seat height)."""
    for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1), (.7, .7), (-.7, .7), (.7, -.7), (-.7, -.7)):
        for z in (25, 60, 95):
            a = V(p.x, p.y, p.z + z)
            b = V(p.x + dx * 36, p.y + dy * 36, p.z + z)
            hit = unreal.SystemLibrary.line_trace_single(world, a, b, unreal.TraceTypeQuery.TRACE_TYPE_QUERY1,
                                                         False, ignore, unreal.DrawDebugTrace.NONE, True)
            if hit:
                h = hit.to_tuple()
                if h[9] != table:            # the chairs tuck under the table: that one is fine
                    return h[9].get_actor_label() if h[9] else "something"
    return None


def build():
    levels.load_level(MAP)
    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    for a in actors.get_all_level_actors():
        if a.actor_has_tag(TAG):
            actors.destroy_actor(a)
    table = find_table()
    t = table.get_actor_transform()
    yaw = table.get_actor_rotation().yaw
    log("table %s at %s yaw %.0f" % (table.get_actor_label(), table.get_actor_location(), yaw))

    # older chairs standing round the table
    for a in actors.get_all_level_actors():
        if a == table or "chair" not in (a.get_actor_label() + mesh_name(a) + a.get_class().get_name()).lower():
            continue
        local = t.inverse_transform_location(a.get_actor_location())
        if abs(local.x) < 260 and abs(local.y) < 160:
            a.set_actor_hidden_in_game(True)
            a.set_is_temporarily_hidden_in_editor(True)
            a.set_actor_enable_collision(False)
            a.set_folder_path("MeetingRoom/OldChairs_hidden")
            log("hid old chair " + a.get_actor_label())

    mesh = unreal.load_asset(CHAIR)
    assert mesh, CHAIR
    random.seed(7)
    placed = []
    for i, (x, y, turn) in enumerate(SPOTS):
        # a little askew: pushed back a few cm, turned a few degrees
        out = random.uniform(0, 14) if abs(y) else random.uniform(0, 8)
        lx = x + random.uniform(-6, 6) + (out if x > 0 and not y else -out if x < 0 and not y else 0)
        ly = y + (out if y > 0 else -out if y < 0 else random.uniform(-6, 6))
        p = t.transform_location(V(lx, ly, 0))
        p.z = table.get_actor_location().z
        why = blocked(world, table, p, placed)
        if why:
            log("no room for chair %d (%s), skipped" % (i, why))
            continue
        a = actors.spawn_actor_from_object(mesh, p, unreal.Rotator(0, 0, yaw + turn + random.uniform(-9, 9)))
        a.set_actor_label("MeetingChair_%d" % (len(placed) + 1))
        a.set_folder_path("MeetingRoom")
        a.tags = [TAG]
        placed.append(a)
        log("chair %s at local (%.0f, %.0f)" % (a.get_actor_label(), lx, ly))
    log("%d chairs, saved %s" % (len(placed), levels.save_current_level()))
    return table


def shoot(table):
    """A wide shot from a corner of the room and a close one from the end of the table, each with a lamp."""
    os.makedirs(SHOTS, exist_ok=True)
    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    rt = unreal.RenderingLibrary.create_render_target2d(world, 1600, 900, unreal.TextureRenderTargetFormat.RTF_RGBA8_SRGB)
    t = table.get_actor_transform()
    centre = t.transform_location(V(0, 0, 60))
    for name, direction, h in (("wide", V(1, -.9, 0), 190), ("wide_back", V(-1, .9, 0), 190), ("close", V(1, -.25, 0), 120)):
        d = t.transform_direction(direction)
        d.normalize()
        far = centre + d * 600
        far.z = centre.z - 60 + h
        hit = unreal.SystemLibrary.line_trace_single(world, centre + V(0, 0, h - 60), far,
                                                     unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, False, [table],
                                                     unreal.DrawDebugTrace.NONE, True)
        eye = far
        if hit:
            hp = hit.to_tuple()[4]
            eye = centre + (hp - centre) * .92
            eye.z = centre.z - 60 + h
        cap = actors.spawn_actor_from_class(unreal.SceneCapture2D, eye,
                                            unreal.MathLibrary.find_look_at_rotation(eye, centre - V(0, 0, 25)))
        lamp = actors.spawn_actor_from_class(unreal.PointLight, centre + V(0, 0, 170), unreal.Rotator())
        lamp.point_light_component.set_editor_property("intensity", 4000.0)
        lamp.point_light_component.set_editor_property("attenuation_radius", 900.0)
        cc = cap.capture_component2d
        cc.set_editor_property("texture_target", rt)
        cc.set_editor_property("capture_source", unreal.SceneCaptureSource.SCS_FINAL_COLOR_LDR)
        cc.set_editor_property("fov_angle", 80.0)
        pp = cc.get_editor_property("post_process_settings")     # the capture has no eye adaptation: fix it
        pp.set_editor_property("override_auto_exposure_method", True)
        pp.set_editor_property("auto_exposure_method", unreal.AutoExposureMethod.AEM_MANUAL)
        pp.set_editor_property("override_auto_exposure_bias", True)
        for ev in EXPOSURES:
            pp.set_editor_property("auto_exposure_bias", ev)
            cc.set_editor_property("post_process_settings", pp)
            cc.set_editor_property("post_process_blend_weight", 1.0)
            cc.capture_scene()
            suffix = "" if len(EXPOSURES) == 1 else "_ev%+g" % ev
            unreal.RenderingLibrary.export_render_target(world, rt, SHOTS, "MeetingRoom_%s%s.png" % (name, suffix))
        actors.destroy_actor(lamp)
        actors.destroy_actor(cap)
    log("shots in " + SHOTS)


ticks, stage, table, busy = 0, 0, None, False


def on_tick(_):
    global ticks, stage, table, busy
    if busy:                                    # load_level and saving pump Slate, which calls this again
        return
    ticks += 1
    busy = True
    try:
        if stage == 0 and ticks >= 60:          # traces need a level that has ticked
            table = build()
            stage, ticks = 1, 0
        elif stage == 1 and ticks >= 150:       # let shaders and textures settle before the photos
            if "-nullrhi" in unreal.SystemLibrary.get_command_line().lower():
                log("no renderer (-nullrhi), no shots")
            else:
                shoot(table)
            stage = 2
    except Exception:
        unreal.log_error("MEETINGCHAIR " + traceback.format_exc())
        stage = 2
    busy = False
    if stage == 2:
        unreal.unregister_slate_post_tick_callback(handle)
        levels.save_current_level()             # the photo lamps are gone: this only clears the dirty flag
        unreal.SystemLibrary.quit_editor()


handle = unreal.register_slate_post_tick_callback(on_tick)
