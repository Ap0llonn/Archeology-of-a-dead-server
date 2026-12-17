"""Import the elevator landing door into /Game/Model3D/ElevatorDoor (editor closed):

    UnrealEditor-Cmd <project>.uproject -run=pythonscript \
        -script=SourceArt/Models/ElevatorDoor/import_ue.py -EnablePlugins=PythonScriptPlugin
"""
import glob
import json
import os

import unreal

SRC = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), "SourceArt/Models/ElevatorDoor")
DST = "/Game/Model3D/ElevatorDoor"
tools = unreal.AssetToolsHelpers.get_asset_tools()
mel = unreal.MaterialEditingLibrary
eal = unreal.EditorAssetLibrary
P = unreal.MaterialProperty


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


# Brushed grain for the stainless parts: local-space noise (moves with a sliding door) stretched along Z
# (fine across, long streaks up and down) that varies colour and roughness.
# name: [grain scale across (1/cm), along Z (1/cm), colour low/high, roughness low/high]
BRUSHED = {
    "Steel":     [1.2, 0.006, 0.94, 1.04, 0.18, 0.30],
    "DoorSteel": [2.0, 0.004, 0.88, 1.06, 0.26, 0.44],
    "Aluminium": [1.5, 0.01, 0.90, 1.05, 0.42, 0.58],
}


def brushed(m, c, g):
    sx, sz, c0, c1, r0, r1 = g
    wp = mel.create_material_expression(m, unreal.MaterialExpressionLocalPosition, -1200, 0)
    k = mel.create_material_expression(m, unreal.MaterialExpressionConstant3Vector, -1200, 150)
    k.set_editor_property("constant", unreal.LinearColor(sx, sx, sz, 1))
    mul = mel.create_material_expression(m, unreal.MaterialExpressionMultiply, -1000, 50)
    mel.connect_material_expressions(wp, "", mul, "A")
    mel.connect_material_expressions(k, "", mul, "B")
    n = mel.create_material_expression(m, unreal.MaterialExpressionNoise, -800, 50)
    n.set_editor_property("scale", 1.0)
    n.set_editor_property("levels", 3)
    n.set_editor_property("output_min", 0.0)
    n.set_editor_property("output_max", 1.0)
    mel.connect_material_expressions(mul, "", n, "Position")
    for (a, b, prop, y) in (([x * c0 for x in c], [x * c1 for x in c], P.MP_BASE_COLOR, 0),
                            (r0, r1, P.MP_ROUGHNESS, 300)):
        lo = mel.create_material_expression(m, unreal.MaterialExpressionConstant3Vector if isinstance(a, list)
                                            else unreal.MaterialExpressionConstant, -600, y)
        hi = mel.create_material_expression(m, unreal.MaterialExpressionConstant3Vector if isinstance(b, list)
                                            else unreal.MaterialExpressionConstant, -600, y + 100)
        if isinstance(a, list):
            lo.set_editor_property("constant", unreal.LinearColor(a[0], a[1], a[2], 1))
            hi.set_editor_property("constant", unreal.LinearColor(b[0], b[1], b[2], 1))
        else:
            lo.set_editor_property("r", a)
            hi.set_editor_property("r", b)
        lerp = mel.create_material_expression(m, unreal.MaterialExpressionLinearInterpolate, -400, y)
        mel.connect_material_expressions(lo, "", lerp, "A")
        mel.connect_material_expressions(hi, "", lerp, "B")
        mel.connect_material_expressions(n, "", lerp, "Alpha")
        mel.connect_material_property(lerp, "", prop)


for name, spec in json.load(open(os.path.join(SRC, "materials.json"))).items():
    m = material("M_ElevatorDoor_" + name)
    c = spec[0]
    if len(spec) > 4:
        m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
        scalar(m, spec[4], P.MP_OPACITY, 600)
    scalar(m, spec[1], P.MP_METALLIC, 150)
    if name in BRUSHED:
        brushed(m, c, BRUSHED[name])
    else:
        colour(m, c, P.MP_BASE_COLOR, 0)
        scalar(m, spec[2], P.MP_ROUGHNESS, 300)
    if len(spec) > 3 and spec[3]:
        colour(m, [x * spec[3] for x in c], P.MP_EMISSIVE_COLOR, 450)
    mel.recompile_material(m)

for fbx in sorted(glob.glob(os.path.join(SRC, "SM_ElevatorDoor_*.fbx"))):
    n = os.path.splitext(os.path.basename(fbx))[0]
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
    b = sm.get_bounding_box()
    geo = sm.get_editor_property("body_setup").get_editor_property("agg_geom")
    unreal.log_warning(f"ED {n} min {b.min.x:.0f},{b.min.y:.0f},{b.min.z:.0f} max {b.max.x:.0f},{b.max.y:.0f},{b.max.z:.0f} "
               f"hulls {len(geo.get_editor_property('convex_elems'))} slots {len(sm.static_materials)}")

eal.save_directory(DST, only_if_is_dirty=False, recursive=True)
unreal.log_warning("ED assets: " + ", ".join(sorted(a.split(".")[-1] for a in eal.list_assets(DST))))
