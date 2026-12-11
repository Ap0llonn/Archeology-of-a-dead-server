"""Make the main menu's New Game open the difficulty screen (C++ UDifficultyWidget), in the existing WBP_MainMenu.

UDifficultyWidget saves the choice, then does what New Game did before: game input, no cursor, OpenLevel MainOffice.
So this removes New Game's old nodes (GetPlayerController, SetInputModeGameOnly, SetShowMouseCursor, OpenLevel)
and calls Open Difficulty Menu instead. Running it again changes nothing.

With the editor closed:
    UnrealEditor-Cmd <abs path>/arch_of_a_dead_ser.uproject -run=pythonscript \
        -script=<abs path>/SourceArt/MainMenu/difficulty_ue.py -EnablePlugins=PythonScriptPlugin -unattended -nullrhi
"""
import unreal
from editor_toolset.toolsets.blueprint import BlueprintTools as BT

PATH = "/Game/Features/MainMenu/WBP_MainMenu"
OLD = ("GetPlayerController", "SetInputMode_GameOnly", "SetbShowMouseCursor", "OpenLevel")


def pin(node, name, out=False):
    info = BT._get_node_info(node)
    for p in (info.output_pins if out else info.input_pins):
        if str(p.name).lower() == name.lower():
            return p.pin_id
    raise RuntimeError(f"no pin {name} on {node.get_name()}")


wbp = unreal.load_asset(PATH)
g = BT.get_graph(wbp, "EventGraph")
nodes = {n: str(BT._get_node_info(n).type_id) for n in BT.find_nodes(g)}
for n, tid in nodes.items():
    unreal.log_warning(f"[difficulty] node {n.get_name()}: {tid}")

new_game = next((n for n, tid in nodes.items() if "OnClicked" in tid and "Button_NewGame)" in tid), None)
if new_game is None:
    raise RuntimeError("New Game's OnClicked event not found in WBP_MainMenu")
if any("OpenDifficultyMenu" in tid for tid in nodes.values()):
    unreal.log_warning("[difficulty] already wired, nothing to do")
else:
    # Only the main menu's New Game uses these nodes (Quit, Options and the pages use others).
    old = [n for n, tid in nodes.items() if any(o in tid for o in OLD)]
    unreal.log_warning(f"[difficulty] removing {[n.get_name() for n in old]}")
    if len(old) != 4:
        raise RuntimeError(f"expected 4 old New Game nodes, found {len(old)}: nothing changed")
    for n in old:
        BT.delete_node(n)
    pos = new_game.get_node_pos() if hasattr(new_game, "get_node_pos") else unreal.IntPoint(0, 0)
    menu = BT.create_node(g, "DifficultyMenu|OpenDifficultyMenu", unreal.IntPoint(pos.x + 350, pos.y))
    BT.connect_pins(pin(new_game, "then", True), pin(menu, "execute"))
    BT.compile_blueprint(wbp, True)
    unreal.EditorAssetLibrary.save_loaded_asset(wbp, only_if_is_dirty=False)
unreal.log_warning("[difficulty] " + BT.read_graph_dsl(g).replace("\n", " / "))
