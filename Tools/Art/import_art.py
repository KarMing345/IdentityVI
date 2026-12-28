"""
Turns Saved/ArtSource into Unreal assets under /Game/IVI/Art: textures, materials, static meshes and skinned characters.
Run through Tools/BuildArt.ps1. Overwrites what it generated before.
"""
import glob
import json
import os
import sys

import unreal

PROJECT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))).replace("\\", "/")
sys.path.insert(0, PROJECT + "/Tools/Art")
import chibi

SRC = PROJECT + "/Saved/ArtSource"
ART = "/Game/IVI/Art"
EAL = unreal.EditorAssetLibrary
TOOLS = unreal.AssetToolsHelpers.get_asset_tools()
LIB = unreal.MaterialEditingLibrary
MP = unreal.MaterialProperty


def must(value, what):
    if not value:
        raise RuntimeError("ART missing: " + what)
    return value


def fresh(path, asset_class, factory):
    if EAL.does_asset_exist(path):
        EAL.delete_asset(path)
    folder, name = path.rsplit("/", 1)
    return must(TOOLS.create_asset(name, folder, asset_class, factory), path)


# ------------------------------------------------------------------ textures
def import_textures():
    tasks = []
    used = {spec[k] for spec in MATERIALS.values() for k in ("tex", "normal") if k in spec}
    for file in sorted(glob.glob(SRC + "/Textures/*.*")):
        if ONLY and os.path.splitext(os.path.basename(file))[0][:-2] not in ONLY:
            continue
        if os.path.splitext(os.path.basename(file))[0][:-2] not in used:
            continue
        task = unreal.AssetImportTask()
        task.filename, task.destination_path = file, ART + "/Textures"
        task.destination_name = "T_" + os.path.splitext(os.path.basename(file))[0]
        task.automated = task.replace_existing = task.save = True
        tasks.append(task)
    TOOLS.import_asset_tasks(tasks)
    for task in tasks:
        texture = must(unreal.load_asset(f"{ART}/Textures/{task.destination_name}"), task.destination_name)
        kind = task.destination_name[-1]
        if kind == "N":
            texture.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP)
        elif kind == "R":
            texture.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_MASKS)
        else:       # Unreal takes bluish pictures for normal maps and drops their blue channel
            texture.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_DEFAULT)
        texture.set_editor_property("srgb", kind == "D")
        texture.set_editor_property("max_texture_size", 1024)      # four clients must fit on one PC
        EAL.save_loaded_asset(texture)


# ------------------------------------------------------------------ materials
def master():
    """Albedo x tint x vertex colour, roughness, normal, metal, rim light, emission and self-fill."""
    mat = fresh(ART + "/M_Surface", unreal.Material, unreal.MaterialFactoryNew())
    mat.set_editor_property("used_with_skeletal_mesh", True)

    def node(cls, x, y, **props):
        n = LIB.create_material_expression(mat, cls, x, y)
        for k, v in props.items():
            n.set_editor_property(k, v)
        return n

    def link(a, b, pin, out=""):
        if not LIB.connect_material_expressions(a, out, b, pin):
            raise RuntimeError(f"ART material pin {pin}")

    def scalar(name, value, x, y):
        return node(unreal.MaterialExpressionScalarParameter, x, y, parameter_name=name, default_value=value)

    def mul(a, b, x, y, out_a="", out_b=""):
        n = node(unreal.MaterialExpressionMultiply, x, y)
        link(a, n, "A", out_a)
        link(b, n, "B", out_b)
        return n

    uv = node(unreal.MaterialExpressionTextureCoordinate, -1500, 0)
    coords = mul(uv, scalar("Tiling", 1.0, -1500, 120), -1300, 0)

    def texture(name, default, sampler, y):
        n = node(unreal.MaterialExpressionTextureSampleParameter2D, -1050, y, parameter_name=name, texture=must(unreal.load_asset(default), default), sampler_type=sampler)
        link(coords, n, "UVs")
        return n

    ST = unreal.MaterialSamplerType
    albedo = texture("Albedo", ART + "/Textures/T_dark_wood_D", ST.SAMPLERTYPE_COLOR, -300)
    normal = texture("Normal", ART + "/Textures/T_dark_wood_N", ST.SAMPLERTYPE_NORMAL, 100)
    rough = texture("Rough", ART + "/Textures/T_dark_wood_R", ST.SAMPLERTYPE_MASKS, 450)

    grey = node(unreal.MaterialExpressionDesaturation, -800, -300)
    link(albedo, grey, "", "RGB")
    link(scalar("Desaturate", 0.0, -1000, -150), grey, "Fraction")
    # Detail 0 = flat painted colour, 1 = full photo texture: this is what keeps the look stylised
    flat = node(unreal.MaterialExpressionLinearInterpolate, -600, -300)
    link(node(unreal.MaterialExpressionVectorParameter, -800, -450, parameter_name="Flat", default_value=unreal.LinearColor(0.5, 0.5, 0.5, 1)), flat, "A")
    link(grey, flat, "B")
    link(scalar("Detail", 1.0, -800, -180), flat, "Alpha")
    tint = node(unreal.MaterialExpressionVectorParameter, -600, -480, parameter_name="Tint", default_value=unreal.LinearColor(1, 1, 1, 1))
    base = mul(mul(flat, tint, -420, -300), node(unreal.MaterialExpressionVertexColor, -420, -480), -240, -300)
    LIB.connect_material_property(base, "", MP.MP_BASE_COLOR)

    bumpy = node(unreal.MaterialExpressionLinearInterpolate, -600, 100)
    link(node(unreal.MaterialExpressionConstant3Vector, -800, 200, constant=unreal.LinearColor(0, 0, 1, 0)), bumpy, "A")
    link(normal, bumpy, "B", "RGB")
    link(scalar("Bump", 1.0, -800, 300), bumpy, "Alpha")
    LIB.connect_material_property(bumpy, "", MP.MP_NORMAL)

    add = node(unreal.MaterialExpressionAdd, -420, 450)
    link(mul(rough, scalar("RoughTexture", 0.5, -800, 560), -600, 450, "R"), add, "A")
    link(scalar("RoughBase", 0.35, -600, 600), add, "B")
    LIB.connect_material_property(add, "", MP.MP_ROUGHNESS)
    LIB.connect_material_property(scalar("Metal", 0.0, -420, 640), "", MP.MP_METALLIC)

    fresnel = node(unreal.MaterialExpressionFresnel, -800, 800, exponent=3.0, base_reflect_fraction=0.0)
    rim = mul(mul(fresnel, node(unreal.MaterialExpressionVectorParameter, -800, 950, parameter_name="RimColor", default_value=unreal.LinearColor(0.25, 0.42, 0.75, 1)), -600, 800),
              scalar("Rim", 0.0, -600, 950), -420, 800)
    glow = mul(node(unreal.MaterialExpressionVectorParameter, -800, 1100, parameter_name="GlowColor", default_value=unreal.LinearColor(1, 1, 1, 1)), scalar("Glow", 0.0, -800, 1250), -600, 1100)
    extra = node(unreal.MaterialExpressionAdd, -300, 1050)
    link(glow, extra, "A")
    link(mul(base, scalar("Fill", 0.0, -600, 1350), -420, 1250), extra, "B")
    total = node(unreal.MaterialExpressionAdd, -240, 900)
    link(rim, total, "A")
    link(extra, total, "B")
    LIB.connect_material_property(total, "", MP.MP_EMISSIVE_COLOR)
    LIB.recompile_material(mat)
    EAL.save_loaded_asset(mat)
    return mat


ONLY = os.environ.get("ART_ONLY", "").split()     # e.g. "emblem Emblem SM_RugRound": import just these new assets

FLAT = dict(tex="grey_plaster_02", Detail=0.0, Bump=0.0, Flat=(1, 1, 1))


def painted(name, **more):
    """A picture made by paint.ps1; Fill keeps it readable in the shade."""
    return dict(dict(tex=name, normal="grey_plaster_02", Bump=0.0, RoughBase=0.6, RoughTexture=0.1, Fill=0.12), **more)


# Fill makes a surface give back part of its own colour: soft, flat shading like in animation
FIGURE = dict(Fill=0.30, Rim=0.10, RimColor=(1.0, 0.95, 0.85))
MATERIALS = {
    # name: texture set and parameters; colours are linear
    "Wood": dict(tex="dark_wood", Detail=0.45, Flat=(0.80, 0.50, 0.26), Tiling=0.7, Bump=0.35, RoughBase=0.35, RoughTexture=0.3),
    "Parquet": dict(tex="herringbone_parquet", Detail=0.55, Flat=(0.70, 0.50, 0.32), Tiling=0.45, Bump=0.35, RoughBase=0.25, RoughTexture=0.5),
    "Terrazzo": dict(tex="marble_01", Detail=0.35, Flat=(0.66, 0.66, 0.62), Tiling=0.35, Bump=0.2, RoughBase=0.2, RoughTexture=0.4, Desaturate=0.5),
    "Paint": dict(tex="grey_plaster_02", Detail=0.12, Flat=(1, 1, 1), Tiling=0.5, Bump=0.25, RoughBase=0.6, RoughTexture=0.3),
    "Stone": dict(tex="grey_plaster_02", Detail=0.5, Flat=(0.8, 0.8, 0.8), Tiling=0.6, RoughBase=0.5, Desaturate=0.7),
    "Leather": dict(tex="brown_leather", Detail=0.2, Flat=(1, 1, 1), Tiling=1.6, Bump=0.3, RoughBase=0.35, RoughTexture=0.3, Desaturate=1.0, Fill=0.08),
    "Book": dict(tex="brown_leather", Detail=0.15, Flat=(1, 1, 1), Tiling=2.0, Bump=0.3, RoughBase=0.4, RoughTexture=0.3, Desaturate=1.0, Fill=0.06),
    "Paper": dict(tex="grey_plaster_02", Detail=0.1, Flat=(1, 1, 1), Bump=0.1, RoughBase=0.75, RoughTexture=0.2),
    "Ink": dict(FLAT, RoughBase=0.6, RoughTexture=0.1),
    "Gloss": dict(FLAT, RoughBase=0.32, RoughTexture=0.05),
    "Brass": dict(FLAT, RoughBase=0.35, RoughTexture=0.1, Metal=0.35),
    "Iron": dict(tex="rusty_metal_02", Detail=0.2, Flat=(0.75, 0.77, 0.8), Desaturate=1.0, Bump=0.3, RoughBase=0.4, RoughTexture=0.3, Metal=0.3),
    "Velvet": dict(tex="poly_wool_herringbone", Detail=0.1, Flat=(1, 1, 1), Desaturate=1.0, Tiling=3.0, RoughBase=0.75, RoughTexture=0.2, Fill=0.15),
    "Leaf": dict(FLAT, RoughBase=0.45, RoughTexture=0.1, Fill=0.10),
    "Glass": dict(FLAT, Flat=(0.35, 0.60, 0.72), RoughBase=0.08, RoughTexture=0.0, Fill=0.25),
    # characters
    "Cloth": dict(tex="poly_wool_herringbone", Detail=0.12, Flat=(1, 1, 1), Desaturate=1.0, Tiling=4.0, Bump=0.35, RoughBase=0.7, RoughTexture=0.2, **FIGURE),
    "Skin": dict(FLAT, RoughBase=0.65, RoughTexture=0.1, **FIGURE),
    "Hair": dict(FLAT, RoughBase=0.6, RoughTexture=0.1, **dict(FIGURE, Fill=0.42)),
    "Outline": dict(FLAT, RoughBase=1.0, RoughTexture=0.0, Fill=0.2),
    # pictures
    "Rug0": painted("rug0", RoughBase=0.85, Fill=0.0),
    "Rug1": painted("rug1", RoughBase=0.85, Fill=0.0),
    "Emblem": painted("emblem", RoughBase=0.85, Fill=0.0),
    "Poster0": painted("poster0"),
    "Poster1": painted("poster1"),
    "Poster2": painted("poster2"),
    "Board": painted("board"),
    "Detention": painted("detention", Fill=0.3),
    "Exit": painted("exit", Fill=1.6),
    "View": painted("view", Tint=(0.5, 0.5, 0.5), Fill=1.1),
    "Screen": painted("screen", Tint=(0.5, 0.5, 0.5), RoughBase=0.2, Fill=2.6),
    "ScreenDone": painted("screendone", Tint=(0.5, 0.5, 0.5), RoughBase=0.2, Fill=2.6),
    # emissive
    "LampWhite": dict(FLAT, Glow=3.2, GlowColor=(1.0, 0.86, 0.62)),
    "LampOff": dict(FLAT, Flat=(0.55, 0.58, 0.62)),
    "LampWarm": dict(FLAT, Glow=7.0, GlowColor=(1.0, 0.70, 0.34)),
    "BulbPink": dict(FLAT, Glow=5.0, GlowColor=(1.0, 0.36, 0.30)),
    "BulbMint": dict(FLAT, Glow=4.0, GlowColor=(0.35, 1.0, 0.70)),
    "KeypadGlow": dict(FLAT, Flat=(0.01, 0.03, 0.015), Glow=2.0, GlowColor=(0.10, 0.90, 0.35)),
    "VentGlow": dict(FLAT, Glow=4.0, GlowColor=(1.0, 0.55, 0.10)),
}
MATERIALS.update({f"Face{n}": painted(f"face{n}", RoughBase=0.65, **FIGURE) for n in ("Teacher", "Scholar", "Athlete", "Monitor")})

def make_materials():
    parent = must(unreal.load_asset(ART + "/M_Surface"), "M_Surface") if ONLY else master()
    for name, spec in MATERIALS.items():
        if ONLY and name not in ONLY:
            continue
        inst = fresh(f"{ART}/MI_{name}", unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
        LIB.set_material_instance_parent(inst, parent)
        spec = dict(spec)
        tex = spec.pop("tex")
        other = spec.pop("normal", tex)
        for param, source, kind in (("Albedo", tex, "D"), ("Normal", other, "N"), ("Rough", other, "R")):
            LIB.set_material_instance_texture_parameter_value(inst, param, must(unreal.load_asset(f"{ART}/Textures/T_{source}_{kind}"), source + kind))
        for key, value in spec.items():
            if isinstance(value, tuple):
                LIB.set_material_instance_vector_parameter_value(inst, key, unreal.LinearColor(*value, 1))
            else:
                LIB.set_material_instance_scalar_parameter_value(inst, key, value)
        EAL.save_loaded_asset(inst)


# ------------------------------------------------------------------ meshes
def build(path):
    data = json.load(open(path))
    mesh = unreal.DynamicMesh()
    materials, weights = [], []
    for index, part in enumerate(data["parts"]):
        v, n, c, uv, t = part["v"], part["n"], part["c"], part["uv"], part["t"]
        buffers = unreal.GeometryScriptSimpleMeshBuffers()
        buffers.vertices = [unreal.Vector(v[i], v[i + 1], v[i + 2]) for i in range(0, len(v), 3)]
        buffers.normals = [unreal.Vector(n[i], n[i + 1], n[i + 2]) for i in range(0, len(n), 3)]
        buffers.vertex_colors = [unreal.LinearColor(c[i], c[i + 1], c[i + 2], 1) for i in range(0, len(c), 3)]
        buffers.uv0 = [unreal.Vector2D(uv[i], uv[i + 1]) for i in range(0, len(uv), 2)]
        buffers.triangles = [unreal.IntVector(t[i], t[i + 1], t[i + 2]) for i in range(0, len(t), 3)]
        unreal.GeometryScript_MeshEdits.append_buffers_to_mesh(mesh, buffers, index)
        materials.append(must(unreal.load_asset(f"{ART}/MI_{part['mat']}"), part["mat"]))
        weights += part["w"]
    return data["name"], mesh, materials, weights


def static_meshes():
    for folder in ("Meshes", "Building", "Characters"):
        for path in sorted(glob.glob(f"{SRC}/{folder}/SM_*.json")):
            if ONLY and os.path.splitext(os.path.basename(path))[0] not in ONLY:
                continue
            name, mesh, materials, _ = build(path)
            target = f"{ART}/{'Building' if folder == 'Building' else 'Meshes'}/{name}"
            if EAL.does_asset_exist(target):
                EAL.delete_asset(target)
            options = unreal.GeometryScriptCreateNewStaticMeshAssetOptions()
            options.enable_recompute_normals = False
            options.enable_recompute_tangents = True
            options.enable_collision = False
            asset = unreal.GeometryScript_NewAssetUtils.create_new_static_mesh_asset_from_mesh(mesh, target, options)
            asset = next(a for a in (asset if isinstance(asset, tuple) else (asset,)) if isinstance(a, unreal.StaticMesh))
            asset.set_editor_property("static_materials", [unreal.StaticMaterial(material_interface=m, material_slot_name=f"M{i}") for i, m in enumerate(materials)])
            EAL.save_loaded_asset(asset)
    unreal.log("ART static meshes done")


def chibi_bones(manny):
    """A copy of the mannequin whose bones are moved to the chibi positions; the characters take their bones from it."""
    path = f"{ART}/Characters/SKM_ChibiBones"
    if EAL.does_asset_exist(path):
        EAL.delete_asset(path)
    copy = must(EAL.duplicate_asset(manny.get_path_name(), path), path)
    tool = unreal.SkeletonModifier()
    must(tool.set_skeletal_mesh(copy), "skeleton modifier")
    want, names, local, world = chibi.positions(), [], [], {}
    for bone in tool.get_all_bone_names():      # parents come first
        key, parent = str(bone), str(tool.get_parent_name(bone))
        world[key] = unreal.Transform(location=unreal.Vector(*want[key]), rotation=tool.get_bone_transform(bone, True).rotation.rotator())
        names.append(bone)
        local.append(unreal.MathLibrary.make_relative_transform(world[key], world[parent]) if parent in world else world[key])
    must(tool.set_bones_transforms(names, local, True), "move bones")
    must(tool.commit_skeleton_to_skeletal_mesh(), "commit bones")
    check = unreal.SkeletonModifier()
    check.set_skeletal_mesh(copy)
    for bone in ("head", "hand_l", "foot_r"):
        found = check.get_bone_transform(bone, True).translation
        if max(abs(a - b) for a, b in zip((found.x, found.y, found.z), want[bone])) > 0.1:
            raise RuntimeError(f"ART bone {bone} is at {found}, wanted {want[bone]}")
    return copy


def characters():
    manny = must(unreal.load_asset("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple"), "Manny")
    skeleton = manny.get_editor_property("skeleton")
    must(unreal.IVArtTools.keep_mesh_proportions(skeleton), "retargeting")
    EAL.save_loaded_asset(skeleton)
    source = chibi_bones(manny)
    reference = unreal.DynamicMesh()
    unreal.GeometryScript_AssetUtils.copy_mesh_from_skeletal_mesh(source, reference, unreal.GeometryScriptCopyMeshFromAssetOptions(), unreal.GeometryScriptMeshReadLOD())
    bones = unreal.GeometryScript_BoneWeights
    for path in sorted(glob.glob(SRC + "/Characters/SKM_*.json")):
        name, mesh, materials, weights = build(path)
        bones.copy_bones_from_mesh(reference, mesh)
        bones.mesh_create_bone_weights(mesh)
        index = {}
        for vertex, row in enumerate(weights):
            entry = []
            for bone, weight in row.items():
                if bone not in index:
                    found = bones.get_bone_index(mesh, bone)
                    index[bone] = next(x for x in (found if isinstance(found, tuple) else (found,)) if isinstance(x, int) and not isinstance(x, bool))
                    if index[bone] < 0:
                        raise RuntimeError("ART unknown bone " + bone)
                entry.append(unreal.GeometryScriptBoneWeight(index[bone], weight))
            bones.set_vertex_bone_weights(mesh, vertex, entry)
        target = f"{ART}/Characters/{name}"
        if EAL.does_asset_exist(target):
            EAL.delete_asset(target)
        options = unreal.GeometryScriptCreateNewSkeletalMeshAssetOptions()
        options.enable_recompute_normals = False
        options.enable_recompute_tangents = True
        options.use_mesh_bone_proportions = True
        options.materials = {f"M{i}": m for i, m in enumerate(materials)}
        asset = unreal.GeometryScript_NewAssetUtils.create_new_skeletal_mesh_asset_from_mesh(mesh, skeleton, target, options)
        asset = next(a for a in (asset if isinstance(asset, tuple) else (asset,)) if isinstance(a, unreal.SkeletalMesh))
        used = asset.get_editor_property("materials")
        unreal.log(f"ART {name}: {len(weights)} vertices, bones {index}, slots {[str(m.material_interface.get_name()) if m.material_interface else None for m in used]}")
        # no physics asset: the mannequin one has the wrong size and nothing in the game uses it
        check = unreal.SkeletonModifier()
        check.set_skeletal_mesh(asset)
        unreal.log(f"ART {name} head bone at {check.get_bone_transform('head', True).translation}")
        EAL.save_loaded_asset(asset)
    EAL.delete_asset(f"{ART}/Characters/SKM_ChibiBones")


stages = os.environ.get("ART_STAGES", "textures materials meshes characters").split()
if "textures" in stages:
    import_textures()
if "materials" in stages:
    make_materials()
if "meshes" in stages:
    static_meshes()
if "characters" in stages:
    characters()
unreal.log("ART DONE")
