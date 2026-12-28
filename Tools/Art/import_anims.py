"""Saved/ArtSource/Anims/*.json (moves.py) -> /Game/IVI/Anims/A_*"""
import glob
import json

import unreal

mesh = unreal.load_asset("/Game/IVI/Art/Characters/SKM_Scholar")   # the four characters have the same bones
count = 0
for path in sorted(glob.glob(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()) + "ArtSource/Anims/*.json")):
    d = json.load(open(path))
    asset = unreal.IVArtTools.make_anim(f"/Game/IVI/Anims/A_{d['name']}", mesh, d["bones"], d["rotations"], d["pelvis"], d["frames"], d["fps"])
    if not asset or not unreal.EditorAssetLibrary.save_loaded_asset(asset, False):
        raise RuntimeError("ART could not make " + d["name"])
    count += 1
unreal.log(f"ART {count} movements")
if count:
    unreal.log("ANIMS DONE")
