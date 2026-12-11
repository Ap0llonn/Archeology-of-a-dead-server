"""Import the desk nameplate into /Game/Model3D/NameTag (editor closed):

    UnrealEditor-Cmd <project>.uproject -run=pythonscript \
        -script=SourceArt/Models/NameTag/import_ue.py -EnablePlugins=PythonScriptPlugin -unattended

Makes SM_NameTag (slots Holder and Card), M_NameTag_Holder, M_NameTag_Card (texture parameter "Card"),
one T_NameTag_<Name> texture and one MI_NameTag_<Name> per row of make_cards.STAFF. Safe to run again.
For a new employee: add a row to STAFF, run make_cards.py, this, then place_ue.py.
"""
import json
import os
import sys

import unreal

SRC = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), "SourceArt/Models/NameTag")
sys.path.insert(0, SRC)
from make_cards import STAFF

DST = "/Game/Model3D/NameTag"
tools = unreal.AssetToolsHelpers.get_asset_tools()
mel, eal = unreal.MaterialEditingLibrary, unreal.EditorAssetLibrary
P = unreal.MaterialProperty


def task(file, name, options=None):
    t = unreal.AssetImportTask()
    t.filename, t.destination_path, t.destination_name = os.path.join(SRC, file), DST, name
    t.automated = t.replace_existing = True
    t.save = False
    if options:
        t.options = options
    tools.import_asset_tasks([t])
    a = unreal.load_asset(f"{DST}/{name}")
    assert a, name
    return a


def asset(name, cls, factory):
    path = f"{DST}/{name}"
    return unreal.load_asset(path) if eal.does_asset_exist(path) else tools.create_asset(name, DST, cls, factory)


def constant(m, value, prop, y):
    if isinstance(value, (list, tuple)):
        e = mel.create_material_expression(m, unreal.MaterialExpressionConstant3Vector, -400, y)
        e.set_editor_property("constant", unreal.LinearColor(*value, 1))
    else:
        e = mel.create_material_expression(m, unreal.MaterialExpressionConstant, -400, y)
        e.set_editor_property("r", value)
    mel.connect_material_property(e, "", prop)


# Cards: small textures, never streamed, so the name is sharp the first time the player looks at it.
cards = {}
for name in STAFF:
    t = cards[name] = task(f"T_NameTag_{name}.png", f"T_NameTag_{name}")
    t.set_editor_property("never_stream", True)
    t.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_SHARPEN4)
    eal.save_loaded_asset(t)

holder = asset("M_NameTag_Holder", unreal.Material, unreal.MaterialFactoryNew())
mel.delete_all_material_expressions(holder)
(c, metal, rough), = json.load(open(os.path.join(SRC, "materials.json"))).values()
constant(holder, c, P.MP_BASE_COLOR, 0)
constant(holder, metal, P.MP_METALLIC, 150)
constant(holder, rough, P.MP_ROUGHNESS, 300)
mel.recompile_material(holder)
eal.save_loaded_asset(holder)

card = asset("M_NameTag_Card", unreal.Material, unreal.MaterialFactoryNew())
mel.delete_all_material_expressions(card)
tex = mel.create_material_expression(card, unreal.MaterialExpressionTextureSampleParameter2D, -500, 0)
tex.set_editor_property("parameter_name", "Card")
tex.set_editor_property("texture", cards["Dan"])
mel.connect_material_property(tex, "RGB", P.MP_BASE_COLOR)
constant(card, .72, P.MP_ROUGHNESS, 250)
constant(card, .3, P.MP_SPECULAR, 400)
mel.recompile_material(card)
eal.save_loaded_asset(card)

for name in STAFF:
    mi = asset(f"MI_NameTag_{name}", unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    mel.set_material_instance_parent(mi, card)
    mel.set_material_instance_texture_parameter_value(mi, "Card", cards[name])
    mel.update_material_instance(mi)
    eal.save_loaded_asset(mi)

ui = unreal.FbxImportUI()
ui.import_mesh, ui.import_materials, ui.import_textures, ui.import_as_skeletal = True, False, False, False
ui.mesh_type_to_import = unreal.FBXImportType.FBXIT_STATIC_MESH
d = ui.static_mesh_import_data
d.combine_meshes, d.auto_generate_collision = True, True
d.normal_import_method = unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS
sm = task("SM_NameTag.fbx", "SM_NameTag", ui)
for i, s in enumerate(sm.static_materials):
    sm.set_material(i, unreal.load_asset(f"{DST}/{s.material_slot_name}"))
eal.save_loaded_asset(sm)
b = sm.get_bounding_box()
unreal.log_warning(f"NAMETAG {b.min} {b.max} {[str(s.material_slot_name) for s in sm.static_materials]}")
