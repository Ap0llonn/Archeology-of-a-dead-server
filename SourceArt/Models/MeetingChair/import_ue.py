"""Import the meeting room chair into /Game/Model3D/MeetingChair (editor closed):

    UnrealEditor-Cmd <project>.uproject -run=pythonscript \
        -script=SourceArt/Models/MeetingChair/import_ue.py -EnablePlugins=PythonScriptPlugin -unattended

Makes SM_MeetingChair (UCX collision) and one M_MeetingChair_<Name> per row of materials.json. Safe to run again.
"""
import json
import os

import unreal

SRC = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), "SourceArt/Models/MeetingChair")
DST = "/Game/Model3D/MeetingChair"
tools = unreal.AssetToolsHelpers.get_asset_tools()
mel, eal = unreal.MaterialEditingLibrary, unreal.EditorAssetLibrary
P = unreal.MaterialProperty


def material(name):
    path = f"{DST}/{name}"
    if eal.does_asset_exist(path):
        m = unreal.load_asset(path)
        mel.delete_all_material_expressions(m)
        return m
    return tools.create_asset(name, DST, unreal.Material, unreal.MaterialFactoryNew())


def constant(m, value, prop, y):
    if isinstance(value, (list, tuple)):
        e = mel.create_material_expression(m, unreal.MaterialExpressionConstant3Vector, -400, y)
        e.set_editor_property("constant", unreal.LinearColor(*value, 1))
    else:
        e = mel.create_material_expression(m, unreal.MaterialExpressionConstant, -400, y)
        e.set_editor_property("r", value)
    mel.connect_material_property(e, "", prop)


for name, (c, metal, rough) in json.load(open(os.path.join(SRC, "materials.json"))).items():
    m = material("M_MeetingChair_" + name)
    constant(m, c, P.MP_BASE_COLOR, 0)
    constant(m, metal, P.MP_METALLIC, 150)
    constant(m, rough, P.MP_ROUGHNESS, 300)
    mel.recompile_material(m)
    eal.save_loaded_asset(m)

ui = unreal.FbxImportUI()
ui.import_mesh, ui.import_materials, ui.import_textures, ui.import_as_skeletal = True, False, False, False
ui.mesh_type_to_import = unreal.FBXImportType.FBXIT_STATIC_MESH
d = ui.static_mesh_import_data
d.combine_meshes, d.auto_generate_collision = True, True      # uses the UCX hulls
d.normal_import_method = unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS
t = unreal.AssetImportTask()
t.filename, t.destination_path, t.destination_name = os.path.join(SRC, "SM_MeetingChair.fbx"), DST, "SM_MeetingChair"
t.automated = t.replace_existing = True
t.save = False
t.options = ui
tools.import_asset_tasks([t])
sm = unreal.load_asset(f"{DST}/SM_MeetingChair")
assert sm, "SM_MeetingChair did not import"
for i, s in enumerate(sm.static_materials):
    mat = unreal.load_asset(f"{DST}/{s.material_slot_name}")
    if mat:
        sm.set_material(i, mat)
    else:
        unreal.log_error(f"MEETINGCHAIR no material for slot {s.material_slot_name}")
eal.save_loaded_asset(sm)
b = sm.get_bounding_box()
geo = sm.get_editor_property("body_setup").get_editor_property("agg_geom")
unreal.log_warning(f"MEETINGCHAIR {b.min} {b.max} hulls {len(geo.get_editor_property('convex_elems'))} "
                   f"slots {[str(s.material_slot_name) for s in sm.static_materials]}")
