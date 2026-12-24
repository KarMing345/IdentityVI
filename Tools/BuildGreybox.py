"""
生成图书馆资源与 L_Library 地图（全部用方块拼成）。用 Tools/BuildGreybox.ps1 运行。

注意：重新运行会覆盖 L_Library 和脚本生成的 BP_/IA_/MI_ 资源。
开始手工修改地图后就不要再运行它。
"""
import math
import random
import unreal

ROOT = "/Game/IVI"
EAL = unreal.EditorAssetLibrary
TOOLS = unreal.AssetToolsHelpers.get_asset_tools()
CUBE = unreal.load_asset("/Engine/BasicShapes/Cube")


def must(value, what):
    if not value:
        raise RuntimeError("GREYBOX missing: " + what)
    return value


def cls(name):
    return must(unreal.load_class(None, "/Script/IdentityVI." + name), name)


def fresh(folder, name, asset_class, factory):
    path = f"{ROOT}/{folder}/{name}"
    if EAL.does_asset_exist(path):
        EAL.delete_asset(path)
    return must(TOOLS.create_asset(name, f"{ROOT}/{folder}", asset_class, factory), path)


# ------------------------------------------------------------------ 材质
def make_materials():
    mat = fresh("Art", "M_Grey", unreal.Material, unreal.MaterialFactoryNew())
    lib = unreal.MaterialEditingLibrary
    color = lib.create_material_expression(mat, unreal.MaterialExpressionVectorParameter, -300, 0)
    color.set_editor_property("parameter_name", "Color")
    color.set_editor_property("default_value", unreal.LinearColor(0.5, 0.5, 0.5, 1))
    lib.connect_material_property(color, "", unreal.MaterialProperty.MP_BASE_COLOR)
    glow = lib.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -300, 250)
    glow.set_editor_property("parameter_name", "Glow")
    glow.set_editor_property("default_value", 0.0)
    multiply = lib.create_material_expression(mat, unreal.MaterialExpressionMultiply, -120, 200)
    lib.connect_material_expressions(color, "", multiply, "A")
    lib.connect_material_expressions(glow, "", multiply, "B")
    lib.connect_material_property(multiply, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    lib.recompile_material(mat)
    EAL.save_loaded_asset(mat)

    result = {}
    glowing = {"Screen": 3.0, "ScreenDone": 3.0, "VentOpen": 4.0, "Lamp": 6.0}
    for name, rgb in {
        "Floor": (0.32, 0.27, 0.22), "Wall": (0.62, 0.60, 0.55), "Shelf": (0.24, 0.12, 0.05),
        "Terminal": (0.05, 0.35, 0.80), "Door": (0.10, 0.60, 0.15), "Chair": (0.75, 0.06, 0.06),
        "Cart": (0.90, 0.50, 0.05), "Table": (0.50, 0.33, 0.15), "Vent": (0.16, 0.17, 0.19),
        "Dark": (0.02, 0.02, 0.025), "Screen": (0.10, 0.45, 1.0), "ScreenDone": (0.08, 0.80, 0.20), "VentOpen": (1.0, 0.45, 0.05),
        "Lamp": (1.0, 0.82, 0.55), "Ceiling": (0.45, 0.43, 0.40), "Wood": (0.30, 0.16, 0.07),
        "Book0": (0.35, 0.05, 0.05), "Book1": (0.05, 0.12, 0.32), "Book2": (0.06, 0.24, 0.10), "Book3": (0.45, 0.32, 0.10), "Book4": (0.25, 0.10, 0.28),
        "Carpet0": (0.14, 0.20, 0.30), "Carpet1": (0.28, 0.12, 0.10), "Carpet2": (0.12, 0.24, 0.24), "Carpet3": (0.16, 0.25, 0.12),
        "Carpet4": (0.30, 0.24, 0.12), "Carpet5": (0.18, 0.16, 0.18), "Carpet6": (0.22, 0.20, 0.17),
    }.items():
        inst = fresh("Art", "MI_" + name, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
        lib.set_material_instance_parent(inst, mat)
        lib.set_material_instance_vector_parameter_value(inst, "Color", unreal.LinearColor(*rgb, 1))
        if name in glowing:
            lib.set_material_instance_scalar_parameter_value(inst, "Glow", glowing[name])
        EAL.save_loaded_asset(inst)
        result[name] = inst
    return result


# ------------------------------------------------------------------ 输入
def make_input():
    actions = {}
    for name in ("Crouch", "Interact", "Attack", "Ability1", "Ability2"):
        action = fresh("Input", "IA_" + name, unreal.InputAction, unreal.InputAction_Factory())
        EAL.save_loaded_asset(action)
        actions[name] = action
    context = fresh("Input", "IMC_Match", unreal.InputMappingContext, unreal.InputMappingContext_Factory())
    for name, key_name in (("Crouch", "LeftControl"), ("Interact", "E"), ("Attack", "LeftMouseButton"),
                           ("Ability1", "Q"), ("Ability2", "F")):
        key = unreal.Key()
        key.import_text(key_name)
        context.map_key(actions[name], key)
    EAL.save_loaded_asset(context)
    return actions, context


# ------------------------------------------------------------------ 蓝图
def make_blueprint(name, parent, setup, folder="Blueprints"):
    factory = unreal.BlueprintFactory()
    factory.set_editor_property("parent_class", parent)
    blueprint = fresh(folder, name, unreal.Blueprint, factory)
    generated = blueprint.generated_class()
    setup(unreal.get_default_object(generated))
    unreal.BlueprintEditorLibrary.compile_blueprint(blueprint)
    EAL.save_loaded_asset(blueprint)
    return generated


def box_setup(material, location, scale):
    """location / scale 以 100 cm 的立方体为单位模型。"""
    def setup(cdo):
        mesh = cdo.get_editor_property("mesh")
        mesh.set_editor_property("static_mesh", CUBE)
        mesh.set_editor_property("override_materials", [material])
        mesh.set_editor_property("relative_location", unreal.Vector(*location))
        mesh.set_editor_property("relative_scale3d", unreal.Vector(*scale))
    return setup


def make_blueprints(mats, actions, context):
    def character_setup(mesh_path, teacher):
        def setup(cdo):
            mesh = cdo.get_editor_property("mesh")
            mesh.set_editor_property("skeletal_mesh_asset", must(unreal.load_asset(mesh_path), mesh_path))
            mesh.set_editor_property("anim_class", must(unreal.load_class(
                None, "/Game/Characters/Mannequins/Anims/Unarmed/ABP_Unarmed.ABP_Unarmed_C"), "ABP_Unarmed"))
            mesh.set_editor_property("relative_location", unreal.Vector(0, 0, -89))
            mesh.set_editor_property("relative_rotation", unreal.Rotator(roll=0, pitch=0, yaw=-90))
            cdo.set_editor_property("input_mappings", [
                must(unreal.load_asset("/Game/Input/IMC_Default"), "IMC_Default"),
                must(unreal.load_asset("/Game/Input/IMC_MouseLook"), "IMC_MouseLook"), context])
            cdo.set_editor_property("move_action", unreal.load_asset("/Game/Input/Actions/IA_Move"))
            cdo.set_editor_property("look_action", unreal.load_asset("/Game/Input/Actions/IA_Look"))
            cdo.set_editor_property("mouse_look_action", unreal.load_asset("/Game/Input/Actions/IA_MouseLook"))
            cdo.set_editor_property("interact_action", actions["Interact"])
            cdo.set_editor_property("ability1_action", actions["Ability1"])
            cdo.set_editor_property("ability2_action", actions["Ability2"])
            if teacher:
                cdo.set_editor_property("attack_action", actions["Attack"])
                cdo.set_editor_property("carry_socket", "spine_05")
            else:
                cdo.set_editor_property("crouch_action", actions["Crouch"])
        return setup

    meshes = "/Game/Characters/Mannequins/Meshes/"
    bps = {
        "teacher": make_blueprint("BP_Teacher", cls("IVTeacherCharacter"), character_setup(meshes + "SKM_Manny_Simple", True)),
        "student": make_blueprint("BP_Student", cls("IVStudentCharacter"), character_setup(meshes + "SKM_Quinn_Simple", False)),
        "terminal": make_blueprint("BP_Terminal", cls("IVComputerTerminal"), box_setup(mats["Wood"], (0, 0, 37.5), (0.8, 0.9, 0.75))),
        "door": make_blueprint("BP_ExitDoor", cls("IVExitDoor"), box_setup(mats["Door"], (0, 0, 150), (0.3, 3.0, 3.0))),
        "chair": make_blueprint("BP_DetentionChair", cls("IVDetentionChair"), box_setup(mats["Chair"], (0, 0, 30), (0.7, 0.7, 0.6))),
        "cart": make_blueprint("BP_BookCart", cls("IVBookCart"), box_setup(mats["Cart"], (0, 115, 90), (0.6, 0.6, 1.8))),
        "vault": make_blueprint("BP_VaultPoint", cls("IVVaultPoint"), box_setup(mats["Table"], (0, 0, 45), (0.7, 2.4, 0.9))),
        "vent": make_blueprint("BP_Vent", cls("IVVent"), box_setup(mats["Vent"], (0, 0, 25), (1.0, 1.0, 0.5))),
    }

    factory = unreal.DataAssetFactory()
    factory.set_editor_property("data_asset_class", cls("IVMatchConfig"))
    config = fresh("Data", "DA_MatchConfig", cls("IVMatchConfig"), factory)
    EAL.save_loaded_asset(config)

    def mode_setup(cdo):
        cdo.set_editor_property("match_config", config)
        cdo.set_editor_property("teacher_class", bps["teacher"])
        cdo.set_editor_property("student_class", bps["student"])
        cdo.set_editor_property("hud_class", cls("IVMatchHUD"))
    bps["mode"] = make_blueprint("BP_GameMode", cls("IVGameMode"), mode_setup)
    return bps


# ------------------------------------------------------------------ 地图数据（厘米；X 向东，Y 向南北）
WIDTH, DEPTH, HEIGHT = 6000, 4500, 400
DOOR_HEIGHT = 300
STARTS = (("Teacher", 3000, 1900), ("Student", 300, 3100), ("Student", 5600, 4200), ("Student", 5700, 300))
# 分区地毯：(中心 x, 中心 y, 长 X, 长 Y)，对应 GDD 的 A–G 区
ZONES = [(1000, 3600, 1960, 1760), (3000, 3600, 1960, 1760), (5000, 3600, 1960, 1760),
         (1000, 1800, 1960, 1760), (3000, 1800, 1960, 1760), (5000, 1800, 1960, 1760), (3000, 450, 5960, 860)]
DESK = (180, 90)	# 阅读桌；两侧各有一排椅子
TERMINALS = [(500, 4000), (2400, 3100), (3500, 4100), (4500, 4100), (5600, 3000), (350, 1300), (3000, 1500), (5600, 1300), (1500, 350)]
CHAIRS = [(1500, 3200), (2850, 3450), (5000, 3600), (1500, 1300), (3500, 2300), (4600, 1900), (4400, 400)]
# (x, y, 通道方向的 yaw)：全部摆在门洞里
CARTS = [(2000, 1800, 0), (2000, 3600, 0), (4000, 1500, 0), (4000, 3300, 0), (1000, 2700, 90),
         (3000, 2700, 90), (5000, 2700, 90), (600, 900, 90), (3000, 900, 90), (5400, 900, 90)]
VAULTS = [(700, 1900, 0), (1200, 2250, 0), (700, 3700, 90), (2950, 3950, 0), (3400, 1200, 90), (5300, 3800, 0), (2200, 450, 0), (4900, 450, 0)]
VENTS = [(2300, 4200), (1800, 1100), (5750, 2400)]
DOORS = [(3000, 0, -90), (3000, 4500, 90)]	# 本地 +X 指向室外
# 书架：(x, y, 长 X, 长 Y, 高)
SHELVES = [
    (2700, 4100, 60, 500, 250), (3100, 3300, 60, 500, 250), (3250, 3950, 60, 400, 250), (2500, 3600, 400, 60, 250), (3600, 3000, 400, 60, 250),
    (4500, 2300, 60, 400, 250), (4900, 1700, 60, 700, 250), (5300, 2200, 60, 600, 250), (5200, 1250, 400, 60, 250),
    (400, 3400, 60, 400, 120), (1050, 4100, 500, 60, 120), (1500, 3700, 60, 300, 120),
    (500, 2300, 300, 60, 120), (1500, 1800, 60, 300, 120), (3600, 1700, 60, 300, 120), (4700, 3100, 60, 400, 250), (900, 450, 60, 300, 120), (3800, 500, 60, 300, 120),
]


def wall_segments():
    """(中心 x, 中心 y, 长 X, 长 Y, 是否门楣)；每面墙按门洞切开，门洞上方补一段门楣。"""
    out = []

    def run(fixed, start, end, gaps, vertical):
        cursor = start
        for gap in sorted(gaps) + [None]:
            stop = end if gap is None else gap - 150
            if stop > cursor:
                mid, length = (cursor + stop) / 2, stop - cursor
                out.append((fixed, mid, 20, length, False) if vertical else (mid, fixed, length, 20, False))
            if gap is not None:
                out.append((fixed, gap, 20, 300, True) if vertical else (gap, fixed, 300, 20, True))
                cursor = gap + 150

    run(0, 0, WIDTH, [3000], False)
    run(DEPTH, 0, WIDTH, [3000], False)
    run(0, 0, DEPTH, [], True)
    run(WIDTH, 0, DEPTH, [], True)
    run(2000, 900, DEPTH, [1800, 3600], True)
    run(4000, 900, DEPTH, [1500, 3300], True)
    run(2700, 0, WIDTH, [1000, 3000, 5000], False)
    run(900, 0, WIDTH, [600, 3000, 5400], False)
    return out


def check_layout():
    """GDD 第 8 节的布置规则。直线距离，绕路会更长，所以只是必要条件。"""
    escapes = [(x, y) for x, y, _ in CARTS + VAULTS]
    worst_escape = worst_chair = 0
    for x in range(100, WIDTH, 100):
        for y in range(100, DEPTH, 100):
            worst_escape = max(worst_escape, min(math.dist((x, y), p) for p in escapes))
            worst_chair = max(worst_chair, min(math.dist((x, y), p) for p in CHAIRS))
    unreal.log(f"GREYBOX worst distance to cart/vault {worst_escape:.0f} (limit 1200), to chair {worst_chair:.0f} (limit 2000)")
    if worst_escape > 1200 or worst_chair > 2000 or math.dist(DOORS[0][:2], DOORS[1][:2]) < 3500:
        raise RuntimeError("GREYBOX layout breaks the GDD distance rules")


def desk_positions():
    """只放在四周都留得出通道的空地上，所以不会堵路，也不会挡住任何道具。"""
    gap = 170
    blocked = [(x, y, sx / 2, sy / 2) for x, y, sx, sy, _ in wall_segments()]
    blocked += [(x, y, sx / 2, sy / 2) for x, y, sx, sy, _ in SHELVES]
    points = TERMINALS + CHAIRS + VENTS + [p[:2] for p in CARTS + VAULTS + DOORS] + [s[1:] for s in STARTS]
    blocked += [(x, y, 120, 120) for x, y in points]
    half = (DESK[0] / 2, DESK[1] / 2 + 60)
    placed = []
    for y in range(200, DEPTH, 50):
        for x in range(200, WIDTH, 50):
            if all(abs(x - bx) > half[0] + hx + gap or abs(y - by) > half[1] + hy + gap for bx, by, hx, hy in blocked):
                placed.append((x, y))
                blocked.append((x, y, *half))
    return placed


def make_map(mats, bps):
    levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    path = f"{ROOT}/Maps/L_Library"
    if EAL.does_asset_exist(path):
        EAL.delete_asset(path)
    if not levels.new_level(path):
        raise RuntimeError("GREYBOX could not create " + path)

    def spawn(actor_class, x, y, z=0.0, yaw=0.0, label=None, folder=None):
        actor = must(actors.spawn_actor_from_class(actor_class, unreal.Vector(x, y, z), unreal.Rotator(roll=0, pitch=0, yaw=yaw)), str(actor_class))
        if label:
            actor.set_actor_label(label)
        if folder:
            actor.set_folder_path(folder)
        return actor

    def box(x, y, z, sx, sy, sz, material, label, folder):
        actor = spawn(unreal.StaticMeshActor, x, y, z, 0, label, folder)
        component = actor.static_mesh_component
        component.set_static_mesh(CUBE)
        component.set_material(0, mats[material])
        actor.set_actor_scale3d(unreal.Vector(sx / 100, sy / 100, sz / 100))
        return actor

    box(WIDTH / 2, DEPTH / 2, -10, WIDTH + 1200, DEPTH + 1200, 20, "Floor", "Floor", "Building")
    for i, (x, y, sx, sy, lintel) in enumerate(wall_segments()):
        bottom = DOOR_HEIGHT if lintel else 0
        box(x, y, (HEIGHT + bottom) / 2, sx, sy, HEIGHT - bottom, "Wall", f"Wall_{i:02}", "Building")
    box(WIDTH / 2, DEPTH / 2, HEIGHT + 10, WIDTH + 20, DEPTH + 20, 20, "Ceiling", "Ceiling", "Building")

    def decor(*args):
        """纯装饰：没有碰撞，不影响走位和视线。"""
        actor = box(*args)
        actor.static_mesh_component.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
        return actor

    for i, (x, y, sx, sy) in enumerate(ZONES):
        decor(x, y, 0.5, sx, sy, 1, f"Carpet{i}", f"Carpet_{i}", "Decor")

    random.seed(5)	# 每次生成的书本排列相同
    for i, (x, y, sx, sy, h) in enumerate(SHELVES):
        length, along_x = max(sx, sy), sx > sy
        columns, rows = max(1, round(length / 90)), max(2, round(h / 60))
        step, level = length / columns, h / rows
        for c in range(columns):
            for row in range(rows):
                offset = -length / 2 + step * (c + 0.5)
                size, height = step - 10, level * random.uniform(0.55, 0.8)
                z = level * row + 6 + height / 2
                color = f"Book{random.randrange(5)}"
                if along_x:
                    decor(x + offset, y, z, size, sy + 6, height, color, f"Books_{i:02}_{c}_{row}", "Decor/Books")
                else:
                    decor(x, y + offset, z, sx + 6, size, height, color, f"Books_{i:02}_{c}_{row}", "Decor/Books")

    desks = desk_positions()
    for i, (x, y) in enumerate(desks):
        box(x, y, 37.5, DESK[0], DESK[1], 75, "Wood", f"Desk_{i:02}", "Furniture")
        decor(x, y, 95, 8, 8, 40, "Dark", f"DeskLampPole_{i:02}", "Decor")
        decor(x, y, 118, 40, 18, 8, "Lamp", f"DeskLamp_{i:02}", "Decor")
        for side in (-1, 1):
            for dx in (-45, 45):
                decor(x + dx, y + side * (DESK[1] / 2 + 25), 22, 40, 36, 44, "Table", f"Stool_{i:02}_{side}_{dx}", "Decor")
    unreal.log(f"GREYBOX desks placed: {len(desks)}")

    for ix in range(6):
        for iy in range(5):
            x, y = WIDTH * (ix + 0.5) / 6, DEPTH * (iy + 0.5) / 5
            decor(x, y, HEIGHT - 6, 120, 40, 8, "Lamp", f"CeilingLamp_{ix}{iy}", "Decor")
            light = spawn(unreal.PointLight, x, y, HEIGHT - 60, 0, f"Light_{ix}{iy}", "Lighting")
            component = light.point_light_component
            component.set_mobility(unreal.ComponentMobility.MOVABLE)
            # Even, soft light: inverse-square falloff burns white spots into a ceiling this low.
            component.set_editor_property("use_inverse_squared_falloff", False)
            component.set_editor_property("light_falloff_exponent", 2.0)
            component.set_editor_property("intensity", 6.0)
            component.set_editor_property("attenuation_radius", 1100.0)
            component.set_editor_property("light_color", unreal.Color(r=255, g=214, b=160, a=255))
            component.set_editor_property("cast_shadows", False)
    for i, (x, y, sx, sy, h) in enumerate(SHELVES):
        box(x, y, h / 2, sx, sy, h, "Shelf", f"Shelf_{i:02}", "Shelves")

    for i, (x, y) in enumerate(TERMINALS):
        spawn(bps["terminal"], x, y, 0, 0, f"PC_{i + 1}", "Gameplay")
    for i, (x, y) in enumerate(CHAIRS):
        spawn(bps["chair"], x, y, 0, 0, f"Chair_{i + 1}", "Gameplay")
    for i, (x, y, yaw) in enumerate(CARTS):
        spawn(bps["cart"], x, y, 0, yaw, f"Cart_{i + 1}", "Gameplay")
    for i, (x, y, yaw) in enumerate(VAULTS):
        spawn(bps["vault"], x, y, 0, yaw, f"Vault_{i + 1}", "Gameplay")
    for i, (x, y) in enumerate(VENTS):
        spawn(bps["vent"], x, y, 0, 0, f"Vent_{i + 1}", "Gameplay")
    for name, (x, y, yaw) in zip(("MainDoor", "SideDoor"), DOORS):
        spawn(bps["door"], x, y, 0, yaw, name, "Gameplay")

    for tag, x, y in STARTS:
        start = spawn(unreal.PlayerStart, x, y, 100, 0, None, "Starts")
        start.set_editor_property("player_start_tag", tag)

    sun = spawn(unreal.DirectionalLight, 0, 0, 1000, 0, "Sun", "Lighting")
    sun.set_actor_rotation(unreal.Rotator(roll=0, pitch=-55, yaw=35), False)
    sun.light_component.set_mobility(unreal.ComponentMobility.MOVABLE)
    sun.light_component.set_editor_property("intensity", 4.0)
    # Fixed exposure, so brightness never pumps while the camera moves.
    volume = spawn(unreal.PostProcessVolume, 0, 0, 0, 0, "Exposure", "Lighting")
    volume.set_editor_property("unbound", True)
    settings = volume.get_editor_property("settings")
    for name, value in (("auto_exposure_method", unreal.AutoExposureMethod.AEM_MANUAL), ("auto_exposure_bias", 1.5),
                        ("auto_exposure_apply_physical_camera_exposure", False)):
        settings.set_editor_property("override_" + name, True)
        settings.set_editor_property(name, value)
    volume.set_editor_property("settings", settings)
    sky = spawn(unreal.SkyLight, 0, 0, 1000, 0, "Sky", "Lighting")
    sky.light_component.set_mobility(unreal.ComponentMobility.MOVABLE)
    sky.light_component.set_editor_property("real_time_capture", True)
    sky.light_component.set_editor_property("intensity", 0.6)
    spawn(unreal.SkyAtmosphere, 0, 0, 0, 0, "Atmosphere", "Lighting")

    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    world.get_world_settings().set_editor_property("default_game_mode", bps["mode"])
    if not levels.save_current_level():
        raise RuntimeError("GREYBOX could not save the level")


check_layout()
materials = make_materials()
input_actions, input_context = make_input()
blueprints = make_blueprints(materials, input_actions, input_context)
make_map(materials, blueprints)
unreal.log("GREYBOX DONE")
