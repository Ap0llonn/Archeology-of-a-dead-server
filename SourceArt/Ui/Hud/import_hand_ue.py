"""Import T_Hud_Hand and wire it into WBP_Hud (C++ base UPlayerHudWidget). Safe to run again.

With the editor closed and the C++ built:
UnrealEditor-Cmd <project>.uproject -run=pythonscript -script=<this file> -EnablePlugins=PythonScriptPlugin -unattended -nullrhi
"""
import os
import unreal

HERE = os.path.dirname(os.path.abspath(__file__))
HUD = "/Game/Ui/WBP_Hud"
OPACITY = 0.6
SIZE = 40.0

task = unreal.AssetImportTask()
task.filename = os.path.join(HERE, "png", "T_Hud_Hand.png")
task.destination_path = "/Game/Ui/Hud/Textures"
task.automated = task.replace_existing = True
task.factory = unreal.TextureFactory()
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
tex = unreal.load_asset("/Game/Ui/Hud/Textures/T_Hud_Hand")
tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_EDITOR_ICON)
tex.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_UI)
tex.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
unreal.EditorAssetLibrary.save_loaded_asset(tex, False)

UMG = unreal.get_default_object(unreal.UMGToolSet)
wbp = unreal.load_asset(HUD)


def widget(name):
    return unreal.find_object(None, f"{HUD}.WBP_Hud:WidgetTree.{name}")


unreal.BlueprintEditorLibrary.reparent_blueprint(wbp, unreal.PlayerHudWidget.static_class())
if not widget("Crosshair"):
    UMG.call_method("RenameWidget", (wbp, widget("Image_406"), "Crosshair"))
hand = widget("InteractHand")
if not hand:
    info = UMG.call_method("AddWidget", (wbp, unreal.Image.static_class(), "InteractHand", widget("CanvasPanel_4"), -1))
    hand = info.get_editor_property("widget")
brush = hand.get_editor_property("brush")
brush.set_editor_property("resource_object", tex)
hand.set_editor_property("brush", brush)
hand.set_editor_property("color_and_opacity", unreal.LinearColor(1, 1, 1, OPACITY))
hand.set_editor_property("visibility", unreal.SlateVisibility.HIDDEN)
slot = hand.get_editor_property("slot")
half = unreal.Vector2D(0.5, 0.5)
slot.set_anchors(unreal.Anchors(minimum=half, maximum=half))
slot.set_alignment(half)
slot.set_position(unreal.Vector2D(0, 0))
slot.set_size(unreal.Vector2D(SIZE, SIZE))
unreal.BlueprintEditorLibrary.compile_blueprint(wbp)
unreal.EditorAssetLibrary.save_loaded_asset(wbp, False)
unreal.log_warning("HAND done %s %s" % (widget("Crosshair"), hand))
