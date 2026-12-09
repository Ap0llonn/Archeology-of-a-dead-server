"""Imports the ending's sounds and postcard into /Game/Features/Ending. Run with the editor closed:
  UnrealEditor-Cmd <project>.uproject -run=pythonscript -script=<this file> -EnablePlugins=PythonScriptPlugin -unattended -nullrhi
"""
import os
import unreal

SRC = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), 'SourceArt/Ending')
DST = '/Game/Features/Ending'
for name in ('S_Ending_Swell.wav', 'S_Ending_Waves.wav', 'S_Ending_Music.wav', 'T_Postcard.png'):
    t = unreal.AssetImportTask()
    t.filename, t.destination_path, t.destination_name = os.path.join(SRC, name), DST, name.split('.')[0]
    t.automated = t.replace_existing = True
    t.save = False
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([t])
    asset = unreal.load_asset(DST + '/' + t.destination_name)
    if name.startswith('S_'):
        asset.set_editor_property('looping', name != 'S_Ending_Swell.wav')
    else:
        asset.set_editor_property('lod_group', unreal.TextureGroup.TEXTUREGROUP_UI)
        asset.set_editor_property('never_stream', True)
        asset.set_editor_property('mip_gen_settings', unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
        asset.set_editor_property('compression_settings', unreal.TextureCompressionSettings.TC_EDITOR_ICON)
    assert unreal.EditorAssetLibrary.save_loaded_asset(asset, only_if_is_dirty=False)
    unreal.log_warning('ENDING %s' % asset.get_path_name())
