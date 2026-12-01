"""Runs inside the Unreal editor (pythonscript commandlet) and creates the game assets.

Imports the six piece meshes (FBX files in Assets/Pieces) and the
generated textures, creates the materials and the empty map. Everything else (room, board, panel)
is built in C++ at runtime. Existing assets are skipped; delete Content/ChessVR to rebuild all.
"""
from pathlib import Path

import unreal

PROJECT = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
ROOT = "/Game/ChessVR"
tools = unreal.AssetToolsHelpers.get_asset_tools()
lib = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary


def log(msg):
    unreal.log(f"CHESSVR: {msg}")


def import_task(source, dest, options=None):
    task = unreal.AssetImportTask()
    task.set_editor_property("filename", str(source))
    task.set_editor_property("destination_path", dest)
    task.set_editor_property("automated", True)
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("save", True)
    if options is not None:
        task.set_editor_property("options", options)
    tools.import_asset_tasks([task])
    return task.get_editor_property("imported_object_paths")


def import_pieces():
    # The legacy FBX path honours FbxImportUI; Interchange would ignore these options.
    unreal.SystemLibrary.execute_console_command(None, "Interchange.FeatureFlags.Import.FBX False")
    for name in ("pawn", "knight", "bishop", "rook", "queen", "king"):
        asset = f"{ROOT}/Pieces/SM_{name.capitalize()}"
        if lib.does_asset_exist(asset):
            continue
        ui = unreal.FbxImportUI()
        ui.set_editor_property("import_mesh", True)
        ui.set_editor_property("import_materials", False)
        ui.set_editor_property("import_textures", False)
        ui.set_editor_property("import_as_skeletal", False)
        ui.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_STATIC_MESH)
        data = ui.get_editor_property("static_mesh_import_data")
        data.set_editor_property("combine_meshes", True)
        data.set_editor_property("auto_generate_collision", False)
        data.set_editor_property("generate_lightmap_u_vs", False)
        data.set_editor_property("convert_scene_unit", True)
        data.set_editor_property("normal_import_method", unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS)
        paths = import_task(PROJECT / "Assets" / "Pieces" / f"{name}.fbx", f"{ROOT}/Pieces", ui)
        if not paths:
            raise RuntimeError(f"import failed: {name}.fbx")
        imported = paths[0].split(".")[0]
        if imported != asset:
            lib.rename_asset(imported, asset)
        mesh = unreal.load_asset(asset)
        box = mesh.get_bounding_box()
        size = box.max - box.min
        log(f"piece {name}: {size.x:.2f} x {size.y:.2f} x {size.z:.2f} cm, min z {box.min.z:.2f}")


def import_textures():
    for png in sorted((PROJECT / "Assets" / "Generated").glob("T_*.png")):
        asset = f"{ROOT}/Textures/{png.stem}"
        if lib.does_asset_exist(asset):
            continue
        import_task(png, f"{ROOT}/Textures")
        tex = unreal.load_asset(asset)
        tex.set_editor_property("srgb", True)
        tex.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_WORLD)
        lib.save_asset(asset)
        log(f"texture {png.stem}")


def import_sounds():
    for wav in sorted((PROJECT / "Assets" / "Generated").glob("S_*.wav")):
        asset = f"{ROOT}/Sounds/{wav.stem}"
        if lib.does_asset_exist(asset):
            continue
        import_task(wav, f"{ROOT}/Sounds")
        log(f"sound {wav.stem}")


def scalar(material, name, value, x, y):
    node = mel.create_material_expression(material, unreal.MaterialExpressionScalarParameter, x, y)
    node.set_editor_property("parameter_name", name)
    node.set_editor_property("default_value", value)
    return node


def vector(material, name, value, x, y):
    node = mel.create_material_expression(material, unreal.MaterialExpressionVectorParameter, x, y)
    node.set_editor_property("parameter_name", name)
    node.set_editor_property("default_value", value)
    return node


def new_material(name):
    path = f"{ROOT}/Materials/{name}"
    if lib.does_asset_exist(path):
        return None, path
    return tools.create_asset(name, f"{ROOT}/Materials", unreal.Material, unreal.MaterialFactoryNew()), path


def create_surface_material():
    """Lit material: texture * tint, with UV scale, per-instance UV offset (board squares) and glow."""
    m, path = new_material("M_Surface")
    if m is None:
        return
    texcoord = mel.create_material_expression(m, unreal.MaterialExpressionTextureCoordinate, -1400, 0)
    uv_scale = scalar(m, "UVScale", 1.0, -1400, 120)
    scaled = mel.create_material_expression(m, unreal.MaterialExpressionMultiply, -1200, 40)
    mel.connect_material_expressions(texcoord, "", scaled, "A")
    mel.connect_material_expressions(uv_scale, "", scaled, "B")

    # Instanced meshes pass a random UV offset in custom data 0 and 1; other meshes read 0.
    offset_u = mel.create_material_expression(m, unreal.MaterialExpressionPerInstanceCustomData, -1400, 260)
    offset_u.set_editor_property("data_index", 0)
    offset_v = mel.create_material_expression(m, unreal.MaterialExpressionPerInstanceCustomData, -1400, 380)
    offset_v.set_editor_property("data_index", 1)
    offset = mel.create_material_expression(m, unreal.MaterialExpressionAppendVector, -1200, 300)
    mel.connect_material_expressions(offset_u, "", offset, "A")
    mel.connect_material_expressions(offset_v, "", offset, "B")
    uv = mel.create_material_expression(m, unreal.MaterialExpressionAdd, -1000, 100)
    mel.connect_material_expressions(scaled, "", uv, "A")
    mel.connect_material_expressions(offset, "", uv, "B")

    tex = mel.create_material_expression(m, unreal.MaterialExpressionTextureSampleParameter2D, -800, 0)
    tex.set_editor_property("parameter_name", "BaseTexture")
    tex.set_editor_property("texture", unreal.load_asset("/Engine/EngineResources/WhiteSquareTexture"))
    mel.connect_material_expressions(uv, "", tex, "UVs")

    tint = vector(m, "Tint", unreal.LinearColor(1, 1, 1, 1), -800, 260)
    color = mel.create_material_expression(m, unreal.MaterialExpressionMultiply, -500, 60)
    mel.connect_material_expressions(tex, "RGB", color, "A")
    mel.connect_material_expressions(tint, "", color, "B")

    rough = scalar(m, "Roughness", 0.5, -500, 260)
    metal = scalar(m, "Metallic", 0.0, -500, 360)
    spec = scalar(m, "Specular", 0.5, -500, 460)
    glow = vector(m, "Glow", unreal.LinearColor(0, 0, 0, 1), -500, 560)

    mel.connect_material_property(color, "", unreal.MaterialProperty.MP_BASE_COLOR)
    mel.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    mel.connect_material_property(metal, "", unreal.MaterialProperty.MP_METALLIC)
    mel.connect_material_property(spec, "", unreal.MaterialProperty.MP_SPECULAR)
    mel.connect_material_property(glow, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    m.set_editor_property("used_with_instanced_static_meshes", True)
    mel.recompile_material(m)
    lib.save_asset(path)
    log("material M_Surface")


def create_glow_material(name, translucent):
    """Unlit color * strength; the translucent one also takes an Opacity parameter."""
    m, path = new_material(name)
    if m is None:
        return
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    color = vector(m, "Color", unreal.LinearColor(1, 0.8, 0.3, 1), -600, 0)
    strength = scalar(m, "Strength", 1.0, -600, 200)
    mult = mel.create_material_expression(m, unreal.MaterialExpressionMultiply, -300, 60)
    mel.connect_material_expressions(color, "", mult, "A")
    mel.connect_material_expressions(strength, "", mult, "B")
    mel.connect_material_property(mult, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    if translucent:
        m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
        opacity = scalar(m, "Opacity", 0.5, -300, 260)
        mel.connect_material_property(opacity, "", unreal.MaterialProperty.MP_OPACITY)
    mel.recompile_material(m)
    lib.save_asset(path)
    log(f"material {name}")


def create_map():
    path = f"{ROOT}/Maps/Room"
    if lib.does_asset_exist(path):
        return
    tools.create_asset("Room", f"{ROOT}/Maps", unreal.World, unreal.WorldFactory())
    lib.save_asset(path)
    log("map Room")


import_pieces()
import_textures()
import_sounds()
create_surface_material()
create_glow_material("M_Glow", False)
create_glow_material("M_Overlay", True)
create_map()
log("content ready")
