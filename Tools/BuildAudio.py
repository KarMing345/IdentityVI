"""合成全部音效并导入 /Game/IVI/Audio。声音由公式生成，没有版权问题。"""
import math
import os
import random
import struct
import wave
import unreal

RATE = 22050
OUT = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()), "GeneratedAudio")
os.makedirs(OUT, exist_ok=True)
random.seed(6)


def render(seconds, sample):
    return [sample(i / RATE) for i in range(int(seconds * RATE))]


def tone(freq, t):
    return math.sin(2 * math.pi * freq * t)


def noise():
    return random.uniform(-1, 1)


def heartbeat(t):
    beat = lambda start: math.exp(-(t - start) * 22) * tone(55, t - start) if t >= start else 0
    return beat(0) + 0.7 * beat(0.16)


def bell(t):
    # 三声铃
    local = t % 0.9
    return 0.4 * math.exp(-local * 3.5) * (tone(880, local) + 0.6 * tone(1320, local) + 0.35 * tone(2217, local))


def fan(t):
    # 只用整数赫兹，1 秒后首尾相接，循环时没有爆音
    return 0.12 * tone(100, t) + 0.07 * tone(200, t) + 0.05 * tone(317, t) + 0.03 * tone(741, t) * (0.7 + 0.3 * tone(3, t))


def digit(t):
    freq = 660 if t < 0.12 else 990
    return 0.4 * tone(freq, t) * math.exp(-(t if t < 0.12 else t - 0.12) * 7)


def alarm(t):
    return 0.35 * (1 if tone(720 if (t * 4) % 2 < 1 else 540, t) > 0 else -1) * min(1, (1.6 - t) * 5)


SOUNDS = {
    "Heartbeat": (0.45, heartbeat),
    "Bell": (2.7, bell),
    "Fan": (1.0, fan),
    "Digit": (0.8, digit),
    "Alarm": (1.6, alarm),
    "Swing": (0.3, lambda t: 0.5 * noise() * math.sin(math.pi * t / 0.3) ** 2),
    "Hit": (0.35, lambda t: math.exp(-t * 16) * (0.6 * noise() * math.exp(-t * 30) + 0.8 * tone(110, t))),
    "Cart": (0.9, lambda t: math.exp(-t * 6) * (0.6 * noise() + 0.5 * tone(70, t))),
    "Seat": (0.5, lambda t: math.exp(-t * 12) * (0.4 * noise() + 0.7 * tone(180, t))),
    "Door": (1.4, lambda t: 0.5 * math.exp(-t * 2.5) * (tone(90 + 40 * t, t) + 0.3 * noise())),
    "Vent": (0.9, lambda t: 0.5 * math.exp(-t * 5) * (tone(310, t) + 0.6 * tone(467, t) + 0.3 * noise())),
}

tools = unreal.AssetToolsHelpers.get_asset_tools()
for name, (seconds, sample) in SOUNDS.items():
    data = render(seconds, sample)
    path = os.path.join(OUT, f"S_{name}.wav")
    with wave.open(path, "wb") as f:
        f.setnchannels(1)
        f.setsampwidth(2)
        f.setframerate(RATE)
        f.writeframes(b"".join(struct.pack("<h", int(max(-1, min(1, v)) * 30000)) for v in data))

    task = unreal.AssetImportTask()
    task.set_editor_property("filename", path)
    task.set_editor_property("destination_path", "/Game/IVI/Audio")
    task.set_editor_property("destination_name", "S_" + name)
    task.set_editor_property("automated", True)
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("save", True)
    tools.import_asset_tasks([task])
    asset = unreal.load_asset(f"/Game/IVI/Audio/S_{name}")
    if not asset:
        raise RuntimeError("AUDIO could not import " + name)
    if name == "Fan":
        asset.set_editor_property("looping", True)
        unreal.EditorAssetLibrary.save_loaded_asset(asset)
unreal.log("AUDIO DONE")
