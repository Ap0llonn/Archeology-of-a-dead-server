"""Settings menu assets (editor closed, after the C++ module is built):

    UnrealEditor-Cmd <project>.uproject -run=pythonscript \
        -script=SourceArt/Settings/settings_ue.py -EnablePlugins=PythonScriptPlugin

- /Game/Sounds/Classes: SC_Music, SC_Effects and SMX_PlayerVolume, the mix the volume sliders change.
  SC_Effects is the project's default sound class (DefaultEngine.ini), so a sound with no class follows
  the Effects slider. Music gets SC_Music here: every sound in /Game/Sounds/Music, the menu and ending music.
- IA_MouseLook and IA_Look get the "Player Look Settings" modifier (mouse sensitivity and Invert Y).
- The main menu's Options button opens the Settings screen.

Safe to run again: nothing is added twice.
"""
import unreal
from editor_toolset.toolsets.blueprint import BlueprintTools as BT

eal = unreal.EditorAssetLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
UMG = unreal.get_default_object(unreal.UMGToolSet)
CLASSES = "/Game/Sounds/Classes"
MUSIC_FOLDER = "/Game/Sounds/Music"
MUSIC = ("/Game/Features/MainMenu/S_MenuMusic", "/Game/Features/Ending/S_Ending_Music")


def log(msg):
    unreal.log_warning("[settings_ue] " + msg)


def asset(name, cls, factory):
    path = f"{CLASSES}/{name}"
    if eal.does_asset_exist(path):
        return unreal.load_asset(path)
    a = tools.create_asset(name, CLASSES, cls, factory)
    log(f"created {path}")
    return a


# ----------------------------------------------------------- sound classes
music = asset("SC_Music", unreal.SoundClass, unreal.SoundClassFactory())
effects = asset("SC_Effects", unreal.SoundClass, unreal.SoundClassFactory())
mix = asset("SMX_PlayerVolume", unreal.SoundMix, unreal.SoundMixFactory())
for a in (music, effects, mix):
    eal.save_loaded_asset(a, only_if_is_dirty=False)

paths = list(MUSIC)
if eal.does_directory_exist(MUSIC_FOLDER):
    paths += [p.split(".")[0] for p in eal.list_assets(MUSIC_FOLDER, recursive=True)]
for path in paths:
    if not eal.does_asset_exist(path):
        log(f"missing {path}, skipped")
        continue
    s = unreal.load_asset(path)
    if not isinstance(s, unreal.SoundBase):
        continue
    if s.get_editor_property("sound_class_object") != music:
        s.set_editor_property("sound_class_object", music)
        eal.save_loaded_asset(s, only_if_is_dirty=False)
        log(f"{path} -> SC_Music")

# ------------------------------------------------------------- look input
for path in ("/Game/Input/Actions/IA_MouseLook", "/Game/Input/Actions/IA_Look"):
    ia = unreal.load_asset(path)
    mods = list(ia.get_editor_property("modifiers"))
    if any(isinstance(m, unreal.InputModifierLookSettings) for m in mods):
        log(f"{path} already has Player Look Settings")
        continue
    mods.append(unreal.new_object(unreal.InputModifierLookSettings, outer=ia))
    ia.set_editor_property("modifiers", mods)
    eal.save_loaded_asset(ia, only_if_is_dirty=False)
    log(f"{path} + Player Look Settings")


# ------------------------------------------------- main menu Options button
def pin(node, name, out=False):
    info = BT._get_node_info(node)
    for p in (info.output_pins if out else info.input_pins):
        if str(p.name).lower() == name.lower():
            return p.pin_id
    raise RuntimeError(f"no pin {name} on {node.get_name()}: {[str(p.name) for p in (*info.input_pins, *info.output_pins)]}")


def options_event(graph):
    for n in BT.find_nodes(graph):
        tid = str(BT._get_node_info(n).type_id)
        if "OnClicked" in tid and "Button_Options)" in tid:
            return n
    return None


wbp = unreal.load_asset("/Game/Features/MainMenu/WBP_MainMenu")
graph = BT.get_graph(wbp, "EventGraph")
ev = options_event(graph)
if ev is None:
    UMG.call_method("BindToEventProperty", (wbp, "OnClicked", "Button_Options", unreal.Button.static_class()))
    ev = options_event(graph)
if ev is None:
    raise RuntimeError("could not add OnClicked (Button_Options) to WBP_MainMenu")
already = "OpenSettingsMenu" in BT.read_graph_dsl(graph)
if not already:
    call = BT.create_node(graph, "SettingsMenu|OpenSettingsMenu", unreal.IntPoint(610, 1600))
    BT.connect_pins(pin(ev, "then", True), pin(call, "execute"))
    log("WBP_MainMenu: Options -> Open Settings Menu")
else:
    log("WBP_MainMenu: Options already opens Settings")
BT.compile_blueprint(wbp, True)
eal.save_loaded_asset(wbp, only_if_is_dirty=False)
log("graph: " + BT.read_graph_dsl(graph).replace("\n", " / "))
