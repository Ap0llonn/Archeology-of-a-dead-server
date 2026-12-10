"""Put "DEMO - " in front of the main menu title, in the existing WBP_MainMenu (keeps its style).

Run in the open editor (Python console / unreal-mcp), or with the editor closed:
    UnrealEditor-Cmd <project>.uproject -run=pythonscript \
        -script=SourceArt/MainMenu/demo_title.py -EnablePlugins=PythonScriptPlugin
"""
import unreal

PATH = "/Game/Features/MainMenu/WBP_MainMenu"
NEW = "DEMO - ARCHEOLOGY OF"

wbp = unreal.load_asset(PATH)
w = unreal.find_object(None, f"{PATH}.WBP_MainMenu:WidgetTree.TitleSmall")
if w is None:
    raise RuntimeError("TitleSmall not found in WBP_MainMenu")
old = str(w.get_editor_property("text"))
w.modify()
w.set_editor_property("text", unreal.Text(NEW))
unreal.BlueprintEditorLibrary.compile_blueprint(wbp)
unreal.EditorAssetLibrary.save_loaded_asset(wbp, only_if_is_dirty=False)
unreal.log(f"[demo_title] TitleSmall: {old!r} -> {NEW!r}")
