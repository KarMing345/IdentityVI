"""
Pictures for the map picker in the lobby: the finished maps in the game's own light, seen from above at an angle, without the ceiling.
First: Tools/TakePhotos.ps1 -Map L_Library_A -Out PhotosPlanA -PlainMode -Views 'picture,3000,6000,7613,-65,-90,60'  (and B, C, D; L_Library goes to PhotosPlanClassic). Needs Pillow. Then import_ui.py.
"""
import os

from PIL import Image, ImageEnhance

SAVED = os.path.join(os.path.dirname(os.path.abspath(__file__)), "../../Saved")
for key in ("Classic", "A", "B", "C", "D"):
    photo = Image.open(f"{SAVED}/PhotosPlan{key}/picture.png").convert("RGB")
    photo = photo.crop((160, 50, 1120, 650))
    photo = ImageEnhance.Color(photo.point([round(255 * (v / 255) ** 0.68) for v in range(256)] * 3)).enhance(1.2)      # small on screen, so a little brighter
    photo.save(f"{SAVED}/ArtSource/UI/T_Map{key}.png")
print("MAP PICTURES DONE")
