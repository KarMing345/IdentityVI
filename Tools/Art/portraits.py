"""Renders the four heads as interface badges with a transparent background: blender -b -P portraits.py"""
import math
import os
import sys

import bpy
import numpy as np
from mathutils import Vector

HERE = os.path.dirname(os.path.abspath(__file__))
DEST = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))).replace("\\", "/") + "/Saved/ArtSource/UI"
os.makedirs(DEST, exist_ok=True)
sys.argv = ["blender", "--", DEST + "/_unused.png", "1"]     # preview.py reads these; no names = only the scene set-up
source = open(os.path.join(HERE, "preview.py"), encoding="utf-8").read().split("import numpy as np")[0]
exec(compile(source, "preview.py", "exec"), globals())

SIZE = 512
scene.render.film_transparent = True
scene.render.image_settings.color_mode = "RGBA"
scene.render.resolution_x = scene.render.resolution_y = SIZE
scene.eevee.taa_render_samples = 48
for name, height in (("Teacher", 1.13), ("Scholar", 1.12), ("Athlete", 1.13), ("Monitor", 1.13)):
    objects = load("SKM_" + name)
    direction = Vector((math.cos(math.radians(-74)), math.sin(math.radians(-74)), 0.10)).normalized()
    center = Vector((0, 0, height))
    camera.location = center + direction * 1.62
    camera.rotation_euler = (center - camera.location).to_track_quat("-Z", "Y").to_euler()
    path = f"{DEST}/T_Face{name}.png"
    scene.render.filepath = path
    bpy.ops.render.render(write_still=True)
    image = bpy.data.images.load(path)
    image.colorspace_settings.name = "Non-Color"
    px = np.empty(SIZE * SIZE * 4, dtype=np.float32)
    image.pixels.foreach_get(px)
    px = px.reshape(SIZE, SIZE, 4)      # row 0 is the bottom
    # the shoulders end inside the badge circle, hair may stick out at the top
    y, x = np.mgrid[0:SIZE, 0:SIZE] + 0.5
    distance = np.hypot(x - SIZE / 2, y - SIZE / 2)
    inside = np.clip((SIZE * 0.44 - distance) + 0.5, 0, 1)
    grey = px[..., :3].mean(axis=2, keepdims=True)
    px[..., :3] = np.clip((grey + (px[..., :3] - grey) * 1.45) * 1.14, 0, 1)      # the studio light washes the colours out
    px[..., 3] *= np.where(y > SIZE / 2, 1.0, inside)
    image.pixels.foreach_set(px.ravel())
    image.save()
    for o in objects:
        o.hide_render = True
print("PORTRAITS DONE")
