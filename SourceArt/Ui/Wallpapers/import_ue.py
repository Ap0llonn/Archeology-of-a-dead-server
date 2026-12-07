"""Imports the station wallpapers and sets one per BP_ComputerScreen in MainOffice.

Close Unreal first, then:
UnrealEditor-Cmd <uproject> -run=pythonscript -script=<this file> -EnablePlugins=PythonScriptPlugin -unattended -nullrhi
"""
import os
import unreal

NAMES = ["Alex", "Amino", "Dan", "Dave", "Jeremy", "Ludovick", "Nicolas", "William"]
HERE = os.path.dirname(os.path.abspath(__file__))
DEST = "/Game/Ui/Computer/Wallpapers"

tasks = []
for name in NAMES:
    task = unreal.AssetImportTask()
    task.filename = os.path.join(HERE, f"T_Wallpaper_{name}.jpg")
    task.destination_path = DEST
    task.automated = task.replace_existing = True
    task.save = False
    tasks.append(task)
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)

for name in NAMES:
    texture = unreal.load_asset(f"{DEST}/T_Wallpaper_{name}")
    texture.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_BC7)
    texture.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_UI)
    texture.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
    unreal.EditorAssetLibrary.save_loaded_asset(texture, False)

levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
levels.load_level("/Game/Maps/MainOffice")
done = []
for actor in unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors():
    for component in actor.get_components_by_class(unreal.OperatingSystemComponent):
        user = component.get_editor_property("station_user_name")
        if user in NAMES:
            actor.modify()
            component.modify()
            component.set_editor_property("wallpaper", unreal.load_asset(f"{DEST}/T_Wallpaper_{user}"))
            done.append(user)
assert sorted(done) == NAMES, f"stations found: {sorted(done)}"
assert levels.save_current_level()
unreal.log_warning(f"Wallpapers set: {sorted(done)}")
