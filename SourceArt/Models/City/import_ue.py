"""Import the city view into /Game/Model3D/City (editor closed):

    UnrealEditor-Cmd <project>.uproject -run=pythonscript \
        -script=SourceArt/Models/City/import_ue.py -EnablePlugins=PythonScriptPlugin
"""
import glob
import os

import unreal

SRC = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), "SourceArt/Models/City")
DST = "/Game/Model3D/City"
tools = unreal.AssetToolsHelpers.get_asset_tools()
mel = unreal.MaterialEditingLibrary
eal = unreal.EditorAssetLibrary
P = unreal.MaterialProperty
E = unreal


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


def node(m, cls, x=0, y=0, **props):
    e = mel.create_material_expression(m, getattr(unreal, "MaterialExpression" + cls), x, y)
    for k, v in props.items():
        e.set_editor_property(k, v)
    return e


def join(a, out, b, pin):
    if not mel.connect_material_expressions(a, out, b, pin):
        unreal.log_error(f"could not connect {a.get_name()}.{out} to {b.get_name()}.{pin}")


def scalar(m, name, v, y):
    return node(m, "ScalarParameter", -700, y, parameter_name=name, default_value=v)


def vector(m, name, c, y):
    return node(m, "VectorParameter", -700, y, parameter_name=name, default_value=unreal.LinearColor(*c, 1))


def mul(m, a, ao, b, bo, y):
    e = node(m, "Multiply", -350, y)
    join(a, ao, e, "A")
    join(b, bo, e, "B")
    return e


def lerp(m, a, b, alpha, ao, y):
    e = node(m, "LinearInterpolate", -200, y)
    join(a, "", e, "A")
    join(b, "", e, "B")
    join(alpha, ao, e, "Alpha")
    return e


for png in sorted(glob.glob(os.path.join(SRC, "T_City_*.png"))):
    n = os.path.splitext(os.path.basename(png))[0]
    task(png, n)
    t = unreal.load_asset(f"{DST}/{n}")
    t.set_editor_property("srgb", False)
    t.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_DEFAULT)
LIN = unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR
WARM = (1.0, .72, .42)

# buildings: window grid with some lit windows
m = material("M_City_Facade")
tex = node(m, "TextureSample", -700, 0, texture=unreal.load_asset(f"{DST}/T_City_Windows"), sampler_type=LIN)
wall = mul(m, vector(m, "Wall", (.3, .29, .27), 250), "", tex, "B", 250)
base = lerp(m, wall, vector(m, "Glass", (.05, .065, .08), 450), tex, "R", 250)
mel.connect_material_property(base, "", P.MP_BASE_COLOR)
mel.connect_material_property(lerp(m, scalar(m, "WallRoughness", .9, 650), scalar(m, "GlassRoughness", .35, 750), tex, "R", 650), "", P.MP_ROUGHNESS)
glow = mul(m, mul(m, vector(m, "LitColour", WARM, 900), "", scalar(m, "LitStrength", .05, 1100), "", 900), "", tex, "G", 950)
mel.connect_material_property(glow, "", P.MP_EMISSIVE_COLOR)
mel.recompile_material(m)
facade = m
for n, wall_c, glass_c in (("Concrete", (.30, .29, .27), (.05, .065, .08)), ("Brick", (.20, .085, .055), (.04, .05, .06)),
                           ("Glass", (.10, .13, .16), (.06, .10, .13)), ("Dark", (.09, .09, .095), (.03, .04, .05))):
    p = f"{DST}/M_City_{n}"
    mi = unreal.load_asset(p) if eal.does_asset_exist(p) else tools.create_asset(
        f"M_City_{n}", DST, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    mel.set_material_instance_parent(mi, facade)
    mel.set_material_instance_vector_parameter_value(mi, "Wall", unreal.LinearColor(*wall_c, 1))
    mel.set_material_instance_vector_parameter_value(mi, "Glass", unreal.LinearColor(*glass_c, 1))
    mel.update_material_instance(mi)

for n, c in (("Roof", (.16, .155, .15)), ("Ground", (.045, .045, .05))):
    m = material("M_City_" + n)
    mel.connect_material_property(vector(m, "Colour", c, 0), "", P.MP_BASE_COLOR)
    mel.connect_material_property(scalar(m, "Roughness", .95, 200), "", P.MP_ROUGHNESS)
    mel.recompile_material(m)

# far skyline: lit, so the sun and the fog colour it like everything else
m = material("M_City_Skyline")
m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
tex = node(m, "TextureSample", -700, 0, texture=unreal.load_asset(f"{DST}/T_City_Skyline"), sampler_type=LIN)
mel.connect_material_property(mul(m, vector(m, "Colour", (.26, .27, .29), 250), "", tex, "R", 250), "", P.MP_BASE_COLOR)
mel.connect_material_property(tex, "A", P.MP_OPACITY_MASK)
mel.connect_material_property(scalar(m, "Roughness", 1, 650), "", P.MP_ROUGHNESS)
mel.connect_material_property(mul(m, mul(m, vector(m, "LitColour", WARM, 900), "", scalar(m, "LitStrength", .05, 1100), "", 900), "", tex, "G", 950), "", P.MP_EMISSIVE_COLOR)
mel.recompile_material(m)

for fbx in sorted(glob.glob(os.path.join(SRC, "SM_City_*.fbx"))):
    n = os.path.splitext(os.path.basename(fbx))[0]
    ui = unreal.FbxImportUI()
    ui.import_mesh, ui.import_materials, ui.import_textures, ui.import_as_skeletal = True, False, False, False
    ui.mesh_type_to_import = unreal.FBXImportType.FBXIT_STATIC_MESH
    d = ui.static_mesh_import_data
    d.combine_meshes, d.auto_generate_collision, d.generate_lightmap_u_vs = True, False, False
    d.normal_import_method = unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS
    task(fbx, n, ui)
    sm = unreal.load_asset(f"{DST}/{n}")
    for i, s in enumerate(sm.static_materials):
        mat = unreal.load_asset(f"{DST}/{s.material_slot_name}")
        if mat:
            sm.set_material(i, mat)
        else:
            unreal.log_error(f"no material for slot {s.material_slot_name} on {n}")
    b = sm.get_bounding_box()
    unreal.log_warning(f"CITY {n} min {b.min.x:.0f},{b.min.y:.0f},{b.min.z:.0f} max {b.max.x:.0f},{b.max.y:.0f},{b.max.z:.0f}")

eal.save_directory(DST, only_if_is_dirty=False, recursive=True)
