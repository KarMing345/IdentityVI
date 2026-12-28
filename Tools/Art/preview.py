"""Renders saved meshes to one contact sheet: blender -b -P preview.py -- out.png [columns] name name ..."""
import json
import math
import os
import sys

import bpy
from mathutils import Vector

OUT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))).replace("\\", "/") + "/Saved/ArtSource"
args = sys.argv[sys.argv.index("--") + 1:]
target, columns, names = args[0], int(args[1]), args[2:]
bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
COLORS = {"Wood": (0.50, 0.32, 0.17), "Iron": (0.5, 0.5, 0.52), "Stone": (0.6, 0.6, 0.6), "Parquet": (0.55, 0.40, 0.25)}
GLOW = {"LampWhite": (1, 0.97, 0.9), "VentGlow": (1, 0.6, 0.15)}


def picture(name):
    path = f"{OUT}/Textures/{name[0].lower() + name[1:]}_D.png".replace("screenDone", "screendone")
    return path if os.path.exists(path) else None

mats = {}


def material(name):
    if name not in mats:
        m = mats[name] = bpy.data.materials.new(name)
        m.use_nodes = True
        bsdf = m.node_tree.nodes["Principled BSDF"]
        bsdf.inputs["Roughness"].default_value = 0.3 if name == "Brass" else 0.7
        bsdf.inputs["Metallic"].default_value = 0.8 if name in ("Brass", "Iron") else 0
        if name in GLOW:
            bsdf.inputs["Emission Color"].default_value = (*GLOW[name], 1)
            bsdf.inputs["Emission Strength"].default_value = 1.5
        elif picture(name):
            image = m.node_tree.nodes.new("ShaderNodeTexImage")
            image.image = bpy.data.images.load(picture(name))
            m.node_tree.links.new(image.outputs[0], bsdf.inputs["Base Color"])
        else:
            m.use_backface_culling = name == "Outline"
            vc = m.node_tree.nodes.new("ShaderNodeVertexColor")
            vc.layer_name = "Col"
            mix = m.node_tree.nodes.new("ShaderNodeMix")
            mix.data_type, mix.blend_type = "RGBA", "MULTIPLY"
            mix.inputs[0].default_value = 1
            mix.inputs[7].default_value = (*COLORS.get(name, (1, 1, 1)), 1)
            m.node_tree.links.new(vc.outputs[0], mix.inputs[6])
            m.node_tree.links.new(mix.outputs[2], bsdf.inputs["Base Color"])
    return mats[name]


def load(name):
    folder = next(f for f in ("Meshes", "Characters", "Building") if os.path.exists(f"{OUT}/{f}/{name}.json"))
    data = json.load(open(f"{OUT}/{folder}/{name}.json"))
    objects = []
    for part in data["parts"]:
        v, t = part["v"], part["t"]
        mesh = bpy.data.meshes.new(name)
        mesh.from_pydata([(v[i] / 100, -v[i + 1] / 100, v[i + 2] / 100) for i in range(0, len(v), 3)], [], [tuple(t[i:i + 3]) for i in range(0, len(t), 3)])
        colors = mesh.color_attributes.new("Col", "FLOAT_COLOR", "POINT")
        c = part["c"]
        for i in range(len(v) // 3):
            colors.data[i].color = (*c[i * 3:i * 3 + 3], 1)
        uv = part["uv"]
        layer = mesh.uv_layers.new()
        for loop in mesh.loops:
            layer.data[loop.index].uv = (uv[loop.vertex_index * 2], 1 - uv[loop.vertex_index * 2 + 1])
        n = part["n"]
        mesh.normals_split_custom_set_from_vertices([(n[i], -n[i + 1], n[i + 2]) for i in range(0, len(n), 3)])
        mesh.materials.append(material(part["mat"]))
        obj = bpy.data.objects.new(name, mesh)
        scene.collection.objects.link(obj)
        objects.append(obj)
    return objects


world = bpy.data.worlds.new("w")
scene.world = world
world.use_nodes = True
world.node_tree.nodes["Background"].inputs[0].default_value = (0.8, 0.88, 1.0, 1)
world.node_tree.nodes["Background"].inputs[1].default_value = 0.7
for rotation, energy, color in (((50, 0, -40), 2.4, (1, 0.96, 0.88)), ((60, 0, 130), 0.6, (0.8, 0.9, 1))):
    light = bpy.data.lights.new("sun", "SUN")
    light.energy, light.color, light.angle = energy, color, 0.1
    o = bpy.data.objects.new("sun", light)
    o.rotation_euler = [math.radians(a) for a in rotation]
    scene.collection.objects.link(o)
camera = bpy.data.objects.new("cam", bpy.data.cameras.new("cam"))
scene.collection.objects.link(camera)
scene.camera = camera
camera.data.lens = 60
camera.data.clip_end = 1000
scene.render.engine = "BLENDER_EEVEE"
scene.eevee.taa_render_samples = 16
scene.view_settings.view_transform = "Standard"
size = 480
scene.render.resolution_x = scene.render.resolution_y = size
tiles = []
for name in names:
    name, _, view = name.partition("@")
    objects = load(name)
    points = [o.matrix_world @ Vector(c) for o in objects for c in o.bound_box]
    low = Vector([min(p[i] for p in points) for i in range(3)])
    high = Vector([max(p[i] for p in points) for i in range(3)])
    center, radius = (low + high) / 2, (high - low).length / 2
    if view.startswith("head"):
        center, radius, view = Vector((0, 0, 1.10)), 0.36, view[4:]
    yaw = math.radians(float(view or 35))
    direction = Vector((math.cos(yaw), math.sin(yaw), 0.35)).normalized()
    camera.location = center + direction * radius * 3.7
    camera.rotation_euler = (center - camera.location).to_track_quat("-Z", "Y").to_euler()
    path = f"{target}.{len(tiles)}.png"
    scene.render.filepath = path
    bpy.ops.render.render(write_still=True)
    tiles.append(path)
    for o in objects:
        o.hide_render = True      # removing them crashes Blender 5.1 after a few renders

import numpy as np  # noqa: E402
rows = math.ceil(len(tiles) / columns)
sheet = np.ones((rows * size, columns * size, 4), dtype=np.float32)
for i, path in enumerate(tiles):
    image = bpy.data.images.load(path)
    image.colorspace_settings.name = "Non-Color"
    px = np.empty(size * size * 4, dtype=np.float32)
    image.pixels.foreach_get(px)
    r, c = rows - 1 - i // columns, i % columns
    sheet[r * size:(r + 1) * size, c * size:(c + 1) * size] = px.reshape(size, size, 4)
    os.remove(path)
out = bpy.data.images.new("sheet", columns * size, rows * size)
out.colorspace_settings.name = "Non-Color"
out.pixels.foreach_set(sheet.ravel())
out.filepath_raw, out.file_format = target, "PNG"
out.save()
print("PREVIEW DONE")
