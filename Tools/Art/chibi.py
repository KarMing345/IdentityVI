"""
Chibi proportions on the UE mannequin skeleton. Every bone keeps its rotation; only the distances between bones shrink,
so the mannequin's animations still fit. Shared by characters.py (Blender) and import_art.py (Unreal).
"""
import json
import os

BONES = json.load(open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "manny_bones.json")))
FOOT_HEIGHT = 7.0


def factor(bone):
    if bone.startswith("thigh_twist") or bone.startswith("calf") or bone.startswith("foot"):
        return 0.42
    if bone.startswith("thigh"):
        return 0.65
    if bone.startswith("ball"):
        return 0.75
    if bone.startswith("spine") or bone.startswith("clavicle") or bone == "neck_01":
        return 0.60
    if bone in ("neck_02", "head"):
        return 0.50
    if bone.startswith("upperarm") and "twist" not in bone:
        return 0.62
    return 0.52         # rest of the arms, hands and fingers


def positions():
    """Bone name -> position in the reference pose (component space)."""
    out = {}

    def place(bone):
        if bone in out:
            return out[bone]
        data = BONES[bone]
        parent = data["parent"]
        if parent not in BONES:
            out[bone] = list(data["pos"])
        elif bone == "pelvis":
            leg = BONES["thigh_l"]["pos"][2] - BONES["foot_l"]["pos"][2]
            hip = data["pos"][2] - BONES["thigh_l"]["pos"][2]
            out[bone] = [0.0, 1.0, FOOT_HEIGHT + leg * factor("calf_l") + hip * factor("thigh_l")]
        elif bone.startswith("ik_foot_") and bone != "ik_foot_root":
            out[bone] = list(place("foot" + bone[-2:]))
        elif bone in ("ik_hand_gun", "ik_hand_r"):
            out[bone] = list(place("hand_r"))
        elif bone == "ik_hand_l":
            out[bone] = list(place("hand_l"))
        elif parent == "root":
            out[bone] = list(data["pos"])
        else:
            base, k = place(parent), factor(bone)
            out[bone] = [base[i] + (data["pos"][i] - BONES[parent]["pos"][i]) * k for i in range(3)]
        return out[bone]

    for name in BONES:
        place(name)
    return out