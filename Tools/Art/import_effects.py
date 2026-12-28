"""
Small effects made here from scratch: the stars over a stunned teacher, students' footprints and the glow of the red chairs.
Run through Tools/BuildArt.ps1 -Stage effects. Overwrites only what it generated before.
"""
import math

import unreal

ART, UI = "/Game/IVI/Art", "/Game/IVI/UI"
EAL = unreal.EditorAssetLibrary
TOOLS = unreal.AssetToolsHelpers.get_asset_tools()
LIB = unreal.MaterialEditingLibrary
MP = unreal.MaterialProperty


def fresh_material(folder, name, **props):
    path = f"{folder}/{name}"
    if EAL.does_asset_exist(path):
        EAL.delete_asset(path)
    mat = TOOLS.create_asset(name, folder, unreal.Material, unreal.MaterialFactoryNew())
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    for key, value in props.items():
        mat.set_editor_property(key, value)

    def node(cls, **values):
        n = LIB.create_material_expression(mat, cls, -400, 0)
        for key, value in values.items():
            n.set_editor_property(key, value)
        return n

    def link(a, b, pin, out=""):
        if not LIB.connect_material_expressions(a, out, b, pin):
            raise RuntimeError(f"ART {name} pin {pin}")

    def mul(a, b):
        n = node(unreal.MaterialExpressionMultiply)
        link(a, n, "A")
        if isinstance(b, (int, float)):
            n.set_editor_property("const_b", b)
        else:
            link(b, n, "B")
        return n

    def finish(color, opacity=None):
        LIB.connect_material_property(color, "", MP.MP_EMISSIVE_COLOR)
        if opacity:
            LIB.connect_material_property(opacity, "", MP.MP_OPACITY)
        LIB.recompile_material(mat)
        EAL.save_loaded_asset(mat)
        return mat
    return node, link, mul, finish


# stars: their own colours, always bright
node, link, mul, finish = fresh_material(ART, "M_StunStar", two_sided=True)
STAR = finish(mul(node(unreal.MaterialExpressionVertexColor), 1.6))

# footprints: the game fades each one through custom primitive data 0
node, link, mul, finish = fresh_material(ART, "M_Footprint", two_sided=True, blend_mode=unreal.BlendMode.BLEND_TRANSLUCENT)
fade = node(unreal.MaterialExpressionScalarParameter, parameter_name="Fade", default_value=1.0, use_custom_primitive_data=True, primitive_data_index=0)
FOOTPRINT = finish(node(unreal.MaterialExpressionConstant3Vector, constant=unreal.LinearColor(1.0, 0.27, 0.06, 1)), mul(fade, 0.85))

# chairs: drawn over the chair and through walls
node, link, mul, finish = fresh_material(UI, "M_ChairGlow", blend_mode=unreal.BlendMode.BLEND_TRANSLUCENT, disable_depth_test=True)
color = node(unreal.MaterialExpressionVectorParameter, parameter_name="Color", default_value=unreal.LinearColor(1, 0.56, 0.1, 1))
wave = node(unreal.MaterialExpressionSine, period=1.4)
link(node(unreal.MaterialExpressionTime), wave, "")
level = node(unreal.MaterialExpressionAdd, const_b=0.85)
link(mul(wave, 0.15), level, "A")
rim = node(unreal.MaterialExpressionFresnel, exponent=1.6, base_reflect_fraction=0.35)
finish(mul(color, 1.4), mul(mul(rim, level), 0.75))


def save_mesh(name, material, vertices, colors, triangles):
    mesh = unreal.DynamicMesh()
    buffers = unreal.GeometryScriptSimpleMeshBuffers()
    # every triangle has its own corners, so edges stay sharp
    buffers.vertices = [unreal.Vector(*vertices[i]) for t in triangles for i in t]
    buffers.normals = [unreal.Vector(0, 0, 1) for t in triangles for _ in t]
    buffers.vertex_colors = [unreal.LinearColor(*colors[i], 1) for t in triangles for i in t]
    buffers.uv0 = [unreal.Vector2D(0, 0) for t in triangles for _ in t]
    buffers.triangles = [unreal.IntVector(3 * k, 3 * k + 1, 3 * k + 2) for k in range(len(triangles))]
    unreal.GeometryScript_MeshEdits.append_buffers_to_mesh(mesh, buffers, 0)
    target = f"{ART}/Meshes/{name}"
    if EAL.does_asset_exist(target):
        EAL.delete_asset(target)
    options = unreal.GeometryScriptCreateNewStaticMeshAssetOptions()
    options.enable_recompute_normals = False
    options.enable_recompute_tangents = True
    options.enable_collision = False
    made = unreal.GeometryScript_NewAssetUtils.create_new_static_mesh_asset_from_mesh(mesh, target, options)
    made = next(a for a in (made if isinstance(made, tuple) else (made,)) if isinstance(a, unreal.StaticMesh))
    made.set_editor_property("static_materials", [unreal.StaticMaterial(material_interface=material, material_slot_name="M0")])
    if not EAL.save_loaded_asset(made):
        raise RuntimeError("ART could not save " + name)


def star():
    """Standing in the YZ plane: a puffy yellow star with a flat dark star behind it as outline, the same from both sides."""
    v, c, t = [], [], []

    def outline(outer, inner):
        return [((outer if k % 2 == 0 else inner) * math.sin(k * math.pi / 5), (outer if k % 2 == 0 else inner) * math.cos(k * math.pi / 5)) for k in range(10)]
    for sign in (-1, 1):
        base = len(v)
        v.append((4.5 * sign, 0, 0))
        c.append((1.0, 0.80, 0.22))
        for k, (y, z) in enumerate(outline(12.5, 6.6)):
            v.append((1.2 * sign, y, z))
            c.append((1.0, 0.62, 0.08) if k % 2 == 0 else (0.95, 0.42, 0.03))
        t += [(base, base + 1 + k, base + 1 + (k + 1) % 10) for k in range(10)]
        base = len(v)
        v.append((0.5 * sign, 0, 0))
        v += [(0.5 * sign, y, z) for y, z in outline(16.0, 8.8)]
        c += [(0.16, 0.05, 0.01)] * 11
        t += [(base, base + 1 + k, base + 1 + (k + 1) % 10) for k in range(10)]
    save_mesh("SM_StunStar", STAR, v, c, t)


def ring():
    """Three swooshes on the path of the stars, thin at the back end."""
    v, c, t = [], [], []
    for arc in range(3):
        for k in range(13):
            a = math.radians(120 * arc - 28 - 62 * k / 12)
            thick = 1.5 * (1 - k / 12) + 0.15
            base = len(v)
            v += [((44 + dr) * math.cos(a), (44 + dr) * math.sin(a), dz) for dr, dz in ((thick, 0), (0, thick), (-thick, 0), (0, -thick))]
            c += [(1.0, 0.72, 0.30)] * 4
            if k:
                for s in range(4):
                    p, q = base + s, base + (s + 1) % 4
                    t += [(p, q, q - 4), (p, q - 4, p - 4)]
    save_mesh("SM_StunRing", STAR, v, c, t)


def footprint():
    """A right shoe pointing along +X, 27 cm: sole and heel."""
    v, c, t = [], [], []
    sole = [(13.5, -0.5), (12, 2.8), (8, 4.7), (3, 4.6), (-1.5, 3.2), (-2.2, 0), (-1.8, -2.6), (3, -3.6), (8, -4.0), (12, -3.2)]
    heel = [(-4.4, 2.7), (-9, 3.1), (-12, 2.0), (-13.2, 0), (-12, -2.0), (-9, -3.0), (-4.4, -2.5)]
    for shape in (sole, heel):
        base = len(v)
        v.append((sum(x for x, _ in shape) / len(shape), sum(y for _, y in shape) / len(shape), 0))
        v += [(x, y, 0) for x, y in shape]
        c += [(1, 1, 1)] * (len(shape) + 1)
        t += [(base, base + 1 + k, base + 1 + (k + 1) % len(shape)) for k in range(len(shape))]
    save_mesh("SM_Footprint", FOOTPRINT, v, c, t)


star()
ring()
footprint()
unreal.log("ART effects")
unreal.log("EFFECTS DONE")
