"""Film strips of the movements on the real models: blender -b -P moves_preview.py -- out.png Teacher:Attack Scholar:Run@90 ... (view angle after @, 90 = from the front)"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
wanted = sys.argv[sys.argv.index("--") + 1:]
sys.argv = ["blender", "--", wanted[0], "1"]
exec(open(HERE + "/preview.py").read().split("tiles = []")[0])
import numpy as np  # noqa: E402

import moves  # noqa: E402

COUNT, W, H = 6, 260, 330
scene.render.resolution_x, scene.render.resolution_y = W, H
scene.eevee.taa_render_samples = 4
O = {k: np.array(v["pos"]) for k, v in moves.chibi.BONES.items()}
GRIPS = {"SM_Ruler": ("hand_r", (-49.1, 18.6, 101.2), (0.0, 1.0, 0.12), (1, 0, 0)), "SM_RecordBook": ("hand_l", (49.1, 19.8, 98.3), (0.1, 1, 0.0), (1, 0, 0.35))}
actors = {}


def actor(name):
    if name not in actors:
        data = json.load(open(f"{OUT}/Characters/SKM_{name}.json"))
        items = []
        for obj, part in zip(load("SKM_" + name), data["parts"]):
            v = np.array(part["v"]).reshape(-1, 3)
            bones = sorted({b for w in part["w"] for b in w})
            weights = np.zeros((len(v), len(bones)))
            for i, w in enumerate(part["w"]):
                for b, x in w.items():
                    weights[i, bones.index(b)] = x
            items.append((obj, v, bones, weights))
        if name == "Teacher":
            for mesh, (bone, place, z, y) in GRIPS.items():
                z = moves.unit(np.array(z, float))
                y = moves.unit(np.array(y, float) - z * z.dot(y))
                turn = np.column_stack([np.cross(y, z), y, z])
                data = json.load(open(f"{OUT}/Meshes/{mesh}.json"))
                for obj, part in zip(load(mesh), data["parts"]):
                    v = np.array(part["v"]).reshape(-1, 3) @ turn.T + (np.array(place) - O[bone]) + moves.P[bone]
                    items.append((obj, v, [bone], np.ones((len(v), 1))))
        actors[name] = items
    return actors[name]


rows = wanted[1:]
sheet = np.ones((len(rows) * H, COUNT * W, 4), dtype=np.float32)
floor = bpy.data.meshes.new("floor")
floor.from_pydata([(-3, -3, 0), (3, -3, 0), (3, 3, 0), (-3, 3, 0)], [], [(0, 1, 2, 3)])
ground = bpy.data.objects.new("floor", floor)
ground.data.materials.append(material("Parquet2"))
scene.collection.objects.link(ground)
for r, spec in enumerate(rows):
    spec, _, view = spec.partition("@")
    who, _, name = spec.partition(":")
    for other, items in actors.items():
        for obj, *_ in items:
            obj.hide_render = other != who
    items = actor(who)
    frames, fn = moves.CLIPS[name]
    yaw = math.radians(-float(view or 40))
    center = Vector((0, 0, 0.68))
    camera.location = center + Vector((math.cos(yaw), math.sin(yaw), 0.22)).normalized() * 3.3
    camera.rotation_euler = (center - camera.location).to_track_quat("-Z", "Y").to_euler()
    for c in range(COUNT):
        rot, pos = moves.solve(fn(c / COUNT if name != "Attack" else (0, .2, .3, .36, .55, .8)[c]))
        for obj, v, bones, weights in items:
            out = sum(weights[:, [i]] * ((v - moves.P[b]) @ rot[b].T + pos[b]) for i, b in enumerate(bones)) / 100
            out[:, 1] *= -1
            obj.data.vertices.foreach_set("co", out.astype(np.float32).ravel())
            obj.data.update()
        path = f"{target}.tmp.png"
        scene.render.filepath = path
        bpy.ops.render.render(write_still=True)
        image = bpy.data.images.load(path)
        image.colorspace_settings.name = "Non-Color"
        px = np.empty(W * H * 4, dtype=np.float32)
        image.pixels.foreach_get(px)
        bpy.data.images.remove(image)
        y = (len(rows) - 1 - r) * H
        sheet[y:y + H, c * W:(c + 1) * W] = px.reshape(H, W, 4)
os.remove(f"{target}.tmp.png")
out = bpy.data.images.new("sheet", COUNT * W, len(rows) * H)
out.colorspace_settings.name = "Non-Color"
out.pixels.foreach_set(sheet.ravel())
out.filepath_raw, out.file_format = target, "PNG"
out.save()
print("PREVIEW DONE")
