"""Imports the interface pictures, the font and the highlight material into /Game/IVI/UI. Run through Tools/BuildArt.ps1 -Stage ui."""
import glob
import os

import unreal

SRC = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))).replace("\\", "/") + "/Saved/ArtSource/UI"
UI = "/Game/IVI/UI"
FONTS = "C:/Program Files/Epic Games/UE_5.8/Engine/Content/Editor/Slate/Fonts"
EAL = unreal.EditorAssetLibrary
TOOLS = unreal.AssetToolsHelpers.get_asset_tools()
LIB = unreal.MaterialEditingLibrary


def task(file, name):
    t = unreal.AssetImportTask()
    t.filename, t.destination_path, t.destination_name = file, UI, name
    t.automated = t.replace_existing = t.save = True
    return t


tasks = [task(f, os.path.splitext(os.path.basename(f))[0]) for f in sorted(glob.glob(SRC + "/T_*.png"))]
TOOLS.import_asset_tasks(tasks)
for t in tasks:
    texture = unreal.load_asset(f"{UI}/{t.destination_name}")
    if not texture:
        raise RuntimeError("ART UI missing " + t.destination_name)
    for key, value in (("compression_settings", unreal.TextureCompressionSettings.TC_EDITOR_ICON), ("lod_group", unreal.TextureGroup.TEXTUREGROUP_UI), ("srgb", True), ("never_stream", True),
                       # icons are drawn much smaller than they are, so they need mip levels to stay smooth
                       ("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_SIMPLE_AVERAGE if t.destination_name.startswith(("T_Icon", "T_Face", "T_Logo", "T_Circle", "T_Ring", "T_Map")) else unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS),
                       ("address_x", unreal.TextureAddress.TA_CLAMP), ("address_y", unreal.TextureAddress.TA_CLAMP)):
        texture.set_editor_property(key, value)
    EAL.save_loaded_asset(texture)

if EAL.does_asset_exist(UI + "/F_UI"):
    EAL.delete_asset(UI + "/F_UI")
font = unreal.IVArtTools.make_font(UI + "/F_UI", FONTS + "/NanumGothicBold.ttf", FONTS + "/NanumGothicExtraBold.ttf")
if not font or not EAL.save_loaded_asset(font):
    raise RuntimeError("ART UI font failed")

# a warm rim that breathes, drawn over whatever the player can use right now
path = UI + "/M_Highlight"
if EAL.does_asset_exist(path):
    EAL.delete_asset(path)
mat = TOOLS.create_asset("M_Highlight", UI, unreal.Material, unreal.MaterialFactoryNew())
for key, value in (("blend_mode", unreal.BlendMode.BLEND_ADDITIVE), ("shading_model", unreal.MaterialShadingModel.MSM_UNLIT), ("used_with_skeletal_mesh", True)):
    mat.set_editor_property(key, value)


def node(cls, x, y, **props):
    n = LIB.create_material_expression(mat, cls, x, y)
    for key, value in props.items():
        n.set_editor_property(key, value)
    return n


def link(a, b, pin):
    if not LIB.connect_material_expressions(a, "", b, pin):
        raise RuntimeError("ART UI pin " + pin)


fresnel = node(unreal.MaterialExpressionFresnel, -900, 0, exponent=2.2, base_reflect_fraction=0.10)
time = node(unreal.MaterialExpressionTime, -1100, 250)
wave = node(unreal.MaterialExpressionSine, -900, 250, period=1.4)
link(time, wave, "")
half = node(unreal.MaterialExpressionMultiply, -700, 250, const_b=0.25)
link(wave, half, "A")
level = node(unreal.MaterialExpressionAdd, -500, 250, const_b=0.75)
link(half, level, "A")
glow = node(unreal.MaterialExpressionMultiply, -300, 100)
link(fresnel, glow, "A")
link(level, glow, "B")
color = node(unreal.MaterialExpressionConstant3Vector, -300, -150, constant=unreal.LinearColor(1.0, 0.50, 0.10, 1))
out = node(unreal.MaterialExpressionMultiply, -100, 0)
link(color, out, "A")
link(glow, out, "B")
LIB.connect_material_property(out, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
LIB.recompile_material(mat)
EAL.save_loaded_asset(mat)
unreal.log(f"ART UI {len(tasks)} pictures")
unreal.log("UI DONE")
