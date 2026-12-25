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

# ---------------------------------------------------------------- interface
def pluck(freq, t, start=0.0, fall=9.0):
    """Soft music-box note."""
    t -= start
    if t < 0:
        return 0
    return min(1, t * 400) * math.exp(-t * fall) * (tone(freq, t) + 0.35 * tone(freq * 2, t) * math.exp(-t * 6) + 0.12 * tone(freq * 4, t) * math.exp(-t * 14))


def melody(notes, step, fall=6.0, level=0.34):
    return lambda t: level * sum(pluck(f, t, i * step, fall) for i, f in enumerate(notes))


SOUNDS.update({
    "Hover": (0.09, lambda t: 0.22 * pluck(1175, t, 0, 60)),
    "Click": (0.16, lambda t: 0.35 * (pluck(587, t, 0, 40) + pluck(880, t, 0.03, 34))),
    "Pop": (0.22, lambda t: 0.35 * pluck(520 + 900 * min(t, 0.08), t, 0, 26)),
    "Ready": (0.5, melody((784, 1175), 0.09, 9)),
    "Perfect": (0.7, melody((1047, 1319, 1568), 0.06, 8, 0.28)),
    "Miss": (0.55, lambda t: 0.32 * math.exp(-t * 5) * (tone(196 - 60 * t, t) + 0.5 * tone(208 - 60 * t, t))),
    "Tick": (0.08, lambda t: 0.4 * pluck(1568, t, 0, 70)),
    "Win": (2.2, melody((523, 659, 784, 1047, 1319, 1568), 0.13, 2.6, 0.24)),
    "Lose": (2.2, melody((440, 392, 349, 294), 0.26, 2.4, 0.30)),
})


def add_note(buffer, start, freq, length, level, fall):
    """Mixes one electric-piano note into a loop; its tail wraps round to the beginning, so the loop has no seam."""
    first = int(start * RATE)
    w = 2 * math.pi * freq / RATE
    size = len(buffer)
    for i in range(int(length * RATE)):
        t = i / RATE
        env = level * min(1, t * 60) * math.exp(-t * fall) * min(1, (length - t) * 8)
        buffer[(first + i) % size] += env * (math.sin(w * i + 0.6 * math.exp(-t * 4) * math.sin(2 * w * i)))


def music(seconds):
    """Quiet lo-fi waltz for the menu: Fmaj7, Em7, Dm7, Cmaj7."""
    out = [0.0] * int(seconds * RATE)
    bar = seconds / 8
    chords = ((174.6, 220.0, 261.6, 329.6), (164.8, 196.0, 246.9, 293.7), (146.8, 174.6, 220.0, 261.6), (130.8, 164.8, 196.0, 246.9))
    tune = (659, 587, 523, 494, 440, 523, 392, 494)
    for b in range(8):
        chord = chords[b % 4]
        add_note(out, b * bar, chord[0] / 2, bar * 1.2, 0.16, 1.1)
        for k, freq in enumerate(chord):
            add_note(out, b * bar + bar / 3 * (1 if k < 2 else 2) + 0.012 * k, freq, 1.6, 0.075, 1.8)
        add_note(out, b * bar + bar / 6, tune[b], 1.8, 0.055, 2.2)
        add_note(out, b * bar + bar * 5 / 6, tune[(b + 3) % 8], 1.4, 0.035, 2.6)
    return out


def night(seconds):
    """Air in an empty library with a clock ticking somewhere: smoothed noise, cross-faded into a loop."""
    size, fade = int(seconds * RATE), RATE
    raw, low = [], 0.0
    for _ in range(size + fade):
        low += 0.02 * (noise() - low)
        raw.append(low * 0.55)
    out = [raw[i] if i >= fade else raw[i] * (i / fade) + raw[size + i] * (1 - i / fade) for i in range(size)]
    for s in range(int(seconds)):
        add_note(out, s, 1900 if s % 2 else 1650, 0.05, 0.035, 70)
    add_note(out, 2.5, 110.0, 6, 0.05, 0.5)
    add_note(out, 8.5, 98.0, 6, 0.05, 0.5)
    return out


SOUNDS["Music"] = (19.2, music)
SOUNDS["Night"] = (12.0, night)

# a level check, because nobody listens while this runs
def check_level(name, data):
    peak = max(abs(v) for v in data)
    if peak > 1.3 or peak < 0.02:
        raise RuntimeError(f"AUDIO {name} peak {peak:.2f}")
    unreal.log(f"AUDIO {name} peak {peak:.2f} step at loop point {abs(data[0] - data[-1]):.3f}")


tools = unreal.AssetToolsHelpers.get_asset_tools()
for name, (seconds, sample) in SOUNDS.items():
    data = sample(seconds) if name in ("Music", "Night") else render(seconds, sample)
    check_level(name, data)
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
    if name in ("Fan", "Music", "Night"):
        asset.set_editor_property("looping", True)
        unreal.EditorAssetLibrary.save_loaded_asset(asset)
unreal.log("AUDIO DONE")
