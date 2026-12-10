"""Import the office storage set into /Game/Model3D/OfficeStorage (editor closed):

    UnrealEditor-Cmd <project>.uproject -run=pythonscript \
        -script=<absolute path>/SourceArt/Models/OfficeStorage/import_ue.py -EnablePlugins=PythonScriptPlugin

Set OFFICE_STORAGE_ONLY=<prefixes, separated by commas> to import only those meshes (for example Credenza,Cabinet,Item)
and leave the materials and the rest alone.
"""
import glob
import json
import os

import unreal

SRC = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), "SourceArt/Models/OfficeStorage")
DST = "/Game/Model3D/OfficeStorage"
tools = unreal.AssetToolsHelpers.get_asset_tools()
mel = unreal.MaterialEditingLibrary
eal = unreal.EditorAssetLibrary
P = unreal.MaterialProperty
ONLY = tuple("SM_OfficeStorage_" + p for p in os.environ.get("OFFICE_STORAGE_ONLY", "").split(",") if p)


def task(path, name, options=None):
    t = unreal.AssetImportTask()
    t.filename, t.destination_path, t.destination_name = path, DST, name
    t.automated = t.replace_existing = True
    t.save = False
    if options:
        t.options = options
    tools.import_asset_tasks([t])


def material(name):
    path = f"{DST}/{name}"
    if eal.does_asset_exist(path):
        m = unreal.load_asset(path)
        mel.delete_all_material_expressions(m)
        return m
    return tools.create_asset(name, DST, unreal.Material, unreal.MaterialFactoryNew())


def scalar(m, v, prop, y):
    e = mel.create_material_expression(m, unreal.MaterialExpressionConstant, -400, y)
    e.set_editor_property("r", v)
    mel.connect_material_property(e, "", prop)


def colour(m, c, prop, y):
    e = mel.create_material_expression(m, unreal.MaterialExpressionConstant3Vector, -400, y)
    e.set_editor_property("constant", unreal.LinearColor(c[0], c[1], c[2], 1))
    mel.connect_material_property(e, "", prop)


for name, spec in json.load(open(os.path.join(SRC, "materials.json"))).items():
    if ONLY and eal.does_asset_exist(f"{DST}/M_OfficeStorage_{name}"):
        continue
    m = material("M_OfficeStorage_" + name)
    c = spec[0]
    if len(spec) > 4:
        m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
        scalar(m, spec[4], P.MP_OPACITY, 600)
    colour(m, c, P.MP_BASE_COLOR, 0)
    scalar(m, spec[1], P.MP_METALLIC, 150)
    scalar(m, spec[2], P.MP_ROUGHNESS, 300)
    if len(spec) > 3 and spec[3]:
        colour(m, [x * spec[3] for x in c], P.MP_EMISSIVE_COLOR, 450)
    mel.recompile_material(m)

for fbx in sorted(glob.glob(os.path.join(SRC, "SM_OfficeStorage_*.fbx"))):
    n = os.path.splitext(os.path.basename(fbx))[0]
    if ONLY and not n.startswith(ONLY):
        continue
    ui = unreal.FbxImportUI()
    ui.import_mesh, ui.import_materials, ui.import_textures, ui.import_as_skeletal = True, False, False, False
    ui.mesh_type_to_import = unreal.FBXImportType.FBXIT_STATIC_MESH
    d = ui.static_mesh_import_data
    d.combine_meshes, d.auto_generate_collision = True, True  # uses the UCX hulls
    d.normal_import_method = unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS
    task(fbx, n, ui)
    sm = unreal.load_asset(f"{DST}/{n}")
    for i, s in enumerate(sm.static_materials):
        slot = str(s.material_slot_name)
        mat = unreal.load_asset(f"{DST}/{slot}")
        if mat:
            sm.set_material(i, mat)
        else:
            unreal.log_error(f"no material for slot {slot} on {n}")
    eal.save_loaded_asset(sm, False)
    b = sm.get_bounding_box()
    geo = sm.get_editor_property("body_setup").get_editor_property("agg_geom")
    unreal.log_warning(f"OS {n} min {b.min.x:.0f},{b.min.y:.0f},{b.min.z:.0f} max {b.max.x:.0f},{b.max.y:.0f},{b.max.z:.0f} "
               f"hulls {len(geo.get_editor_property('convex_elems'))} slots {len(sm.static_materials)}")

if not ONLY:
    eal.save_directory(DST, only_if_is_dirty=False, recursive=True)
unreal.log_warning("OS assets: " + ", ".join(sorted(a.split(".")[-1] for a in eal.list_assets(DST))))
