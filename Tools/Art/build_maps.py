"""
Builds the blueprints, input assets and all three maps from the art in /Game/IVI/Art.
Run through Tools/BuildArt.ps1. WARNING: overwrites manual edits to those maps and blueprints.
"""
import json
import math
import os
import random
import sys

import unreal

PROJECT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))).replace("\\", "/")
sys.path.insert(0, PROJECT + "/Tools/Art")
import layout as L

ROOT = "/Game/IVI"
ART = ROOT + "/Art"
EAL = unreal.EditorAssetLibrary
TOOLS = unreal.AssetToolsHelpers.get_asset_tools()
CUBE = unreal.load_asset("/Engine/BasicShapes/Cube")
ANIMS = "/Game/IVI/Anims/A_"


def must(value, what):
    if not value:
        raise RuntimeError("MAPS missing: " + what)
    return value


def cls(name):
    return must(unreal.load_class(None, "/Script/IdentityVI." + name), name)


def asset(path):
    return must(unreal.load_asset(path), path)


def sm(name):
    return asset(f"{ART}/Meshes/{name}")


def fresh(folder, name, asset_class, factory):
    path = f"{ROOT}/{folder}/{name}"
    if EAL.does_asset_exist(path):
        EAL.delete_asset(path)
    return must(TOOLS.create_asset(name, f"{ROOT}/{folder}", asset_class, factory), path)


# ------------------------------------------------------------------ input
def make_input():
    names = ("Crouch", "Interact", "Attack", "Ability1", "Ability2")
    if EAL.does_asset_exist(ROOT + "/Input/IMC_Match"):
        return {n: asset(f"{ROOT}/Input/IA_{n}") for n in names}, asset(ROOT + "/Input/IMC_Match")
    actions = {}
    for name in names:
        actions[name] = fresh("Input", "IA_" + name, unreal.InputAction, unreal.InputAction_Factory())
        EAL.save_loaded_asset(actions[name])
    context = fresh("Input", "IMC_Match", unreal.InputMappingContext, unreal.InputMappingContext_Factory())
    for name, key_name in (("Crouch", "LeftControl"), ("Interact", "E"), ("Attack", "LeftMouseButton"), ("Ability1", "Q"), ("Ability2", "F")):
        key = unreal.Key()
        key.import_text(key_name)
        context.map_key(actions[name], key)
    EAL.save_loaded_asset(context)
    return actions, context

# ------------------------------------------------------------------ blueprints
def make_blueprint(name, parent, setup, folder="Blueprints"):
    factory = unreal.BlueprintFactory()
    factory.set_editor_property("parent_class", parent)
    blueprint = fresh(folder, name, unreal.Blueprint, factory)
    generated = blueprint.generated_class()
    setup(unreal.get_default_object(generated))
    unreal.BlueprintEditorLibrary.compile_blueprint(blueprint)
    EAL.save_loaded_asset(blueprint)
    return generated


def prop_setup(location, scale, visual, alt=None, extra=None):
    """Collision stays a plain invisible box (location / scale); the model is only for looks."""
    def setup(cdo):
        mesh = cdo.get_editor_property("mesh")
        mesh.set_editor_property("static_mesh", CUBE)
        mesh.set_editor_property("relative_location", unreal.Vector(*location))
        mesh.set_editor_property("relative_scale3d", unreal.Vector(*scale))
        mesh.set_editor_property("hidden_in_game", True)
        mesh.set_editor_property("cast_shadow", False)
        cdo.get_editor_property("visual").set_editor_property("static_mesh", sm(visual))
        if alt:
            cdo.set_editor_property("alt_visual_mesh", sm(alt))
        if extra:
            extra(cdo)
    return setup


def hand_grip(bone, position, long_axis, flat_axis):
    """Relative transform for an item whose Z should point along long_axis and Y along flat_axis in the mannequin's reference pose."""
    reference = unreal.DynamicMesh()
    unreal.GeometryScript_AssetUtils.copy_mesh_from_skeletal_mesh(asset("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple"), reference,
                                                                unreal.GeometryScriptCopyMeshFromAssetOptions(), unreal.GeometryScriptMeshReadLOD())
    infos = unreal.GeometryScript_BoneWeights.get_all_bones_info(reference)
    infos = infos[-1] if isinstance(infos, tuple) else infos
    world = next(b.world_transform for b in infos if str(b.name) == bone)
    rotation = unreal.MathLibrary.make_rot_from_zy(unreal.Vector(*long_axis), unreal.Vector(*flat_axis))
    wanted = unreal.Transform(location=unreal.Vector(*position), rotation=rotation)
    return unreal.MathLibrary.make_relative_transform(wanted, world)


def hold(component, mesh, grip):
    component.set_editor_property("static_mesh", mesh)
    component.set_editor_property("relative_location", grip.translation)
    component.set_editor_property("relative_rotation", grip.rotation.rotator())


RULER_GRIP = ("hand_r", (-49.1, 18.6, 101.2), (0.0, 1.0, 0.12), (1, 0, 0))
BOOK_GRIP = ("hand_l", (49.1, 19.8, 98.3), (0.1, 1, 0.0), (1, 0, 0.35))


def make_blueprints(actions, context):
    def character_setup(mesh_path, teacher):
        def setup(cdo):
            mesh = cdo.get_editor_property("mesh")
            mesh.set_editor_property("skeletal_mesh_asset", asset(mesh_path))
            mesh.set_editor_property("anim_class", unreal.IVAnimInstance.static_class())
            mesh.set_editor_property("relative_location", unreal.Vector(0, 0, -89))
            mesh.set_editor_property("relative_rotation", unreal.Rotator(roll=0, pitch=0, yaw=-90))
            cdo.set_editor_property("input_mappings", [asset("/Game/Input/IMC_Default"), asset("/Game/Input/IMC_MouseLook"), context])
            cdo.set_editor_property("move_action", asset("/Game/Input/Actions/IA_Move"))
            cdo.set_editor_property("look_action", asset("/Game/Input/Actions/IA_Look"))
            cdo.set_editor_property("mouse_look_action", asset("/Game/Input/Actions/IA_MouseLook"))
            cdo.set_editor_property("interact_action", actions["Interact"])
            cdo.set_editor_property("ability1_action", actions["Ability1"])
            cdo.set_editor_property("ability2_action", actions["Ability2"])
            if teacher:
                mesh.set_editor_property("relative_scale3d", unreal.Vector(1.18, 1.18, 1.18))
                cdo.set_editor_property("attack_action", actions["Attack"])
                cdo.set_editor_property("carry_socket", "spine_05")
                hold(cdo.get_editor_property("ruler"), sm("SM_Ruler"), hand_grip(*RULER_GRIP))
                hold(cdo.get_editor_property("record_book"), sm("SM_RecordBook"), hand_grip(*BOOK_GRIP))
            else:
                mesh.set_editor_property("relative_scale3d", unreal.Vector(1.02, 1.02, 1.02))
                cdo.set_editor_property("crouch_action", actions["Crouch"])
        return setup

    def screen(cdo):
        cdo.get_editor_property("screen").set_editor_property("static_mesh", sm("SM_TerminalScreen"))

    characters = ART + "/Characters/"
    bps = {
        "teacher": make_blueprint("BP_Teacher", cls("IVTeacherCharacter"), character_setup(characters + "SKM_Teacher", True)),
        "student": make_blueprint("BP_Student", cls("IVStudentCharacter"), character_setup(characters + "SKM_Scholar", False)),
        "terminal": make_blueprint("BP_Terminal", cls("IVComputerTerminal"), prop_setup((0, 0, 37.5), (0.8, 0.9, 0.75), "SM_Terminal", extra=screen)),
        "door": make_blueprint("BP_ExitDoor", cls("IVExitDoor"), prop_setup((0, 0, 150), (0.3, 3.0, 3.0), "SM_ExitDoor", "SM_ExitDoorOpen")),
        "chair": make_blueprint("BP_DetentionChair", cls("IVDetentionChair"), prop_setup((0, 0, 30), (0.7, 0.7, 0.6), "SM_DetentionChair")),
        "cart": make_blueprint("BP_BookCart", cls("IVBookCart"), prop_setup((0, 75, 90), (0.6, 0.6, 1.8), "SM_BookCart", "SM_BookCartDropped")),
        "vault": make_blueprint("BP_VaultPoint", cls("IVVaultPoint"), prop_setup((0, 0, 55), (0.7, 2.4, 1.1), "SM_Counter")),
        "vent": make_blueprint("BP_Vent", cls("IVVent"), prop_setup((0, 0, 25), (1.0, 1.0, 0.5), "SM_Vent", "SM_VentOpen")),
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


# ------------------------------------------------------------------ level helpers
class Level:
    def __init__(self, name):
        self.path = f"{ROOT}/Maps/{name}"
        self.name, self.placements = name, []
        self.levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
        self.actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
        if EAL.does_asset_exist(self.path):
            EAL.delete_asset(self.path)
        if not self.levels.new_level(self.path):
            raise RuntimeError("MAPS could not create " + self.path)

    def spawn(self, actor_class, x, y, z=0.0, yaw=0.0, label=None, folder=None, pitch=0.0):
        actor = must(self.actors.spawn_actor_from_class(actor_class, unreal.Vector(x, y, z), unreal.Rotator(roll=0, pitch=pitch, yaw=yaw)), str(actor_class))
        if label:
            actor.set_actor_label(label)
        if folder:
            actor.set_folder_path(folder)
        return actor

    def note(self, mesh, x, y, z=0.0, yaw=0.0, scale=(1, 1, 1)):
        """Remembered for overlap.py."""
        self.placements.append(dict(mesh=mesh, x=x, y=y, z=z, yaw=yaw, scale=list(scale)))

    def model(self, mesh, x, y, z=0.0, yaw=0.0, scale=(1, 1, 1), folder="Decor", shadow=True):
        actor = self.spawn(unreal.StaticMeshActor, x, y, z, yaw, None, folder)
        component = actor.static_mesh_component
        component.set_static_mesh(mesh)
        self.note(mesh.get_name(), x, y, z, yaw, scale)
        component.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
        component.set_editor_property("cast_shadow", shadow)
        actor.set_actor_scale3d(unreal.Vector(*scale))
        return actor

    def blocker(self, x, y, z, sx, sy, sz, label, tag=None):
        """Invisible collision box. Tagged ones are drawn on the players' map (IVMatchHUD)."""
        actor = self.spawn(unreal.StaticMeshActor, x, y, z, 0, label, "Collision")
        component = actor.static_mesh_component
        component.set_static_mesh(CUBE)
        component.set_editor_property("hidden_in_game", True)
        component.set_editor_property("cast_shadow", False)
        actor.set_actor_scale3d(unreal.Vector(sx / 100, sy / 100, sz / 100))
        if tag:
            actor.set_editor_property("tags", [tag])

    def light(self, x, y, z, candela, radius, color, shadow=False, fog=1.0, source=0.0):
        actor = self.spawn(unreal.PointLight, x, y, z, 0, None, "Lighting")
        c = actor.point_light_component
        c.set_mobility(unreal.ComponentMobility.MOVABLE)
        c.set_editor_property("intensity_units", unreal.LightUnits.CANDELAS)
        c.set_editor_property("intensity", candela)
        c.set_editor_property("attenuation_radius", radius)
        c.set_editor_property("light_color", unreal.Color(r=int(color[0] * 255), g=int(color[1] * 255), b=int(color[2] * 255), a=255))
        c.set_editor_property("cast_shadows", shadow)
        c.set_editor_property("volumetric_scattering_intensity", fog)
        c.set_editor_property("source_radius", source)
        return actor

    def spot(self, x, y, z, yaw, pitch, candela, radius, angle, color, fog=1.0, shadow=True):
        actor = self.spawn(unreal.SpotLight, x, y, z, yaw, None, "Lighting", pitch)
        c = actor.spot_light_component
        c.set_mobility(unreal.ComponentMobility.MOVABLE)
        for k, v in (("intensity_units", unreal.LightUnits.CANDELAS), ("intensity", candela), ("attenuation_radius", radius), ("outer_cone_angle", angle), ("inner_cone_angle", angle * 0.5),
                     ("light_color", unreal.Color(r=int(color[0] * 255), g=int(color[1] * 255), b=int(color[2] * 255), a=255)), ("cast_shadows", shadow), ("volumetric_scattering_intensity", fog)):
            c.set_editor_property(k, v)
        return actor

    def night(self, bias=0.8, moon=1.8, ambient=0.27, yaw=52, pitch=-38):
        """The library after closing time: blue moonlight, warm lamps, dark but always readable."""
        actor = self.spawn(unreal.DirectionalLight, 0, 0, 1500, yaw, "Moon", "Lighting", pitch)
        c = actor.light_component
        c.set_mobility(unreal.ComponentMobility.MOVABLE)
        for k, v in (("intensity", moon), ("light_color", unreal.Color(r=138, g=176, b=255, a=255)), ("dynamic_shadow_distance_movable_light", 4500.0), ("light_source_angle", 1.2)):
            c.set_editor_property(k, v)
        sky = self.spawn(unreal.SkyLight, 0, 0, 1000, 0, "Ambient", "Lighting")
        c = sky.light_component
        c.set_mobility(unreal.ComponentMobility.MOVABLE)
        for k, v in (("source_type", unreal.SkyLightSourceType.SLS_SPECIFIED_CUBEMAP), ("cubemap", asset("/Engine/EngineResources/GrayLightTextureCube")), ("intensity", ambient),
                     ("light_color", unreal.Color(r=170, g=196, b=255, a=255)), ("lower_hemisphere_is_black", False)):
            c.set_editor_property(k, v)
        volume = self.spawn(unreal.PostProcessVolume, 0, 0, 0, 0, "Grade", "Lighting")
        volume.set_editor_property("unbound", True)
        settings = volume.get_editor_property("settings")
        V4 = unreal.Vector4
        for k, v in (("auto_exposure_method", unreal.AutoExposureMethod.AEM_MANUAL), ("auto_exposure_bias", bias), ("auto_exposure_apply_physical_camera_exposure", False),
                     ("bloom_intensity", 0.8), ("bloom_threshold", 1.0), ("vignette_intensity", 0.25), ("film_grain_intensity", 0.0), ("scene_fringe_intensity", 0.0),
                     ("ambient_occlusion_intensity", 0.6), ("ambient_occlusion_radius", 70.0), ("ambient_occlusion_power", 1.4), ("motion_blur_amount", 0.0),
                     ("color_saturation", V4(1.0, 1.0, 1.0, 1.10)), ("color_contrast", V4(1.0, 1.0, 1.0, 1.0)), ("color_gain_highlights", V4(1.04, 1.0, 0.95, 1.0))):
            settings.set_editor_property("override_" + k, True)
            settings.set_editor_property(k, v)
        volume.set_editor_property("settings", settings)

    def desk_lamp(self, x, y, z, yaw=0.0, candela=5.0):
        """Coral reading lamp with a warm pool of light."""
        self.model(sm("SM_DeskLamp"), x, y, z, yaw, folder="Furniture", shadow=False)
        a = math.radians(yaw + 90)
        self.light(x + 15 * math.cos(a), y + 15 * math.sin(a), z + 50, candela, 520, LAMP, False, 0.0, 12)
    def finish(self, mode):
        world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
        world.get_world_settings().set_editor_property("default_game_mode", mode)
        if not self.levels.save_current_level():
            raise RuntimeError("MAPS could not save " + self.path)
        with open(f"{PROJECT}/Saved/ArtSource/placements_{self.name}.json", "w") as out:
            json.dump(self.placements, out)
        unreal.log("MAPS saved " + self.path)


LAMP = (1.0, 0.72, 0.42)


def ceiling_lights(level, x, y, sx, sy, candela=4.6, radius=1350, lit=4):
    """Rows of flat lamps, switched off at night except every lit-th one; one weak shadowless light keeps the room readable."""
    nx, ny = max(1, round(sx / 480)), max(1, round(sy / 480))
    for i in range(nx):
        for j in range(ny):
            panel = level.model(sm("SM_LightPanel"), x - sx / 2 + (i + 0.5) * sx / nx, y - sy / 2 + (j + 0.5) * sy / ny, L.VISUAL_HEIGHT - 1, shadow=False).static_mesh_component
            if not (lit and (i + j) % lit == 0):
                for slot, used in enumerate(panel.get_materials()):
                    if used.get_name() == "MI_LampWhite":
                        panel.set_material(slot, asset(ART + "/MI_LampOff"))
    level.light(x, y, L.VISUAL_HEIGHT - 90, candela, radius, (1.0, 0.78, 0.52), False, 0.0, 60)

# ------------------------------------------------------------------ the library
def library(bps):
    worst = L.check()
    unreal.log(f"MAPS worst distance to cart/vault {worst[0]:.0f}, to chair {worst[1]:.0f}")
    level, rng = Level("L_Library"), random.Random(11)
    W, D, H = L.WIDTH, L.DEPTH, L.VISUAL_HEIGHT

    # collision: exactly the boxes the rules were tested with
    level.blocker(W / 2, D / 2, -10, W + 1200, D + 1200, 20, "Floor")
    for i, (x, y, sx, sy, lintel) in enumerate(L.wall_segments()):
        bottom = L.DOOR_HEIGHT if lintel else 0
        level.blocker(x, y, (L.WALL_HEIGHT + bottom) / 2, sx, sy, L.WALL_HEIGHT - bottom, f"Wall_{i:02}", None if lintel else "MapWall")
    level.blocker(W / 2, D / 2, L.WALL_HEIGHT + 10, W + 20, D + 20, 20, "Ceiling")

    for path in sorted(EAL.list_assets(ART + "/Building")):
        level.model(asset(path), 0, 0, folder="Building")
    column = sm("SM_Column")
    for x in (0, 2000, 4000, W):
        for y in (0, 900, 2700, D):
            if not (y == 0 and x in (2000, 4000)):       # the partitions stop at the corridor
                level.model(column, x, y, folder="Building")

    # windows, curtains, posters, notice boards and clocks
    art = ["SM_Poster0", "SM_NoticeBoard", "SM_Poster1", "SM_WallClock", "SM_Poster2"]
    hung = glass = 0
    for run in L.wall_runs():
        fixed, start, end, gaps, vertical, side = run
        gaps = gaps + L.vaults_on(run)
        windows = L.window_centres(run)

        def put(mesh, along, face, z, off=10):
            yaw = (0 if face > 0 else 180) if vertical else (90 if face > 0 else -90)
            x, y = (fixed + face * off, along) if vertical else (along, fixed + face * off)
            return level.model(mesh, x, y, z, yaw)

        for w in windows:
            x, y, yaw = (fixed, w, 0) if vertical else (w, fixed, 90)
            level.model(sm("SM_WindowFrame"), x, y, 0, yaw)
            # one moon in the whole library, on the side the moonlight comes from
            moon = vertical and fixed == 0 and w == max(windows)
            glass += 1
            put(sm("SM_WindowGlass0" if moon else f"SM_WindowGlass{1 + glass % 4}"), w, side, 0, -14).static_mesh_component.set_editor_property("cast_shadow", False)
            put(sm("SM_Curtain"), w, side, 0)
        for face in (side,) if side else (1, -1):
            at = start + 110
            while at < end - 110:
                partitions = [900, 2700] if vertical else [2000, 4000]
                if all(abs(at - g) > 270 for g in gaps) and all(abs(at - p) > 130 for p in partitions) and all(abs(at - w) > 230 for w in windows):
                    name = art[hung % len(art)]
                    put(sm(name), at, face, 300 if name == "SM_WallClock" else 200)
                    hung += 1
                    at += 330
                else:
                    at += 25
    # furniture
    for i, (x, y, sx, sy, h) in enumerate(L.SHELVES):
        level.blocker(x, y, h / 2, sx, sy, h, f"Shelf_{i:02}", "MapShelf")
        level.model(sm(f"SM_Shelf_{max(sx, sy)}_{h}"), x, y, 0, 90 if sx > sy else 0, folder="Shelves")
        if h < 200:
            level.desk_lamp(x, y, h + 0.3, 0 if sx > sy else 90, 4.0)
        if h > 200 and i % 2 == 0:
            side = 1 if i % 4 else -1
            along = rng.uniform(-0.3, 0.3) * max(sx, sy)
            level.model(sm("SM_Ladder"), *((x + along, y + side * 28) if sx > sy else (x + side * 28, y + along)), 0, (90 if side > 0 else -90) if sx > sy else (0 if side > 0 else 180))
    desks = L.desk_positions()
    for i, (x, y) in enumerate(desks):
        level.blocker(x, y, 37.5, L.DESK[0], L.DESK[1], 75, f"Desk_{i:02}")
        level.model(sm("SM_ReadingDesk"), x, y, 0, 0 if i % 2 else 180, folder="Furniture")
        level.model(sm("SM_Rug1" if i % 2 else "SM_Rug3"), x, y, 0, 0, shadow=False)
        flip = 1 if i % 2 else -1
        level.desk_lamp(x - 4 * flip, y - 32 * flip, 75.5, 0 if i % 2 else 180)

    # tall props in quiet spots along the walls, never closer than 1.5 m to anything players use
    taken = L.blocked_areas()[len(L.wall_segments()):] + [(x, y, 90, 130) for x, y in desks]
    props, free = [("SM_Plant", 34, 34, 130), ("SM_Globe", 40, 40, 105), ("SM_Plant", 34, 34, 130), ("SM_BookPile0", 34, 34, 0), ("SM_BookPile1", 34, 34, 0), ("SM_BookPile2", 34, 34, 0)], []
    for run in L.wall_runs():
        fixed, start, end, gaps, vertical, side = run
        for face in (side,) if side else (1, -1):
            for at in range(start + 90, end - 60, 60):
                if any(abs(at - g) < 260 for g in gaps) or any(abs(at - p) < 90 for p in ([900, 2700] if vertical else [2000, 4000])):
                    continue
                free.append((fixed, at, vertical, face))
    rng.shuffle(free)
    placed = 0
    for fixed, at, vertical, face in free:
        if placed >= 34:
            break
        name, deep, wide, height = props[placed % len(props)]
        x, y = (fixed + face * (14 + deep), at) if vertical else (at, fixed + face * (14 + deep))
        if any(abs(x - bx) < hx + 150 and abs(y - by) < hy + 150 for bx, by, hx, hy in taken):
            continue
        taken.append((x, y, 60, 60))
        yaw = (0 if face > 0 else 180) if vertical else (90 if face > 0 else -90)
        level.model(sm(name), x, y, 0, yaw + rng.uniform(-30, 30))
        if height:
            size = (deep * 2, wide * 2) if vertical else (wide * 2, deep * 2)
            level.blocker(x, y, height / 2, *size, height, f"Prop_{placed:02}")
        placed += 1
    level.model(sm("SM_Rug2"), 3000, 125, 0, 0, (0.34, 0.62, 1), shadow=False)       # welcome mat inside the main door
    for x, y in ((2810, 1190), (3710, 3710)):     # the emblem in the central hall and the north hall
        if any(math.hypot(max(0, abs(x - dx) - 170), max(0, abs(y - dy) - 145)) < 235 for dx, dy in desks):
            raise RuntimeError(f"MAPS emblem rug at {x},{y} touches a desk rug")
        level.model(sm("SM_RugRound"), x, y, 0, 90, shadow=False)
    for fixed, start, end, gaps, vertical, side in L.wall_runs():
        if side:
            continue        # inner walls only
        cuts = [c for c in ([900, 2700, L.DEPTH] if vertical else [0, 2000, 4000, L.WIDTH]) if start <= c <= end]
        for a, b in zip(cuts, cuts[1:]):
            for face in (1, -1):
                fairy_lights(level, fixed, a + 34, b - 34, vertical, face)
    unreal.log(f"MAPS desks {len(desks)}, wall pictures {hung}, wall props {placed}")

    for x, y, sx, sy in L.ZONES[:6]:
        ceiling_lights(level, x, y, sx, sy)
    for x in (1000, 3000, 5000):
        ceiling_lights(level, x, 450, 1960, 860, 4.0, 1250, 3)

    # gameplay
    for i, (x, y) in enumerate(L.TERMINALS):
        level.spawn(bps["terminal"], x, y, 0, 0, f"PC_{i + 1}", "Gameplay")
    for i, (x, y) in enumerate(L.CHAIRS):
        level.spawn(bps["chair"], x, y, 0, 0, f"Chair_{i + 1}", "Gameplay")
    for i, (x, y, yaw) in enumerate(L.CARTS):
        level.spawn(bps["cart"], x, y, 0, yaw, f"Cart_{i + 1}", "Gameplay")
    for i, (x, y, yaw) in enumerate(L.VAULTS):
        level.spawn(bps["vault"], x, y, 0, yaw, f"Vault_{i + 1}", "Gameplay")
    for i, (x, y) in enumerate(L.VENTS):
        level.spawn(bps["vent"], x, y, 0, 0, f"Vent_{i + 1}", "Gameplay")
    for looks, places in ((("SM_Terminal",), L.TERMINALS), (("SM_DetentionChair",), L.CHAIRS), (("SM_BookCart", "SM_BookCartDropped"), L.CARTS), (("SM_Counter",), L.VAULTS), (("SM_Vent", "SM_VentOpen"), L.VENTS), (("SM_ExitDoor", ), L.DOORS)):
        for place in places:
            level.note(looks[0], place[0], place[1], 0, place[2] if len(place) > 2 else 0)
    for name, (x, y, yaw) in zip(("MainDoor", "SideDoor"), L.DOORS):
        level.spawn(bps["door"], x, y, 0, yaw, name, "Gameplay")
        out = -1 if y == 0 else 1
        level.light(x, y - out * 90, 330, 3.0, 420, (0.45, 1.0, 0.65), False, 0.0)
        outside = level.model(sm("SM_Outside"), x, y + out * 1500, 400, -90 if out > 0 else 90, (1, 1, 1), "Building", False)      # what shows through an open door
        outside.set_actor_label("Outside")
    ground = level.model(CUBE, W / 2, D / 2, -14, 0, ((W + 6000) / 100, (D + 6000) / 100, 0.06), "Building")
    ground.static_mesh_component.set_material(0, asset(ART + "/MI_Terrazzo"))
    for tag, x, y in L.STARTS:
        start = level.spawn(unreal.PlayerStart, x, y, 100, 0, None, "Starts")
        start.set_editor_property("player_start_tag", tag)
    level.night()
    level.finish(bps["mode"])


# ------------------------------------------------------------------ menu scenes
def doll(level, name, x, y, yaw, scale=0.94, z=0, start=0.0):
    actor = level.spawn(unreal.SkeletalMeshActor, x, y, z, yaw - 90, "Doll_" + name, "Cast")
    c = actor.skeletal_mesh_component
    c.set_skeletal_mesh_asset(asset(f"{ART}/Characters/SKM_{name}"))
    c.set_editor_property("animation_mode", unreal.AnimationMode.ANIMATION_SINGLE_NODE)
    data = c.get_editor_property("animation_data")
    data.set_editor_property("anim_to_play", asset(f"{ANIMS}{name}_Menu"))
    data.set_editor_property("saved_looping", True)
    data.set_editor_property("saved_playing", True)
    data.set_editor_property("saved_position", start)
    c.set_editor_property("animation_data", data)
    actor.set_actor_scale3d(unreal.Vector(scale, scale, scale))
    if name == "Teacher":
        for mesh, grip in (("SM_Ruler", RULER_GRIP), ("SM_RecordBook", BOOK_GRIP)):
            item = level.model(sm(mesh), x, y, z, folder="Cast")
            item.static_mesh_component.set_mobility(unreal.ComponentMobility.MOVABLE)
            rule = unreal.AttachmentRule.SNAP_TO_TARGET
            item.attach_to_actor(actor, grip[0], rule, rule, rule, False)
            local = hand_grip(*grip)
            item.root_component.set_editor_property("relative_location", local.translation)
            item.root_component.set_editor_property("relative_rotation", local.rotation.rotator())
    return actor


def room(level, windows, moon):
    """A corner of the library: back wall along Y at x = 0, camera looks towards -X."""
    for path in ("SM_Floor_0", "SM_Ceiling_0"):
        level.model(asset(f"{ART}/Building/{path}"), 0, -3600)
    # reuse the west wall of the reading rooms, which has windows
    level.model(asset(f"{ART}/Building/SM_Wall_08"), 0, -3600)
    for i, w in enumerate(windows):
        level.model(sm("SM_WindowFrame"), 0, w)
        level.model(sm("SM_WindowGlass0" if i == moon else f"SM_WindowGlass{1 + i % 4}"), -14, w, shadow=False)
        level.model(sm("SM_Curtain"), 10, w)


def fairy_lights(level, fixed, start, end, vertical, face, z=402):
    """Strings of little lamps along a wall between two columns."""
    count = round((end - start) / 400)
    each = (end - start) / count
    for k in range(count):
        at = start + k * each
        # the model runs along +Y with the wall behind it at x = 0
        if vertical:
            x, y, yaw = fixed + face * 10, at if face > 0 else at + each, 0 if face > 0 else 180
        else:
            x, y, yaw = at + each if face > 0 else at, fixed + face * 10, 90 if face > 0 else -90
        level.model(sm("SM_FairyLights"), x, y, z, yaw, (1, each / 400, 1), shadow=False)


def camera(level, x, y, z, target, fov):
    dx, dy, dz = target[0] - x, target[1] - y, target[2] - z
    actor = level.spawn(unreal.CameraActor, x, y, z, math.degrees(math.atan2(dy, dx)), "MenuCamera", None, math.degrees(math.atan2(dz, math.hypot(dx, dy))))
    c = actor.camera_component
    c.set_editor_property("field_of_view", fov)
    c.set_editor_property("constrain_aspect_ratio", False)


def west_windows():
    run = next(r for r in L.wall_runs() if r[4] and r[0] == 0)
    return [w - 3600 for w in L.window_centres(run) if w > 2700]


def main_menu():
    level = Level("L_MainMenu")
    windows = west_windows()
    room(level, windows, 1)
    fairy_lights(level, 0, windows[1] - 800, windows[1] + 800, True, 1, 392)
    w = windows[1]
    level.model(sm("SM_Shelf_500_250"), 330, w - 545, 0, 0)
    level.model(sm("SM_Shelf_500_250"), 90, w + 640, 0, 0)
    level.model(sm("SM_Rug0"), 420, w + 60, 0, 90, shadow=False)
    level.model(sm("SM_ReadingDesk"), 170, w - 60, 0, 90)
    level.desk_lamp(138, w - 64, 75.5, 270)
    level.model(sm("SM_Plant"), 60, w - 225)
    level.model(sm("SM_Globe"), 90, w + 330, 0, 40)
    level.model(sm("SM_Poster2"), 10, w - 215, 235)
    for name, x, y, yaw, scale, start in (("Teacher", 300, w + 25, 6, 1.18, 0.0), ("Monitor", 400, w - 70, 14, 1.02, 1.6), ("Scholar", 370, w - 180, 20, 1.02, 0.8)):
        doll(level, name, x, y, yaw, scale, start=start)
    level.light(620, w + 150, 330, 5, 1100, (1.0, 0.84, 0.64), False, 0.0, 60)
    # the camera is offset so the cast stands to the right of the menu panels
    camera(level, 830, w + 130, 150, (330, w + 40, 138), 62)
    level.night(yaw=40, pitch=-32)
    level.finish(cls("IVMainMenuGameMode"))


LOBBY_TEACHER_X, LOBBY_STUDENT_X = 420, 290      # the teacher stands in front of the three students


def lobby():
    level = Level("L_Lobby")
    windows = west_windows()
    room(level, windows, 1)
    fairy_lights(level, 0, windows[1] - 800, windows[1] + 800, True, 1, 392)
    w = windows[1]
    level.model(sm("SM_Rug0"), 330, w, 0, 90, (1, 1.15, 1), shadow=False)
    for y in (w - 560, w + 560):
        level.model(sm("SM_Shelf_500_250"), 170, y, 0, 90)
    for y in (w - 330, w + 330):
        level.model(sm("SM_Plant"), 90, y)
    level.model(sm("SM_NoticeBoard"), 10, w - 215, 205)
    level.model(sm("SM_Poster0"), 10, w + 215, 205)
    # seen from the camera the cards run left to right: teacher, scholar, athlete, monitor
    for i, (name, scale) in enumerate((("Teacher", 1.18), ("Scholar", 1.02), ("Athlete", 1.02), ("Monitor", 1.02))):
        side = 1 if CAMERA_LEFT_IS_PLUS_Y else -1
        doll(level, name, LOBBY_TEACHER_X if name == "Teacher" else LOBBY_STUDENT_X, w + side * (1.5 - i) * 110, 0, scale, start=i * 0.7)
    level.light(700, w, 330, 6, 1100, (1.0, 0.84, 0.64), False, 0.0, 60)
    camera(level, 960, w, 122, (350, w, 36), 56)
    level.night(yaw=40, pitch=-32)
    level.finish(cls("IVLobbyGameMode"))

# looking towards -X, Unreal's left-handed axes put +Y on the left
CAMERA_LEFT_IS_PLUS_Y = True

stages = os.environ.get("MAP_STAGES", "blueprints library menus").split()
if "blueprints" in stages:
    blueprints = make_blueprints(*make_input())
else:
    names = dict(teacher="BP_Teacher", student="BP_Student", terminal="BP_Terminal", door="BP_ExitDoor", chair="BP_DetentionChair", cart="BP_BookCart", vault="BP_VaultPoint", vent="BP_Vent", mode="BP_GameMode")
    blueprints = {k: must(unreal.load_class(None, f"{ROOT}/Blueprints/{v}.{v}_C"), v) for k, v in names.items()}
if "library" in stages:
    library(blueprints)
if "menus" in stages:
    main_menu()
    lobby()
unreal.log("MAPS DONE")
