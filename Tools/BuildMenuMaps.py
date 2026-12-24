"""生成 L_MainMenu 与 L_Lobby。两张图都是空的，界面由 GameMode 指定的 HUD 显示。不会碰 L_Library。"""
import unreal

EAL = unreal.EditorAssetLibrary
levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)

for name, mode in (("L_MainMenu", "IVMainMenuGameMode"), ("L_Lobby", "IVLobbyGameMode")):
    path = "/Game/IVI/Maps/" + name
    if EAL.does_asset_exist(path):
        EAL.delete_asset(path)
    if not levels.new_level(path):
        raise RuntimeError("MENUMAPS could not create " + path)
    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    mode_class = unreal.load_class(None, "/Script/IdentityVI." + mode)
    if not mode_class:
        raise RuntimeError("MENUMAPS missing class " + mode)
    world.get_world_settings().set_editor_property("default_game_mode", mode_class)
    if not levels.save_current_level():
        raise RuntimeError("MENUMAPS could not save " + path)
unreal.log("MENUMAPS DONE")
