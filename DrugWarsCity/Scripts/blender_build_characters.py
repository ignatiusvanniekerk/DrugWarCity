"""
Drug Wars: City Walk - procedural character builder (Blender 5.x, run inside Blender).

Builds UE-Manny-style jointed mannequin NPCs from the design sheets:
  SK_LoanShark, SK_MarketDealer, SK_Clinic, SK_GunDealer, SK_PlayerHands

Every character shares the same UE5-Manny-compatible skeleton (root/pelvis/spine_01-03/
neck_01/head/clavicle/upperarm/lowerarm/hand/thigh/calf/foot/ball), rigid-skinned, A-pose.
Units: scene scale 0.01 => 1 Blender unit = 1 cm, character is ~180 cm tall.

Exports GLB (metres, reliable units) + FBX, plus preview renders.
Run:  blender --background --python blender_build_characters.py
  or exec() it from the MCP execute_blender_code tool.
"""

import bpy
import math
import json
import os
from mathutils import Vector, Euler, Matrix

OUT_DIR = r"F:\DrugWars\DrugWarsCity\Content\Characters"
PREV_DIR = os.path.join(OUT_DIR, "Previews")
BLEND_PATH = os.path.join(OUT_DIR, "Source", "DWCharacters.blend")
LOG_PATH = os.path.join(OUT_DIR, "build.log")

os.makedirs(OUT_DIR, exist_ok=True)
os.makedirs(PREV_DIR, exist_ok=True)
os.makedirs(os.path.dirname(BLEND_PATH), exist_ok=True)

_logfile = open(LOG_PATH, "w", encoding="utf-8")


def log(msg):
    _logfile.write(str(msg) + "\n")
    _logfile.flush()
    print(msg, flush=True)

# --------------------------------------------------------------------------- palette


def srgb(hexstr):
    h = hexstr.lstrip("#")
    out = []
    for i in (0, 2, 4):
        c = int(h[i:i + 2], 16) / 255.0
        out.append(c / 12.92 if c <= 0.04045 else ((c + 0.055) / 1.055) ** 2.4)
    return (out[0], out[1], out[2], 1.0)


PALETTE = {
    "mannequin": "#C7C6BE",
    "mannequin_clinic": "#DDE3D3",
    "skin": "#8A6B4F",
    "shirt_white": "#E7E5DC",
    "tie_dark": "#34343C",
    "trouser_dark": "#2E3138",
    "gold": "#C9A227",
    "ledger_cover": "#5D4630",
    "paper": "#E4DFC8",
    "hoodie_dark": "#3B3C34",
    "cap_dark": "#454C56",
    "hoodie_hem": "#33342D",
    "pants_grey": "#34352F",
    "shoe_dark": "#22231E",
    "labcoat": "#ECEEE2",
    "apron": "#E3E6D6",
    "stain": "#B7BDA3",
    "metal": "#9BA1A0",
    "mint_desk": "#8FAF9A",
    "jacket_olive": "#3F4435",
    "glove_dark": "#28281F",
    "boot_dark": "#26261F",
    "coat_brown": "#55503F",
    "cuff_frayed": "#6C6751",
    "banknote": "#7C8A72",
    "watch_face": "#B9BDBA",
}

# --------------------------------------------------------------------------- scene reset

for _obj in list(bpy.data.objects):
    if _obj.mode != "OBJECT" and bpy.context.view_layer.objects.active is _obj:
        bpy.ops.object.mode_set(mode="OBJECT")
    bpy.data.objects.remove(_obj, do_unlink=True)
for _coll in list(bpy.data.collections):
    bpy.data.collections.remove(_coll)
for _mat in list(bpy.data.materials):
    bpy.data.materials.remove(_mat)

scene = bpy.context.scene
scene.unit_settings.system = "METRIC"
scene.unit_settings.scale_length = 0.01       # 1 BU == 1 cm
scene.unit_settings.length_unit = "CENTIMETERS"

materials = {}


def mat(key):
    if key in materials:
        return materials[key]
    m = bpy.data.materials.new("M_" + key)
    m.use_nodes = True
    bsdf = next(n for n in m.node_tree.nodes if n.type == "BSDF_PRINCIPLED")
    bsdf.inputs["Base Color"].default_value = srgb(PALETTE[key])
    bsdf.inputs["Roughness"].default_value = 0.35 if key == "gold" else 0.88
    bsdf.inputs["Metallic"].default_value = 1.0 if key == "metal" else (0.9 if key == "gold" else 0.0)
    # Workbench / material previews read these viewport values, not the node graph.
    m.diffuse_color = srgb(PALETTE[key])
    m.metallic = 0.9 if key in ("gold", "metal") else 0.0
    m.roughness = 0.35 if key == "gold" else 0.88
    materials[key] = m
    return m


# --------------------------------------------------------------------------- geometry helpers

PARTS = []          # (object, bone_name)
_current = None


def track(o):
    PARTS.append((o, _current))
    return o


def sphere(loc, scale, bone, matkey, rot=None, segments=24, rings=14, smooth=True):
    global _current
    _current = bone
    bpy.ops.mesh.primitive_uv_sphere_add(segments=segments, ring_count=rings,
                                         radius=1.0, location=loc)
    o = bpy.context.object
    o.scale = scale
    if rot is not None:
        o.rotation_mode = "QUATERNION"
        o.rotation_quaternion = rot
    o.data.materials.append(mat(matkey))
    if not smooth:
        for p in o.data.polygons:
            p.use_smooth = False
    return track(o)


def ellipsoid(p0, p1, rx, ry, bone, matkey, shrink=0.99, smooth=True):
    """Ellipsoid spanning p0..p1, local Z along the segment."""
    a, b = Vector(p0), Vector(p1)
    d = b - a
    length = d.length
    q = d.normalized().to_track_quat("Z", "Y")
    return sphere((a + b) * 0.5, (rx, ry, max(length * 0.5 * shrink, 0.1)),
                  bone, matkey, rot=q, smooth=smooth)


def box(center, size, bone, matkey, rot=(0, 0, 0), smooth=False):
    global _current
    _current = bone
    bpy.ops.mesh.primitive_cube_add(size=1.0, location=center)
    o = bpy.context.object
    o.scale = size
    o.rotation_euler = Euler(rot)
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=False)
    bev = o.modifiers.new("Bevel", "BEVEL")
    bev.width = min(size) * 0.12
    bev.segments = 2
    o.data.materials.append(mat(matkey))
    if not smooth:
        for p in o.data.polygons:
            p.use_smooth = False
    return track(o)


def disc(center, radius, depth, bone, matkey, rot=(0, 0, 0), verts=24):
    global _current
    _current = bone
    bpy.ops.mesh.primitive_cylinder_add(vertices=verts, radius=radius, depth=depth,
                                        location=center, rotation=rot)
    o = bpy.context.object
    o.data.materials.append(mat(matkey))
    return track(o)


def ring(center, major, minor, bone, matkey, rot=(0, 0, 0), smooth=True):
    global _current
    _current = bone
    bpy.ops.mesh.primitive_torus_add(major_radius=major, minor_radius=minor,
                                     major_segments=28, minor_segments=10,
                                     location=center, rotation=rot)
    o = bpy.context.object
    o.data.materials.append(mat(matkey))
    if not smooth:
        for p in o.data.polygons:
            p.use_smooth = False
    return track(o)


def rod(p0, p1, radius, bone, matkey, verts=10):
    global _current
    _current = bone
    a, b = Vector(p0), Vector(p1)
    d = b - a
    q = d.normalized().to_track_quat("Z", "Y")
    bpy.ops.mesh.primitive_cylinder_add(vertices=verts, radius=radius, depth=d.length,
                                        location=(a + b) * 0.5)
    o = bpy.context.object
    o.rotation_mode = "QUATERNION"
    o.rotation_quaternion = q
    o.data.materials.append(mat(matkey))
    return track(o)


# --------------------------------------------------------------------------- skeleton

def mirror(p):
    return (-p[0], p[1], p[2])


SKELETON = [
    # name, head, tail, parent, connected
    ("root",        (0, 0, 0),        (0, -12, 0),      None,      False),
    ("pelvis",      (0, 0, 94),       (0, 0, 106),      "root",    False),
    ("spine_01",    (0, 0, 106),      (0, 0, 120),      "pelvis",  True),
    ("spine_02",    (0, 0, 120),      (0, 0, 134),      "spine_01", True),
    ("spine_03",    (0, 0, 134),      (0, 0, 150),      "spine_02", True),
    ("neck_01",     (0, 0, 150),      (0, 0, 158),      "spine_03", True),
    ("head",        (0, 0, 158),      (0, 0, 180),      "neck_01", True),
]

for side, sx in (("l", 1), ("r", -1)):
    def m(pt, sx=sx):
        return (pt[0] * sx, pt[1], pt[2])
    SKELETON += [
        ("clavicle_" + side,  m((0, 0, 146)),     m((9, 0, 149)),      "spine_03", False),
        ("upperarm_" + side,  m((9, 0, 149)),     m((26, 0, 126.5)),   "clavicle_" + side, True),
        ("lowerarm_" + side,  m((26, 0, 126.5)),  m((43, 0, 104)),     "upperarm_" + side, True),
        ("hand_" + side,      m((43, 0, 104)),    m((51.5, 0, 90)),    "lowerarm_" + side, True),
        ("thigh_" + side,     m((9, 0, 94)),      m((10, 0, 52)),      "pelvis", False),
        ("calf_" + side,      m((10, 0, 52)),     m((10, 0, 11)),      "thigh_" + side, True),
        ("foot_" + side,      m((10, 0, 11)),     m((10, -15, 3)),     "calf_" + side, True),
        ("ball_" + side,      m((10, -15, 3)),    m((10, -21, 2)),     "foot_" + side, True),
    ]

BONE = {name: (Vector(head), Vector(tail)) for name, head, tail, _p, _c in SKELETON}


def P(name):
    return BONE[name][0]


def Q(name):
    return BONE[name][1]


def mid(name, t=0.5):
    return P(name).lerp(Q(name), t)


# --------------------------------------------------------------------------- body

def build_body(matkey="mannequin", height_scale=1.0):
    sphere((0, 0, 169), (8.6, 9.4, 11.2), "head", matkey, segments=28, rings=18)
    ellipsoid((0, 0, 149), (0, 0, 159), 4.3, 4.3, "neck_01", matkey)
    sphere((0, 0, 141), (16.5, 9.8, 14.8), "spine_03", matkey)
    sphere((0, 0, 123), (13.6, 8.6, 12.8), "spine_02", matkey)
    sphere((0, 0, 108.5), (13.2, 8.8, 9.6), "spine_01", matkey)
    sphere((0, 0, 98), (14.6, 9.4, 9.8), "pelvis", matkey)
    ring((0, 0, 98), 9.4, 3.4, "pelvis", matkey, rot=(math.radians(90), 0, 0))
    for side in ("l", "r"):
        arm = "upperarm_" + side
        fore = "lowerarm_" + side
        hand = "hand_" + side
        thigh = "thigh_" + side
        calf = "calf_" + side
        foot = "foot_" + side
        sphere(P(arm) + Vector((0, 0, 0.5)), (6.4, 6.4, 6.0), arm, matkey)
        ellipsoid(P(arm), Q(arm), 5.3, 5.3, arm, matkey)
        sphere(Q(arm), (5.2, 5.2, 5.2), fore, matkey)
        ellipsoid(P(fore), Q(fore), 4.7, 4.7, fore, matkey)
        sphere(Q(fore), (4.2, 4.2, 4.2), hand, matkey)
        hd = (Q(hand) - P(hand)).normalized()
        ellipsoid(P(hand) + hd * 1.0, Q(hand), 4.0, 5.6, hand, matkey)
        sphere(P(thigh) + Vector((0, 0, -1)), (7.4, 7.4, 7.0), thigh, matkey)
        ellipsoid(P(thigh), Q(thigh), 7.1, 7.1, thigh, matkey)
        sphere(Q(thigh), (6.2, 6.2, 6.2), calf, matkey)
        ellipsoid(P(calf), Q(calf), 5.8, 5.8, calf, matkey)
        sphere(Q(calf), (4.4, 4.4, 4.4), foot, matkey)
        box((P(foot).x, P(foot).y - 6.5, 4.4), (9.6, 24.0, 8.2), foot, matkey)


# --------------------------------------------------------------------------- clothing / props

def build_loan_shark():
    build_body()
    # pressed shirt
    sphere((0, 0, 140), (17.6, 10.8, 15.4), "spine_03", "shirt_white")
    sphere((0, 0, 122), (14.7, 9.6, 13.4), "spine_02", "shirt_white")
    sphere((0, 0, 107.5), (14.0, 9.4, 10.2), "spine_01", "shirt_white")
    # collar
    box((4.2, -4.2, 151.0), (7.0, 2.0, 8.0), "spine_03", "shirt_white", rot=(0, 0.42, 0.18))
    box((-4.2, -4.2, 151.0), (7.0, 2.0, 8.0), "spine_03", "shirt_white", rot=(0, -0.42, -0.18))
    # loosened tie
    box((0, -9.6, 149.5), (4.6, 2.4, 4.6), "spine_03", "tie_dark", rot=(0, 0, 0.10))
    box((0.6, -10.2, 137.0), (5.2, 1.5, 20.0), "spine_02", "tie_dark", rot=(0, 0.07, 0.06))
    # trousers
    for side, sx in (("l", 1), ("r", -1)):
        ellipsoid(P("thigh_" + side), Q("thigh_" + side), 8.2, 8.2, "thigh_" + side, "trouser_dark")
        ellipsoid(P("calf_" + side), Q("calf_" + side), 6.7, 6.7, "calf_" + side, "trouser_dark")
        box((P("foot_" + side).x, P("foot_" + side).y - 7.0, 4.6), (11.0, 26.0, 8.8),
            "foot_" + side, "shoe_dark")
    # belt
    disc((0, 0, 101.5), 15.4, 4.2, "pelvis", "tie_dark")
    box((0, -9.4, 101.5), (5.4, 2.0, 4.6), "pelvis", "gold")
    # gold watch (left wrist) + ring
    ellipsoid(P("lowerarm_l").lerp(Q("lowerarm_l"), 0.86), Q("lowerarm_l"), 5.5, 5.5, "hand_l", "gold")
    ring(mid("hand_l", 0.45), 3.0, 0.9, "hand_l", "gold",
         rot=(0, math.radians(72), 0))
    # ledger held in the left hand
    box((47.5, -5.0, 97.5), (15.0, 21.0, 3.2), "hand_l", "ledger_cover", rot=(0, 0.12, -0.25))
    box((47.5, -5.0, 99.4), (13.4, 19.0, 1.4), "hand_l", "paper", rot=(0, 0.12, -0.25))


def build_market_dealer():
    build_body()
    # oversized hoodie
    sphere((0, 0, 140), (18.8, 12.4, 16.6), "spine_03", "hoodie_dark")
    sphere((0, 0, 122), (16.2, 11.4, 14.2), "spine_02", "hoodie_dark")
    sphere((0, 0, 107.5), (15.6, 10.8, 10.6), "spine_01", "hoodie_hem")
    # hood bunched behind the neck
    sphere((0, 6.0, 156.5), (12.2, 10.5, 9.6), "neck_01", "hoodie_dark")
    ring((0, 3.5, 161.5), 9.4, 2.2, "neck_01", "hoodie_hem", rot=(math.radians(74), 0, 0))
    # loose drawstrings
    rod((3.0, -10.6, 150.0), (3.6, -11.4, 138.0), 0.7, "spine_03", "hoodie_hem")
    rod((-3.0, -10.6, 150.0), (-3.4, -11.2, 136.5), 0.7, "spine_03", "hoodie_hem")
    # pouch pocket
    box((0, -11.8, 115.5), (25.0, 3.0, 12.0), "spine_02", "hoodie_hem")
    # sleeves (baggy) + cuffs
    for side in ("l", "r"):
        ellipsoid(P("upperarm_" + side), Q("upperarm_" + side), 7.4, 7.4, "upperarm_" + side, "hoodie_dark")
        ellipsoid(P("lowerarm_" + side), Q("lowerarm_" + side), 6.8, 6.8, "lowerarm_" + side, "hoodie_dark")
        ring(Q("lowerarm_" + side), 6.2, 1.6, "hand_" + side, "hoodie_hem",
             rot=(math.radians(90), 0, 0))
    # crumpled cap, pulled low
    sphere((0, -0.4, 176.0), (10.6, 10.8, 6.4), "head", "cap_dark")
    box((0, -11.4, 172.6), (18.0, 9.6, 1.6), "head", "cap_dark", rot=(math.radians(-9), 0, 0))
    # jeans + shoes
    for side in ("l", "r"):
        ellipsoid(P("thigh_" + side), Q("thigh_" + side), 8.4, 8.4, "thigh_" + side, "pants_grey")
        ellipsoid(P("calf_" + side), Q("calf_" + side), 6.9, 6.9, "calf_" + side, "pants_grey")
        box((P("foot_" + side).x, P("foot_" + side).y - 6.8, 4.4), (10.6, 25.0, 8.4),
            "foot_" + side, "shoe_dark")


def build_clinic():
    build_body("mannequin_clinic")
    # lab coat: chest + abdomen + hanging skirt panels
    sphere((0, 0, 140), (18.6, 11.8, 16.0), "spine_03", "labcoat")
    sphere((0, 0, 122), (15.6, 10.6, 13.6), "spine_02", "labcoat")
    box((-7.6, 0, 95.0), (14.0, 19.0, 27.0), "pelvis", "labcoat", rot=(0, -0.06, 0))
    box((7.6, 0, 95.0), (14.0, 19.0, 27.0), "pelvis", "labcoat", rot=(0, 0.06, 0))
    box((0, 8.6, 95.0), (26.0, 3.0, 27.0), "pelvis", "labcoat")
    # collar
    box((4.0, -4.4, 151.5), (7.0, 2.0, 7.4), "spine_03", "labcoat", rot=(0, 0.40, 0))
    box((-4.0, -4.4, 151.5), (7.0, 2.0, 7.4), "spine_03", "labcoat", rot=(0, -0.40, 0))
    # stained apron
    box((0, -10.6, 124.0), (27.0, 2.4, 40.0), "spine_02", "apron", rot=(0.04, 0, 0))
    box((0, -9.0, 144.5), (9.0, 1.4, 6.0), "spine_02", "apron")
    for sx, sz, sh in ((-6.0, 118.0, 6.0), (4.5, 131.0, 4.4), (8.0, 110.0, 5.2)):
        box((sx, -12.0, sz), (sh, 0.6, sh * 0.9), "spine_01" if sz < 121 else "spine_02",
            "stain", rot=(0, 0, 0.4))
    # coat sleeves to the elbow, exposed jointed forearms
    for side in ("l", "r"):
        ellipsoid(P("upperarm_" + side), Q("upperarm_" + side), 7.0, 7.0, "upperarm_" + side, "labcoat")
        ring(Q("upperarm_" + side), 5.6, 1.4, "lowerarm_" + side, "labcoat",
             rot=(math.radians(90), 0, 0))
        box((P("foot_" + side).x, P("foot_" + side).y - 6.6, 4.4), (10.4, 24.0, 8.2),
            "foot_" + side, "apron")
    # metal clipboard in the left hand
    box((47.0, -5.2, 97.0), (15.4, 2.0, 21.0), "hand_l", "metal", rot=(0, 0.10, -0.22))
    box((47.0, -6.4, 97.5), (13.0, 0.8, 17.5), "hand_l", "paper", rot=(0, 0.10, -0.22))


def build_gun_dealer():
    build_body()
    # heavy padded surplus jacket
    sphere((0, 0, 140), (20.8, 13.6, 17.4), "spine_03", "jacket_olive")
    sphere((0, 0, 122), (17.8, 12.6, 14.8), "spine_02", "jacket_olive")
    sphere((0, 0, 107.0), (17.0, 12.0, 11.0), "spine_01", "jacket_olive")
    box((0, -2.0, 152.0), (11.0, 15.0, 6.0), "spine_03", "jacket_olive")
    # bulky shoulder pads and padded sleeves
    for side, sx in (("l", 1), ("r", -1)):
        sphere(P("upperarm_" + side), (9.2, 9.2, 8.4), "upperarm_" + side, "jacket_olive")
        ellipsoid(P("upperarm_" + side), Q("upperarm_" + side), 8.6, 8.6, "upperarm_" + side, "jacket_olive")
        ellipsoid(P("lowerarm_" + side), Q("lowerarm_" + side), 7.6, 7.6, "lowerarm_" + side, "jacket_olive")
        for t in (0.35, 0.62, 0.88):
            ring(P("lowerarm_" + side).lerp(Q("lowerarm_" + side), t), 6.8, 1.5,
                 "lowerarm_" + side, "jacket_olive", rot=(math.radians(90), 0, 0))
        # fingerless gloves: dark cuff, bare mannequin fingers
        sphere(P("hand_" + side).lerp(Q("hand_" + side), 0.35), (5.0, 6.6, 5.6), "hand_" + side, "glove_dark")
        hd = (Q("hand_" + side) - P("hand_" + side)).normalized()
        for fx in (-2.6, -0.9, 0.9, 2.6):
            off = Vector((0, fx, 0)) - hd * 1.0
            rod(Q("hand_" + side) + off, Q("hand_" + side) + off + hd * 6.4, 1.15,
                "hand_" + side, "mannequin")
    # belt + pouches
    disc((0, 0, 101.0), 15.8, 4.4, "pelvis", "boot_dark")
    for px in (-8.0, 0.0, 8.0):
        box((px, -10.0, 99.0), (6.4, 3.4, 6.0), "pelvis", "glove_dark")
    # trousers + heavy boots
    for side in ("l", "r"):
        ellipsoid(P("thigh_" + side), Q("thigh_" + side), 8.8, 8.8, "thigh_" + side, "pants_grey")
        ellipsoid(P("calf_" + side), Q("calf_" + side), 7.4, 7.4, "calf_" + side, "pants_grey")
        box((P("foot_" + side).x, P("foot_" + side).y - 7.4, 7.0), (12.2, 28.0, 13.4),
            "foot_" + side, "boot_dark")
        box((P("foot_" + side).x, P("foot_" + side).y - 8.0, 1.2), (13.0, 30.0, 3.0),
            "foot_" + side, "glove_dark")


# --------------------------------------------------------------------------- first-person hands

HANDS_SKELETON = [
    ("root",       (0, 0, 0),          (0, -10, 0),        None,       False),
    ("lowerarm_l", (13, 8, -46),       (14, -28, -19),     "root",     False),
    ("hand_l",     (14, -28, -19),     (17, -50, -14),     "lowerarm_l", True),
    ("lowerarm_r", (-13, 8, -46),      (-14, -28, -19),    "root",     False),
    ("hand_r",     (-14, -28, -19),    (-17, -50, -14),    "lowerarm_r", True),
]


def build_player_hands():
    for side, sx in (("l", 1), ("r", -1)):
        arm = "lowerarm_" + side
        hand = "hand_" + side
        a0, a1 = Vector(P(arm)), Vector(Q(arm))
        h0, h1 = Vector(P(hand)), Vector(Q(hand))
        # heavy grey-brown coat sleeve, flattened toward the screen edge
        ellipsoid(a0, a1, 8.2 * 1.0, 7.0, arm, "coat_brown")
        ring(a1 - (a1 - a0).normalized() * 2.0, 6.8, 1.8, hand, "cuff_frayed",
             rot=(math.radians(90), 0, 0))
        # frayed cuff shreds
        for k in range(4):
            ang = k * 1.6
            p = a1 + Vector((math.cos(ang) * 5.0 * sx, math.sin(ang) * 3.0, 1.2))
            rod(p, p + Vector((0, -2.4, -2.0)), 0.9, hand, "cuff_frayed")
        # weathered forearm and hand
        ellipsoid(a1, h0, 5.6, 4.6, hand, "skin")
        hd = (h1 - h0).normalized()
        ellipsoid(h0 + hd * 1.0, h1, 5.0, 3.4, hand, "skin")
        for fx in (-2.4, -0.8, 0.8, 2.4):
            base = h1 + Vector((fx, -1.0, 0.2))
            rod(base, base + hd * 7.0 + Vector((0, 0, -0.6)), 1.15, hand, "skin")
        rod(h1 + Vector((-5.2 * sx, -1.0, 0.0)), h1 + Vector((-6.4 * sx, -6.0, 0.4)),
            1.4, hand, "skin")
    # cheap scratched digital watch on the left wrist
    wrist = Vector(P("hand_l")).lerp(Vector(Q("hand_l")), 0.12)
    axis = (Vector(Q("hand_l")) - Vector(P("hand_l"))).normalized()
    q = axis.to_track_quat("Z", "Y").to_euler()
    disc(wrist, 5.4, 2.6, "hand_l", "glove_dark", rot=q)
    disc(wrist + axis * 1.6, 3.4, 0.8, "hand_l", "watch_face", rot=q)
    # crumpled roll of banknotes in the right hand
    roll = Vector(Q("hand_r")) + Vector((0, -3.0, 3.4))
    disc(roll, 3.0, 11.0, "hand_r", "banknote", rot=(0, math.radians(90), 0))
    ring(roll, 3.1, 0.7, "hand_r", "tie_dark", rot=(0, math.radians(90), 0))


# --------------------------------------------------------------------------- assembly

def make_armature(name, bones):
    data = bpy.data.armatures.new(name + "_Skeleton")
    arm = bpy.data.objects.new(name + "_Skeleton", data)
    bpy.context.scene.collection.objects.link(arm)
    bpy.context.view_layer.objects.active = arm
    arm.select_set(True)
    bpy.ops.object.mode_set(mode="EDIT")
    created = {}
    for bname, head, tail, _parent, _conn in bones:
        eb = data.edit_bones.new(bname)
        eb.head = Vector(head)
        eb.tail = Vector(tail)
        eb.roll = 0.0
        created[bname] = eb
    for bname, _h, _t, parent, conn in bones:
        if parent:
            created[bname].parent = created[parent]
            created[bname].use_connect = bool(conn)
    for bname, head, tail, _p, _c in bones:
        created[bname].head = Vector(head)
        created[bname].tail = Vector(tail)
    bpy.ops.object.mode_set(mode="OBJECT")
    return arm


def finish_character(name, bones, build_fn):
    PARTS.clear()
    build_fn()

    # rigid skin weights: one vertex group per part, weight 1.0
    for obj, bone in PARTS:
        vg = obj.vertex_groups.new(name=bone)
        vg.add(range(len(obj.data.vertices)), 1.0, "REPLACE")

    meshes = [o for o, _b in PARTS]
    for o in bpy.context.selected_objects:
        o.select_set(False)
    for o in meshes:
        o.select_set(True)
    bpy.context.view_layer.objects.active = meshes[0]
    bpy.ops.object.join()
    mesh = bpy.context.object
    mesh.name = name
    mesh.data.name = name + "_Mesh"
    # Join keeps the first part's object origin/scale (e.g. the head at z=169).
    # Bake everything into the vertices so the mesh is a plain object at the
    # origin, matching the armature and making the export scale predictable.
    bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)

    arm = make_armature(name, bones)
    mesh.parent = arm
    mesh.matrix_parent_inverse = arm.matrix_world.inverted()
    mod = mesh.modifiers.new("Armature", "ARMATURE")
    mod.object = arm

    return mesh, arm


def scale_geometry(mesh, arm, f):
    """Scale mesh vertices and armature bones in place (no object transforms)."""
    for v in mesh.data.vertices:
        v.co *= f
    mesh.data.update()
    bpy.context.view_layer.objects.active = arm
    bpy.ops.object.mode_set(mode="EDIT")
    for eb in arm.data.edit_bones:
        eb.head = eb.head * f
        eb.tail = eb.tail * f
    bpy.ops.object.mode_set(mode="OBJECT")


def export(name, mesh, arm):
    for o in bpy.context.selected_objects:
        o.select_set(False)
    mesh.select_set(True)
    arm.select_set(True)
    bpy.context.view_layer.objects.active = arm

    # Blender scene is in cm (1 BU == 1 cm); glTF is metres and Unreal converts
    # metres to cm (x100) on import. So scale the geometry to metres (x0.01)
    # for the export, then put it back so the previews stay life-size.
    scale_geometry(mesh, arm, 0.01)
    glb = os.path.join(OUT_DIR, name + ".glb")
    bpy.ops.export_scene.gltf(filepath=glb, export_format="GLB", use_selection=True,
                              export_yup=True, export_apply=False, export_animations=False)
    scale_geometry(mesh, arm, 100.0)
    return glb, None


# --------------------------------------------------------------------------- previews

def setup_preview_scene():
    scene.render.engine = "BLENDER_WORKBENCH"
    shading = scene.display.shading
    shading.light = "STUDIO"
    shading.studio_light = "Default"
    shading.color_type = "MATERIAL"
    shading.show_shadows = True
    shading.shadow_intensity = 0.35
    shading.show_cavity = True
    shading.cavity_type = "BOTH"
    shading.curvature_ridge_factor = 1.2
    shading.curvature_valley_factor = 1.0
    shading.background_type = "VIEWPORT"
    shading.background_color = (0.06, 0.06, 0.055)
    scene.display.render_aa = "16"
    scene.render.film_transparent = False
    scene.render.image_settings.color_mode = "RGB"

    cam_data = bpy.data.cameras.new("PreviewCam")
    cam_data.type = "ORTHO"
    cam_data.clip_start = 1.0
    cam_data.clip_end = 5000.0
    cam = bpy.data.objects.new("PreviewCam", cam_data)
    scene.collection.objects.link(cam)
    scene.camera = cam
    return cam


def render(cam, center, azim_deg, ortho_scale, path, res=(640, 900)):
    a = math.radians(azim_deg)
    dist = 900.0
    loc = Vector((center[0] + math.cos(a) * dist, center[1] + math.sin(a) * dist, center[2]))
    cam.data.ortho_scale = ortho_scale
    cam.location = loc
    cam.rotation_euler = (Vector(center) - loc).to_track_quat("-Z", "Y").to_euler()
    scene.render.resolution_x, scene.render.resolution_y = res
    scene.render.resolution_percentage = 100
    scene.render.image_settings.file_format = "PNG"
    scene.render.filepath = path
    bpy.ops.render.render(write_still=True)
    log("preview: " + path)


# --------------------------------------------------------------------------- main

CHARACTERS = [
    ("SK_LoanShark", build_loan_shark, SKELETON),
    ("SK_MarketDealer", build_market_dealer, SKELETON),
    ("SK_Clinic", build_clinic, SKELETON),
    ("SK_GunDealer", build_gun_dealer, SKELETON),
    ("SK_PlayerHands", build_player_hands, HANDS_SKELETON),
]

report = {"characters": [], "errors": []}
built = []

log("=== build start, blender " + bpy.app.version_string + " ===")
for idx, (name, fn, bones) in enumerate(CHARACTERS):
    try:
        log("building " + name)
        mesh, arm = finish_character(name, bones, fn)
        log("  assembled: %d verts, %d groups" % (len(mesh.data.vertices), len(mesh.vertex_groups)))
        glb, _fbx = export(name, mesh, arm)
        log("  exported: " + os.path.basename(glb))
        xoff = (idx - (len(CHARACTERS) - 1) / 2.0) * 130.0
        bb = [mesh.matrix_world @ Vector(c) for c in mesh.bound_box]
        dims = [max(v[i] for v in bb) - min(v[i] for v in bb) for i in range(3)]
        report["characters"].append({
            "name": name,
            "verts": len(mesh.data.vertices),
            "tris": sum(len(p.vertices) - 2 for p in mesh.data.polygons),
            "bones": len(arm.data.bones),
            "groups": len(mesh.vertex_groups),
            "materials": len(mesh.data.materials),
            "dims_cm": [round(d, 1) for d in dims],
            "glb_kb": round(os.path.getsize(glb) / 1024, 1),
        })
        built.append((name, mesh, arm, xoff))
        log("  ok: %s" % name)
    except Exception as exc:
        report["errors"].append(f"{name}: {exc}")
        log("  FAILED %s: %s" % (name, exc))

# previews
try:
    log("previews...")
    cam = setup_preview_scene()
    everyone = [(m, a) for _n, m, a, _x in built]
    for idx2, (name, mesh, arm, xoff) in enumerate(built):
        for j, (m2, a2) in enumerate(everyone):
            m2.hide_render = (j != idx2)
            a2.hide_render = (j != idx2)
        ortho = 195.0 if name == "SK_PlayerHands" else 215.0
        center = (0.0, 0.0, 60.0 if name == "SK_PlayerHands" else 92.0)
        for view, azim in (("front", -90), ("34", -52), ("side", 0)):
            render(cam, center, azim, ortho,
                   os.path.join(PREV_DIR, "%s_%s.png" % (name, view)))
    for m2, a2 in everyone:
        m2.hide_render = False
        a2.hide_render = False
    report["previews"] = sorted(os.listdir(PREV_DIR))
except Exception as exc:
    report["errors"].append("preview: " + str(exc))

# arrange the saved .blend as a lineup for easy inspection
for _name, _mesh, _arm, _x in built:
    _arm.location.x = _x

try:
    bpy.ops.wm.save_as_mainfile(filepath=BLEND_PATH)
    report["blend"] = BLEND_PATH
    log("saved blend: " + BLEND_PATH)
except Exception as exc:
    report["errors"].append("save: " + str(exc))

log("DWCHAR_REPORT " + json.dumps(report))
log("=== build end ===")
