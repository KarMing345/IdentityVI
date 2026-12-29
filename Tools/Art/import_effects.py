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


# computers and door keypads: a soft line around everything the game draws into the custom stencil, also through walls. 1 = blue, 2 = green
OUTLINE = """
const float2 Step = GetSceneTextureBufferSize(PPI_CustomStencil).zw * max(1.0, GetSceneTextureViewSize(PPI_CustomStencil).y / 1080.0);
const float2 UV = GetDefaultSceneTextureUV(Parameters, PPI_CustomStencil);
const float Here = SceneTextureLookup(UV, PPI_CustomStencil, false).r;
float Near = 0;
for (int i = 0; i < 24; ++i)
{
	const float Angle = 6.2831853 * i / 12.0;
	const float2 At = UV + float2(cos(Angle), sin(Angle)) * Step * (i < 12 ? 1.3 : 2.6);
	Near = max(Near, SceneTextureLookup(ClampSceneTextureUV(At, PPI_CustomStencil), PPI_CustomStencil, false).r);
}
const float3 Color = max(Near, Here) > 1.5 ? float3(0.35, 1.3, 0.65) : float3(0.40, 0.95, 1.7);
return lerp(Scene.rgb, Color, Here > 0.5 ? 0 : 0.55 * saturate(Near));
"""


def outline():
    # the Stencil pin is not read, but without that node Unreal does not draw the custom stencil at all
    path = f"{UI}/M_Outline"
    if EAL.does_asset_exist(path):
        EAL.delete_asset(path)
    mat = TOOLS.create_asset("M_Outline", UI, unreal.Material, unreal.MaterialFactoryNew())
    mat.set_editor_property("material_domain", unreal.MaterialDomain.MD_POST_PROCESS)
    mat.set_editor_property("blendable_location", unreal.BlendableLocation.BL_SCENE_COLOR_AFTER_DOF)
    code = LIB.create_material_expression(mat, unreal.MaterialExpressionCustom, -300, 0)
    inputs = []
    for name in ("Scene", "Stencil"):
        pin = unreal.CustomInput()
        pin.set_editor_property("input_name", name)
        inputs.append(pin)
    code.set_editor_property("inputs", inputs)
    code.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    code.set_editor_property("code", OUTLINE)
    for name, source in (("Scene", unreal.SceneTextureId.PPI_POST_PROCESS_INPUT0), ("Stencil", unreal.SceneTextureId.PPI_CUSTOM_STENCIL)):
        texture = LIB.create_material_expression(mat, unreal.MaterialExpressionSceneTexture, -700, 0)
        texture.set_editor_property("scene_texture_id", source)
        if not LIB.connect_material_expressions(texture, "Color", code, name):
            raise RuntimeError("ART M_Outline pin " + name)
    LIB.connect_material_property(code, "", MP.MP_EMISSIVE_COLOR)
    LIB.recompile_material(mat)
    EAL.save_loaded_asset(mat)


outline()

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


def save_mesh(name, material, vertices, colors, triangles, normals=None):
    mesh = unreal.DynamicMesh()
    buffers = unreal.GeometryScriptSimpleMeshBuffers()
    # every triangle has its own corners, so edges stay sharp
    buffers.vertices = [unreal.Vector(*vertices[i]) for t in triangles for i in t]
    buffers.normals = [unreal.Vector(*normals[i]) if normals else unreal.Vector(0, 0, 1) for t in triangles for i in t]
    buffers.vertex_colors = [unreal.LinearColor(*(tuple(colors[i]) + (1,))[:4]) for t in triangles for i in t]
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


# abilities: colour and opacity come from custom primitive data 0-3, the soft edges from the vertex alpha
def ability_material(name, rim=None, **props):
    node, link, mul, finish = fresh_material(ART, name, blend_mode=unreal.BlendMode.BLEND_TRANSLUCENT, **props)
    paint = node(unreal.MaterialExpressionVectorParameter, parameter_name="Paint", default_value=unreal.LinearColor(1, 0.3, 0.03, 1), use_custom_primitive_data=True, primitive_data_index=0)
    level = node(unreal.MaterialExpressionMultiply)
    link(paint, level, "A", "A")
    if rim:
        link(node(unreal.MaterialExpressionFresnel, exponent=rim[0], base_reflect_fraction=rim[1]), level, "B")
    else:
        link(node(unreal.MaterialExpressionVertexColor), level, "B", "A")
    return finish(mul(paint, 3.0), level)


FX = ability_material("M_Fx", two_sided=True)
FX_THROUGH = ability_material("M_FxThrough", two_sided=True, disable_depth_test=True)
FX_RIM = ability_material("M_FxRim", rim=(1.8, 0.10), used_with_skeletal_mesh=True)

# roll call: the edge of a student's body, seen through walls
node, link, mul, finish = fresh_material(ART, "M_FxOutline", blend_mode=unreal.BlendMode.BLEND_TRANSLUCENT, disable_depth_test=True, used_with_skeletal_mesh=True)
finish(node(unreal.MaterialExpressionConstant3Vector, constant=unreal.LinearColor(4.0, 0.35, 0.22, 1)), node(unreal.MaterialExpressionFresnel, exponent=2.2, base_reflect_fraction=0.12))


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


def grid(name, rows, material=None, normals=None):
    """Rows of (x, y, z, opacity) with the same length become a surface."""
    v, n = [p for row in rows for p in row], len(rows[0])
    t = []
    for r in range(len(rows) - 1):
        for k in range(n - 1):
            a, b = r * n + k, (r + 1) * n + k
            t += [(a, a + 1, b + 1), (a, b + 1, b)]
    save_mesh(name, material or FX, [p[:3] for p in v], [(1, 1, 1, p[3]) for p in v], t, normals)


def polar(radius, degrees, z, alpha):
    a = math.radians(degrees)
    return (radius * math.cos(a), radius * math.sin(a), z, alpha)


def ability_shapes():
    """Unit shapes: 100 cm radius, scaled by the game."""
    turn = [360 * k / 72 for k in range(73)]
    grid("SM_FxRing", [[polar(r, d, 0, a) for d in turn] for r, a in ((62, 0.0), (86, 0.35), (93, 1.0), (97, 1.0), (100, 0.0))])
    # half angle of "No running!"
    fan = [-15, -14.3, -10, -5, 0, 5, 10, 14.3, 15]
    grid("SM_FxFan", [[polar(r, d, 0, 1.0 if edge or abs(d) == 15 else 0.38) for d in fan] for r, edge in ((5, False), (40, False), (97.5, False), (98, True), (100, True))])
    arc = [-15 + 30 * k / 16 for k in range(17)]
    grid("SM_FxArc", [[polar(r, d, z, a * math.cos(math.radians(d * 5.8))) for d in arc] for r, z, a in ((98, -11, 0.0), (100, -5, 1.0), (100, 5, 1.0), (98, 11, 0.0))])

    def ball(name, material):
        rows = [[(100 * math.cos(b) * math.cos(a), 100 * math.cos(b) * math.sin(a), 100 * math.sin(b), 1.0) for a in (2 * math.pi * k / 24 for k in range(25))] for b in (math.pi * (0.5 - r / 12) for r in range(13))]     # from the top down, so the outside is the front
        grid(name, rows, material, [tuple(c / 100 for c in p[:3]) for row in rows for p in row])
    ball("SM_FxOrb", FX)
    ball("SM_FxBubble", FX_RIM)
    v, c, t = [], [], []
    for flat in (True, False):
        for x, w, a in ((-50, 0.4, 0.0), (0, 2.6, 1.0), (50, 0.6, 0.0)):
            v += [(x, w, 0), (x, -w, 0)] if flat else [(x, 0, w), (x, 0, -w)]
            c += [(1, 1, 1, a)] * 2
        base = len(v) - 6
        for k in (0, 2):
            t += [(base + k, base + k + 1, base + k + 3), (base + k, base + k + 3, base + k + 2)]
    save_mesh("SM_FxStreak", FX, v, c, t)
    save_mesh("SM_FxChevron", FX, [(14, 0, 0), (0, 0, 0), (-10, 22, 0), (-24, 22, 0), (-10, -22, 0), (-24, -22, 0)], [(1, 1, 1, 1)] * 2 + [(1, 1, 1, 0.5)] * 4,
              [(0, 2, 3), (0, 3, 1), (0, 1, 5), (0, 5, 4)])
    grid("SM_FxPillar", [[polar(100, d, z, a) for d in turn[::3]] for z, a in ((0, 0.30), (120, 0.16), (320, 0.0))], FX_THROUGH)


def teacher_cues():
    """Flat comic marks in the YZ plane. The game turns each one toward the camera."""
    def mark(name, paths):
        vertices, triangles = [], []
        for points, width in paths:
            for (x, y), (u, v) in zip(points, points[1:]):
                k = len(vertices)
                length = math.hypot(u-x, v-y)
                a, b = (y-v)*width/length, (u-x)*width/length
                vertices.extend([(0, x+a, y+b), (0, x-a, y-b), (0, u-a, v-b), (0, u+a, v+b)])
                triangles.extend([(k, k+1, k+2), (k, k+2, k+3)])
        save_mesh(name, FX, vertices, [(1, 1, 1)]*len(vertices), triangles)

    # Taper the tip of the lightning bolt. Its long axis points up.
    bolt = [(0, y, z) for y, z in [(-9,-19), (3,-19), (-4,-3), (9,-6), (3,4), (-11,2), (5,23)]]
    save_mesh("SM_FxBolt", FX, bolt, [(1,1,1)]*7,
              [(0,1,2), (0,2,5), (5,2,4), (2,3,4), (3,4,6)])
    mark("SM_FxHash", [([(-10,4),(10,4)],1.65), ([(-10,-4),(10,-4)],1.65),
                       ([(-7,-11),(-2,11)],1.9), ([(2,-11),(7,11)],1.9)])
    mark("SM_FxBang", [([(-6,11),(-5,-4)],2.6), ([(-5,-7),(-5,-11)],2.5),
                       ([(7,10),(4,-4)],2.2), ([(3,-7),(3,-11)],2.2)])
    spiral = []
    for i in range(40):
        a = i*0.34
        r = 1.4+i*0.26
        spiral.append((r*math.cos(a), r*math.sin(a)))
    mark("SM_FxSwear", [(spiral,1.35), ([(8,6),(14,10),(15,4),(21,8)],1.6)])


star()
ring()
footprint()
ability_shapes()
teacher_cues()
unreal.log("ART effects")
unreal.log("EFFECTS DONE")
