"""Import the interaction sounds and wire them in. Safe to run again.

With the editor closed:
UnrealEditor-Cmd <project>.uproject -run=pythonscript -script=SourceArt/Sounds/Interact/import_ue.py -EnablePlugins=PythonScriptPlugin -unattended -nullrhi

1. Imports S_Door_Locked, S_Pickup_Key, S_Pickup_PostIt into /Game/Sounds/Interact
   (the door one uses ATT_Drawer, the pickups are 2D).
2. Removes the inventory debug prints: AC_Inventory.PrintArray (called on every IA_Close)
   and BP_Office_Desk.checkLock ("Valid key" / "No Key").
3. AC_ItemPickup gets an instance-editable PickupSound; PickUpItem plays it with PlaySound2D
   after AddItem when it is set. BP_DeskKey and BP_PostIt set it.
4. BP_WoodDoor plays S_Door_Locked at the door when Interact finds it locked.
"""
import os
import unreal
from editor_toolset.toolsets.blueprint import BlueprintTools as BT

HERE = os.path.dirname(os.path.abspath(__file__))
DST = "/Game/Sounds/Interact"
eal = unreal.EditorAssetLibrary


def log(msg):
    unreal.log_warning("INTERACT " + str(msg))


# 1. sounds -----------------------------------------------------------------
sounds = {}
for name in ("S_Door_Locked", "S_Pickup_Key", "S_Pickup_PostIt"):
    t = unreal.AssetImportTask()
    t.filename, t.destination_path, t.destination_name = os.path.join(HERE, name + ".wav"), DST, name
    t.automated = t.replace_existing = True
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([t])
    sounds[name] = unreal.load_asset(f"{DST}/{name}")
ref = unreal.load_asset("/Game/Sounds/Drawer/S_Drawer_Locked")
for name, w in sounds.items():
    w.set_editor_property("sound_class_object", ref.get_editor_property("sound_class_object"))
    if name == "S_Door_Locked":
        w.set_editor_property("attenuation_settings", unreal.load_asset("/Game/Sounds/Drawer/ATT_Drawer"))
    eal.save_loaded_asset(w, False)
    log(f"{name} {w.get_editor_property('duration'):.2f}s class={w.get_editor_property('sound_class_object')} att={w.get_editor_property('attenuation_settings')}")


# helpers -------------------------------------------------------------------
def pin(node, name, out=False):
    info = BT._get_node_info(node)
    pins = info.output_pins if out else info.input_pins
    for p in pins:
        if str(p.name).lower() == name.lower():
            return p.pin_id
    raise RuntimeError(f"no pin {name} on {node.get_name()}: {[str(p.name) for p in pins]}")


def linked(node, name, out=False):
    info = BT._get_node_info(node)
    for p in (info.output_pins if out else info.input_pins):
        if str(p.name).lower() == name.lower():
            return [c.node for c in p.connected_pins]
    return []


def one(graph, title, check=None):
    found = [n for n in BT.find_nodes(graph, title) if check is None or check(n)]
    if len(found) != 1:
        raise RuntimeError(f"expected one '{title}' in {graph.get_name()}, got {[n.get_name() for n in found]}")
    return found[0]


def delete_prints(graph):
    said = []
    for n in BT.find_nodes(graph, "PrintString"):
        prev, nxt = linked(n, "execute"), linked(n, "then", True)
        said.append(BT.get_pin_value(pin(n, "InString")))
        BT.delete_node(n)
        for p in prev:          # keep the chain going past the print
            for x in nxt:
                for name in ("then", "LoopBody", "Completed", "else"):
                    try:
                        BT.connect_pins(pin(p, name, True), pin(x, "execute"))
                        break
                    except RuntimeError:
                        pass
    return said


# 2. debug prints -----------------------------------------------------------
inv = unreal.load_asset("/Game/Features/Inventory/AC_Inventory")
g = BT.get_graph(inv, "PrintArray")
log(f"AC_Inventory.PrintArray removed prints {delete_prints(g)}")
for n in BT.find_nodes(g):      # the loop only fed the prints: leave PrintArray empty
    if not isinstance(n, unreal.K2Node_FunctionEntry):
        BT.delete_node(n)
BT.compile_blueprint(inv, True)

desk = unreal.load_asset("/Game/World/Components/BP_Office_Desk")
log(f"BP_Office_Desk.checkLock removed prints {delete_prints(BT.get_graph(desk, 'checkLock'))}")
for gr in BT.list_graphs(desk) + BT.list_graphs(inv):
    left = BT.find_nodes(gr, "PrintString") + BT.find_nodes(gr, "PrintText")
    if left:
        raise RuntimeError(f"print left in {gr.get_name()}: {left}")
BT.compile_blueprint(desk, True)

# 3. pickup sound -----------------------------------------------------------
pick = unreal.load_asset("/Game/Features/Inventory/AC_ItemPickup")
if "PickupSound" not in BT.list_variables(pick):
    BT.add_object_variable(pick, "PickupSound", unreal.SoundBase.static_class())
BT.set_variable_instance_editable(pick, "PickupSound", True)
BT.set_variable_category(pick, "PickupSound", "Pickup")
BT.compile_blueprint(pick, True)
g = BT.get_graph(pick, "PickUpItem")
if not BT.find_nodes(g, "PlaySound2D"):
    add = one(g, "AddItem", lambda n: not isinstance(n, unreal.K2Node_FunctionEntry))
    if linked(add, "then", True):
        raise RuntimeError("AddItem already has something after it")
    x, y = add.get_node_pos().x, add.get_node_pos().y
    ed = unreal.BlueprintGraphEditor.get_graph_editor(g)
    get = ed.add_get_member_variable_node("PickupSound")
    get.set_node_pos(unreal.IntPoint(x + 260, y + 180))
    valid = BT.create_node(g, "Utilities|IsValid", unreal.IntPoint(x + 320, y))
    play = BT.create_node(g, "Audio|PlaySound2D", unreal.IntPoint(x + 600, y))
    BT.connect_pins(pin(add, "then", True), pin(valid, "exec"))
    BT.connect_pins(pin(get, "PickupSound", True), pin(valid, "InputObject"))
    BT.connect_pins(pin(valid, "Is Valid", True), pin(play, "execute"))
    BT.connect_pins(pin(get, "PickupSound", True), pin(play, "Sound"))
BT.compile_blueprint(pick, True)

sds = unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem)
lib = unreal.SubobjectDataBlueprintFunctionLibrary
pick_class = pick.generated_class()
for bp_path, sound in (("/Game/World/Components/BP_DeskKey", "S_Pickup_Key"),
                       ("/Game/World/Components/BP_PostIt", "S_Pickup_PostIt")):
    bp = unreal.load_asset(bp_path)
    comps = [lib.get_object(lib.get_data(h)) for h in sds.k2_gather_subobject_data_for_blueprint(bp)]
    comps = [c for c in comps if c and c.get_class() == pick_class]
    if len(comps) != 1:
        raise RuntimeError(f"{bp_path}: expected one AC_ItemPickup, got {comps}")
    comps[0].modify()
    comps[0].set_editor_property("PickupSound", sounds[sound])
    BT.compile_blueprint(bp, True)
    log(f"{bp_path} {comps[0].get_path_name()} PickupSound={comps[0].get_editor_property('PickupSound')}")

# 4. locked door ------------------------------------------------------------
door = unreal.load_asset("/Game/World/Components/BP_WoodDoor")
g = BT.get_graph(door, "EventGraph")
locked = one(g, "Branch", lambda n: any(isinstance(s, unreal.K2Node_VariableGet) and "IsLocked" in s.get_node_title()
                                        for s in linked(n, "Condition")))
if not linked(locked, "then", True):
    x, y = locked.get_node_pos().x, locked.get_node_pos().y
    play = BT.create_node(g, "Audio|PlaySoundAtLocation", unreal.IntPoint(x + 320, y - 260))
    loc = BT.create_node(g, "Transformation|GetActorLocation", unreal.IntPoint(x + 60, y - 120))
    BT.set_pin_value(pin(play, "Sound"), sounds["S_Door_Locked"].get_path_name())
    BT.connect_pins(pin(locked, "then", True), pin(play, "execute"))
    BT.connect_pins(pin(loc, "ReturnValue", True), pin(play, "Location"))
BT.compile_blueprint(door, True)

for a in (inv, desk, pick, door, unreal.load_asset("/Game/World/Components/BP_DeskKey"),
          unreal.load_asset("/Game/World/Components/BP_PostIt")):
    if not eal.save_loaded_asset(a, False):
        raise RuntimeError(f"could not save {a}")
log("done")
