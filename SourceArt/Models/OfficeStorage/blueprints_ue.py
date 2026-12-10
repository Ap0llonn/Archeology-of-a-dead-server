"""Makes the cabinets and all the desk drawers open. Safe to run again: it skips what is already there.

Build the C++ first (UOpenablePartsComponent), run import_ue.py, then, with the editor closed:
    UnrealEditor-Cmd <project>.uproject -run=pythonscript -script=<absolute path of this file>
        -EnablePlugins=PythonScriptPlugin -unattended -nullrhi

1. BP_OfficeCabinet_Files and BP_OfficeCabinet_Doors: the cabinet, with its doors and drawers (cabinets.json) as
   separate components. Interact opens the one the player looks at.
2. BP_Office_Desk: the middle and bottom drawers open too. Only the top one did: the interact trace went through the
   other two (they ignored the Visibility channel), and every press on the desk moved Drawer_Top. The top drawer, and
   its lock, are left as they were.
3. BP_PostIt: DocumentText, the full text shown in the inventory when it says more than the note's face.
"""
import json
import os

import unreal
from editor_toolset.toolsets.blueprint import BlueprintTools as BT

HERE = os.path.dirname(os.path.abspath(__file__))
COMPONENTS = "/Game/World/Components"
MESHES = "/Game/Model3D/OfficeStorage"
SLIDE = unreal.Vector(0, 37.5, 0)     # as far as the desk's top drawer (75 cm, times the 0.5 its timeline ends at)
SWING = {"doorL": 85.0, "doorR": -85.0}     # under 90, or neighbouring doors' handles would go through each other
eal = unreal.EditorAssetLibrary
bel = unreal.BlueprintEditorLibrary
sds = unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem)
lib = unreal.SubobjectDataBlueprintFunctionLibrary


def log(message):
    unreal.log_warning("OPENABLE " + str(message))


def pin(node, name, out=False):
    info = BT._get_node_info(node)
    pins = info.output_pins if out else info.input_pins
    for p in pins:
        if str(p.name).lower() == name.lower():
            return p.pin_id
    raise RuntimeError(f"no pin {name} on {node.get_name()}: {[str(p.name) for p in pins]}")


def subobjects(bp):
    """{name: (handle, template)} of a Blueprint's components."""
    out = {}
    for handle in sds.k2_gather_subobject_data_for_blueprint(bp):
        template = lib.get_object(lib.get_data(handle))
        if template and isinstance(template, unreal.ActorComponent):
            out[template.get_name().replace("_GEN_VARIABLE", "")] = (handle, template)
    return out


def add_component(bp, name, kind, parent):
    params = unreal.AddNewSubobjectParams(parent_handle=parent, new_class=kind, blueprint_context=bp)
    handle, reason = sds.add_new_subobject(params)
    if not unreal.SubobjectDataBlueprintFunctionLibrary.is_handle_valid(handle):
        raise RuntimeError(f"could not add {name}: {reason}")
    if not sds.rename_subobject(handle, unreal.Text(name)):
        raise RuntimeError(f"could not name {name}")
    return subobjects(bp)[name][1]


def add_openables(bp, parent, parts):
    """parts: [(component, slide, swing)]"""
    openables = add_component(bp, "Openables", unreal.OpenablePartsComponent.static_class(), parent)
    out = []
    for component, slide, swing in parts:
        part = unreal.OpenablePart()
        part.set_editor_property("component", component)
        part.set_editor_property("slide", slide)
        part.set_editor_property("swing", swing)
        out.append(part)
    openables.set_editor_property("parts", out)
    openables.set_editor_property("open_sound", unreal.load_asset("/Game/Sounds/Drawer/S_Drawer_Open"))
    openables.set_editor_property("close_sound", unreal.load_asset("/Game/Sounds/Drawer/S_Drawer_Close"))
    BT.compile_blueprint(bp, True)


def add_toggle(bp, event):
    """Adds Openables.TogglePart(hitComponent) after the Interact event. Returns the node."""
    graph = BT.get_graph(bp, "EventGraph")
    at = event.get_node_pos()
    toggle = BT.create_node(graph, "Openable|TogglePart", unreal.IntPoint(at.x + 300, at.y - 220))
    editor = unreal.BlueprintGraphEditor.get_graph_editor(graph)
    get = editor.add_get_member_variable_node("Openables")
    get.set_node_pos(unreal.IntPoint(at.x + 60, at.y - 120))
    BT.connect_pins(pin(get, "Openables", True), pin(toggle, "self"))
    BT.connect_pins(pin(event, "hitComponent", True), pin(toggle, "HitComponent"))
    return toggle


def interact_event(bp):
    found = [n for n in BT.find_nodes(BT.get_graph(bp, "EventGraph"), "Event Interact")]
    if len(found) != 1:
        raise RuntimeError(f"{bp.get_name()}: expected one Interact event, got {found}")
    return found[0]


def cabinet(name, parts):
    path = f"{COMPONENTS}/BP_OfficeCabinet_{name}"
    if eal.does_asset_exist(path):
        log(path + " is already there")
        return
    # Starts from the key: the simplest Blueprint that already implements BPI_Interactable.
    bp = eal.duplicate_asset(f"{COMPONENTS}/BP_DeskKey", path)
    event = interact_event(bp)
    for node in BT.find_nodes(BT.get_graph(bp, "EventGraph")):
        if node != event:
            BT.delete_node(node)
    BT.remove_variable(bp, "Inventory Item")
    root = subobjects(bp)["DefaultSceneRoot"][0]
    actor = sds.k2_gather_subobject_data_for_blueprint(bp)[0]
    for component in ("Key", "AC_ItemPickup", "AC_Inspectable"):
        if sds.delete_subobject(actor, subobjects(bp)[component][0], bp) != 1:
            raise RuntimeError(f"could not remove {component}")
    for component, mesh, location in [("Body", "SM_OfficeStorage_Credenza_" + name, [0, 0, 0])] + \
            [(p["component"], p["mesh"], p["location"]) for p in parts]:
        template = add_component(bp, component, unreal.StaticMeshComponent.static_class(), root)
        asset = unreal.load_asset(f"{MESHES}/{mesh}")
        assert asset, mesh
        template.set_editor_property("static_mesh", asset)
        template.set_editor_property("relative_location", unreal.Vector(*location))
        template.set_collision_profile_name("BlockAllDynamic")
    add_openables(bp, actor, [(p["component"], SLIDE if p["kind"] == "drawer" else unreal.Vector(0, 0, 0),
                               SWING.get(p["kind"], 0.0)) for p in parts])
    BT.connect_pins(pin(event, "then", True), pin(add_toggle(bp, event), "execute"))
    BT.compile_blueprint(bp, True)
    if not eal.save_loaded_asset(bp, False):
        raise RuntimeError("could not save " + path)
    log(f"{path}: {sorted(subobjects(bp))}")


# 1. cabinets ---------------------------------------------------------------
for name, parts in json.load(open(os.path.join(HERE, "cabinets.json"))).items():
    cabinet(name, parts)

# 2. desk -------------------------------------------------------------------
desk = unreal.load_asset(f"{COMPONENTS}/BP_Office_Desk")
for drawer in ("Drawer_Middle", "Drawer_Bottom"):
    # Hollow for the interact trace, like Drawer_Top: what lies inside can be reached from above.
    mesh = unreal.load_asset("/Game/World/Furnitures/" + drawer)
    body = mesh.get_editor_property("body_setup")
    if body.get_editor_property("collision_trace_flag") != unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE:
        body.set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
        eal.save_loaded_asset(mesh, False)
if "Openables" in subobjects(desk):
    log("the desk is already done")
else:
    actor = sds.k2_gather_subobject_data_for_blueprint(desk)[0]
    add_openables(desk, actor, [("Drawer_Middle", SLIDE, 0.0), ("Drawer_Bottom", SLIDE, 0.0)])
    event = interact_event(desk)
    after = [c.node for p in BT._get_node_info(event).output_pins if str(p.name) == "then" for c in p.connected_pins]
    if len(after) != 1:
        raise RuntimeError(f"Interact leads to {after}")
    toggle = add_toggle(desk, event)
    at = toggle.get_node_pos()
    branch = BT.create_node(BT.get_graph(desk, "EventGraph"), "Utilities|FlowControl|Branch", unreal.IntPoint(at.x + 260, at.y))
    BT.break_pins(pin(event, "then", True), pin(after[0], "execute"))
    BT.connect_pins(pin(event, "then", True), pin(toggle, "execute"))
    BT.connect_pins(pin(toggle, "then", True), pin(branch, "execute"))
    BT.connect_pins(pin(toggle, "ReturnValue", True), pin(branch, "Condition"))
    BT.connect_pins(pin(branch, "else", True), pin(after[0], "execute"))
    BT.compile_blueprint(desk, True)
    if not eal.save_loaded_asset(desk, False):
        raise RuntimeError("could not save the desk")
    log("desk done")

# 3. notes ------------------------------------------------------------------
note = unreal.load_asset(f"{COMPONENTS}/BP_PostIt")
if "DocumentText" not in [str(v) for v in bel.list_member_variable_names(note)]:
    if not bel.add_member_variable(note, "DocumentText", bel.get_basic_type_by_name("text")):
        raise RuntimeError("could not add DocumentText")
    bel.set_blueprint_variable_instance_editable(note, "DocumentText", True)
    BT.compile_blueprint(note, True)
    if not eal.save_loaded_asset(note, False):
        raise RuntimeError("could not save BP_PostIt")
    log("BP_PostIt done")
log("done")
