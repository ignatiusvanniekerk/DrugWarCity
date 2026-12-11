"""
Drug Wars: City Walk - procedural landmark buildings (Blender 5.x, headless).

Builds the five facades from the "LOCATION BUILDINGS" concept sheet:
  BK_Bank      - brutalist neoclassical bank, brass sign, barred windows
  MK_Market    - brick tenement behind canvas stalls, bulbs, neon
  CL_Clinic    - basement clinic, rusted door, green cross, steam pipe
  GD_GunDealer - fortified concrete + corrugated steel, cages, razor wire
  PW_Pawn      - corner tenement, fire escape, boarded windows, PAWN neon

Each is one static mesh, origin at the ground centre, front facing -Y,
built in centimetres and exported to metres (Unreal turns metres into cm).

Run:
  blender.exe --background --factory-startup --python blender_build_buildings.py
"""

import bpy
import math
import os
import json
from mathutils import Vector, Euler

OUT_DIR = r"F:\DrugWars\DrugWarsCity\Content\Buildings"
PREV_DIR = os.path.join(OUT_DIR, "Previews")
LOG_PATH = os.path.join(OUT_DIR, "build.log")

os.makedirs(OUT_DIR, exist_ok=True)
os.makedirs(PREV_DIR, exist_ok=True)
os.makedirs(os.path.join(OUT_DIR, "Source"), exist_ok=True)

_logfile = open(LOG_PATH, "w", encoding="utf-8")


def log(msg):
    _logfile.write(str(msg) + "\n")
    _logfile.flush()
    print(msg, flush=True)


# --------------------------------------------------------------------- scene reset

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
scene.unit_settings.scale_length = 0.01
scene.unit_settings.length_unit = "CENTIMETERS"

MATS = {}


def srgb(hexstr):
    h = hexstr.lstrip("#")
    out = []
    for i in (0, 2, 4):
        c = int(h[i:i + 2], 16) / 255.0
        out.append(c / 12.92 if c <= 0.04045 else ((c + 0.055) / 1.055) ** 2.4)
    return (out[0], out[1], out[2], 1.0)


def mat(hexcolor, rough=0.85, metal=0.0, emit=None, emit_strength=6.0):
    key = (hexcolor, round(rough, 2), round(metal, 2), emit, emit_strength)
    if key in MATS:
        return MATS[key]
    m = bpy.data.materials.new("M_%s_%02d" % (hexcolor.lstrip("#"), len(MATS)))
    m.use_nodes = True
    bsdf = next(n for n in m.node_tree.nodes if n.type == "BSDF_PRINCIPLED")
    col = srgb(hexcolor)
    bsdf.inputs["Base Color"].default_value = col
    bsdf.inputs["Roughness"].default_value = rough
    bsdf.inputs["Metallic"].default_value = metal
    if emit:
        for name in ("Emission Color", "Emission"):
            if name in bsdf.inputs:
                bsdf.inputs[name].default_value = srgb(emit)
                break
        if "Emission Strength" in bsdf.inputs:
            bsdf.inputs["Emission Strength"].default_value = emit_strength
    # viewport / Workbench preview colour
    m.diffuse_color = srgb(emit or hexcolor)
    m.metallic = metal
    m.roughness = rough
    MATS[key] = m
    return m


# --------------------------------------------------------------------- geometry

PARTS = []


def box(center, size, m, rot=(0, 0, 0)):
    bpy.ops.mesh.primitive_cube_add(size=1.0, location=center, rotation=rot)
    o = bpy.context.object
    o.scale = size
    o.data.materials.append(m)
    PARTS.append(o)
    return o


def cyl(center, radius, depth, m, rot=(0, 0, 0), verts=16, smooth=True):
    bpy.ops.mesh.primitive_cylinder_add(vertices=verts, radius=radius, depth=depth,
                                        location=center, rotation=rot)
    o = bpy.context.object
    o.data.materials.append(m)
    if not smooth:
        for p in o.data.polygons:
            p.use_smooth = False
    PARTS.append(o)
    return o


def sphere(center, radius, m, segments=12, rings=8):
    bpy.ops.mesh.primitive_uv_sphere_add(segments=segments, ring_count=rings,
                                         radius=radius, location=center)
    o = bpy.context.object
    o.data.materials.append(m)
    PARTS.append(o)
    return o


def text3d(body, size, m, loc, rot=(math.pi / 2, 0, 0), extrude=1.5):
    """Extruded text. Default rotation makes it read from -Y (the facade side)."""
    cu = bpy.data.curves.new(type="FONT", name="txt")
    cu.body = body
    cu.size = size
    cu.extrude = extrude
    cu.align_x = "CENTER"
    cu.align_y = "CENTER"
    ob = bpy.data.objects.new("txt", cu)
    scene.collection.objects.link(ob)
    ob.location = loc
    ob.rotation_euler = Euler(rot)
    bpy.context.view_layer.objects.active = ob
    ob.select_set(True)
    bpy.ops.object.convert(target="MESH")
    ob = bpy.context.object
    ob.data.materials.append(m)
    PARTS.append(ob)
    return ob


def bars(axis, start, step, count, width, height, depth, center, m):
    """Row of vertical/horizontal bars for grates, cages, railings."""
    for i in range(count):
        if axis == "x":
            c = (start + i * step, center[1], center[2] + height * 0.5)
            box(c, (width, depth, height), m)
        else:
            c = (center[0], start + i * step, center[2] + height * 0.5)
            box(c, (width, depth, height), m)


def railings(center, length, height, m, along="x"):
    """Simple railing: top rail + posts."""
    x, y, z = center
    if along == "x":
        box((x, y, z + height), (length, 4, 4), m)
        for i in range(4):
            box((x - length / 2 + i * (length / 3), y, z + height / 2), (5, 4, height), m)
    else:
        box((x, y, z + height), (4, length, 4), m)
        for i in range(4):
            box((x, y - length / 2 + i * (length / 3), z + height / 2), (4, 5, height), m)


def window(center, w, h, glass, frame, bars_m=None, bar_count=3):
    x, y, z = center
    box((x, y, z), (w, 10, h), glass)
    box((x, y - 6, z + h / 2), (w + 24, 12, 16), frame)
    box((x, y - 6, z - h / 2), (w + 24, 12, 16), frame)
    box((x - w / 2, y - 6, z), (16, 12, h), frame)
    box((x + w / 2, y - 6, z), (16, 12, h), frame)
    if bars_m:
        for i in range(bar_count):
            bx = x - w / 2 + (i + 1) * w / (bar_count + 1)
            box((bx, y - 14, z), (7, 7, h), bars_m)


def wire_run(p0, p1, sag, radius, m, segments=10):
    """Sagging cable between two points."""
    a, b = Vector(p0), Vector(p1)
    prev = a
    for i in range(1, segments + 1):
        t = i / segments
        p = a.lerp(b, t)
        p.z -= sag * (4 * t * (1 - t))
        d = p - prev
        if d.length > 0.1:
            bpy.ops.mesh.primitive_cylinder_add(vertices=6, radius=radius, depth=d.length,
                                                location=(p + prev) / 2)
            o = bpy.context.object
            o.rotation_mode = "QUATERNION"
            o.rotation_quaternion = d.normalized().to_track_quat("Z", "Y")
            o.data.materials.append(m)
            PARTS.append(o)
        prev = p


def finish(name):
    for o in bpy.context.selected_objects:
        o.select_set(False)
    for o in PARTS:
        o.select_set(True)
    bpy.context.view_layer.objects.active = PARTS[0]
    bpy.ops.object.join()
    ob = bpy.context.object
    ob.name = name
    ob.data.name = name + "_Mesh"
    bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
    # put the origin at the ground centre so the actor sits on the pavement
    ground = min(v.co.z for v in ob.data.vertices)
    for v in ob.data.vertices:
        v.co.z -= ground
        v.co *= 0.01           # cm -> m; Unreal reads metres back as cm

    ob.data.update()
    PARTS.clear()

    bpy.ops.export_scene.gltf(filepath=os.path.join(OUT_DIR, name + ".glb"),
                              export_format="GLB", use_selection=True,
                              export_yup=True, export_apply=True, export_animations=False)
    log("exported " + name + ".glb  (" + str(len(ob.data.polygons)) + " faces)")
    # put it back at cm size for the previews
    for v in ob.data.vertices:
        v.co *= 100.0
    ob.data.update()
    return ob


# --------------------------------------------------------------------- palette

CONCRETE = mat("#6B675B")
CONCRETE_DARK = mat("#4E4B42")
CONCRETE_DIRT = mat("#57534A")
GLASS = mat("#16181A", rough=0.25)
FRAME = mat("#2A2A26")
BRASS = mat("#8E6F39", rough=0.4, metal=1.0)
RUST = mat("#6B3B28", rough=0.9)
STEEL = mat("#5A5E60", rough=0.55, metal=0.8)
STEEL_DARK = mat("#33363A", rough=0.6, metal=0.7)
NEON_WARM = mat("#FFD9A0", emit="#FFCf8a", emit_strength=9.0)
NEON_GREEN = mat("#A8FFC8", emit="#7CFFB0", emit_strength=10.0)
NEON_ORANGE = mat("#FFB066", emit="#FF7A18", emit_strength=10.0)
NEON_YELLOW = mat("#FFE08A", emit="#FFC21A", emit_strength=9.0)
NEON_AMBER = mat("#FFD27A", emit="#FFA000", emit_strength=8.0)
BRICK = mat("#6E4B3A")
BRICK_DARK = mat("#54382C")
BRICK_LIGHT = mat("#7C5744")
BOARD = mat("#5B4A33")
CANVAS = mat("#7C7059")
CANVAS_DARK = mat("#5F5545")
CRATE = mat("#5A4B35")
WOOD = mat("#6A563B")


def build_bank():
    W, D, H = 2200, 1400, 1600
    box((0, 0, H / 2), (W, D, H), CONCRETE)
    box((0, 0, 90), (W + 140, D + 140, 180), CONCRETE_DARK)      # plinth
    box((0, 0, H - 40), (W + 100, D + 100, 80), CONCRETE_DIRT)   # cornice

    # colonnade
    for x in (-780, -260, 260, 780):
        cyl((x, -D / 2 + 90, 400), 58, 800, CONCRETE_DIRT, verts=20)
        box((x, -D / 2 + 90, 810), (170, 170, 40), CONCRETE)
    box((0, -D / 2 + 90, 900), (W + 120, 260, 150), CONCRETE_DIRT)

    # upper windows with security bars
    for i in range(5):
        x = -760 + i * 380
        window((x, -D / 2, 1240), 230, 300, GLASS, FRAME, STEEL_DARK, 3)

    # entrance
    box((0, -D / 2 + 20, 250), (760, 60, 460), GLASS)
    box((0, -D / 2 - 40, 250), (760, 20, 460), CONCRETE_DARK)
    for i in range(7):
        x = -330 + i * 110
        box((x, -D / 2 - 52, 250), (14, 14, 440), STEEL_DARK)
    for z in (140, 360):
        box((0, -D / 2 - 52, z), (740, 14, 14), STEEL_DARK)

    # brass plaque
    box((0, -D / 2 - 20, 1010), (1320, 34, 190), BRASS)
    text3d("CREDIT & LOANS", 120, CONCRETE_DARK, (0, -D / 2 - 40, 1002), extrude=2)
    text3d("COMMERCE", 62, CONCRETE_DARK, (0, -D / 2 - 40, 930), extrude=1.5)

    # sconces
    for x in (-960, 960):
        box((x, -D / 2 - 26, 760), (70, 40, 150), NEON_WARM)

    # grime streaks
    for x, z, w, h in ((-900, 600, 90, 700), (-120, 420, 60, 900), (760, 700, 110, 500),
                       (1010, 300, 50, 400)):
        box((x, -D / 2 - 6, z), (w, 8, h), CONCRETE_DARK)

    return finish("BK_Bank")


def build_market():
    W, D, H = 1800, 1200, 2300
    box((0, 200, H / 2), (W, D, H), BRICK)
    box((0, 200, H - 30), (W + 80, D + 80, 60), BRICK_DARK)

    # upstairs windows, some lit
    for row in range(4):
        for col in range(4):
            x = -660 + col * 440
            z = 800 + row * 380
            lit = (row * 4 + col) in (2, 7, 11)
            window((x, 200 - D / 2, z), 240, 260,
                   mat("#F0C070", emit="#F0B050", emit_strength=6.0) if lit else GLASS,
                   FRAME)

    # shopfront + awning
    box((0, 200 - D / 2 + 10, 330), (1500, 40, 420), GLASS)
    box((0, 200 - D / 2 - 210, 470), (1660, 460, 24), CANVAS_DARK, rot=(math.radians(-9), 0, 0))

    # neon sign on the tenement
    box((0, 200 - D / 2 - 30, 620), (1250, 26, 150), FRAME)
    text3d("MARKET / BAZAAR", 108, NEON_AMBER, (0, 200 - D / 2 - 50, 612), extrude=2)

    # three stalls out front
    for sx in (-600, 0, 600):
        for px in (-210, 210):
            for py in (-330, -30):
                cyl((sx + px, py, 130), 13, 260, WOOD, verts=8)
        box((sx, -180, 275), (500, 560, 22), CANVAS, rot=(math.radians(-7), 0, 0))
        box((sx, -180, 105), (440, 420, 26), WOOD)
        for k in range(2):
            box((sx - 120 + k * 240, -230, 150), (120, 120, 70), CRATE)
        # hanging bulb + wire
        cyl((sx, -180, 240), 4, 120, FRAME, verts=6)
        sphere((sx, -180, 172), 26, NEON_WARM)
        if sx == 0:
            box((sx, -200, 60), (340, 300, 90), CRATE)

    # clutter along the wall
    box((-780, -420, 55), (140, 110, 110), CRATE)
    box((-660, -460, 40), (110, 110, 80), CRATE)
    box((700, -450, 60), (150, 120, 120), CANVAS_DARK)

    return finish("MK_Market")


def build_clinic():
    W, D, H = 1600, 1200, 2500
    box((0, 0, H / 2), (W, D, H), BRICK_DARK)
    box((0, 0, 140), (W + 60, D + 60, 280), mat("#3A3A34"))     # basement band
    box((0, 0, H - 40), (W + 80, D + 80, 80), BRICK)

    # rusted industrial door + steps
    box((0, -D / 2 - 20, 170), (520, 60, 340), RUST)
    box((0, -D / 2 - 60, 320), (600, 40, 60), STEEL_DARK)
    box((0, -D / 2 - 120, 30), (700, 240, 60), CONCRETE_DARK)

    # barred basement windows
    for x in (-520, 520):
        box((x, -D / 2 - 10, 430), (300, 30, 170), GLASS)
        for i in range(4):
            box((x - 110 + i * 74, -D / 2 - 26, 430), (10, 10, 180), STEEL_DARK)

    # upstairs windows, a few boarded
    for row in range(4):
        for col in range(4):
            x = -570 + col * 380
            z = 900 + row * 380
            window((x, -D / 2, z), 220, 250, GLASS, FRAME)
            if (row + col) % 5 == 3:
                for k in range(3):
                    box((x, -D / 2 - 12, z - 80 + k * 80), (240, 10, 34), BOARD,
                        rot=(0, 0, math.radians(8 - 8 * k)))

    # green cross on a bracket
    box((700, -D / 2 - 90, 980), (260, 20, 70), NEON_GREEN)
    box((700, -D / 2 - 90, 980), (70, 20, 260), NEON_GREEN)
    box((700, -D / 2 - 40, 980), (40, 120, 26), STEEL_DARK)
    text3d("24HR CLINIC", 74, NEON_GREEN, (700, -D / 2 - 108, 830), extrude=1.6)

    # steam pipe with elbows
    cyl((660, -D / 2 - 46, H / 2), 26, H, RUST, verts=10)
    cyl((560, -D / 2 - 46, 2140), 26, 220, RUST, rot=(0, math.radians(90), 0), verts=10)

    # dumped gurney on the pavement
    gx, gy = 980, -780
    box((gx, gy, 520), (420, 160, 16), STEEL)
    box((gx, gy, 640), (420, 160, 14), STEEL)
    for dx in (-190, 190):
        for dy in (-60, 60):
            cyl((gx + dx, gy + dy, 260), 12, 520, STEEL_DARK, verts=8)
            cyl((gx + dx, gy + dy, 20), 26, 40, FRAME, rot=(0, math.radians(90), 0), verts=10)

    return finish("CL_Clinic")


def build_gun_dealer():
    W, D, H = 1800, 1300, 1500
    box((0, 0, H / 2), (W, D, H), CONCRETE_DIRT)
    box((0, 0, H - 30), (W + 90, D + 90, 60), CONCRETE_DARK)
    box((0, 0, 60), (W + 110, D + 110, 120), CONCRETE_DARK)

    # corrugated steel band
    for i in range(18):
        x = -765 + i * 90
        box((x, -D / 2 - 16, 300), (34, 34, 480), STEEL_DARK)

    # blast shutter
    box((0, -D / 2 - 40, 300), (1320, 40, 440), STEEL)
    for i in range(9):
        box((0, -D / 2 - 62, 110 + i * 48), (1320, 16, 14), STEEL_DARK)

    # caged windows
    for x in (-520, 0, 520):
        box((x, -D / 2, 950), (380, 30, 300), GLASS)
        for i in range(5):
            box((x - 160 + i * 80, -D / 2 - 40, 950), (12, 12, 320), STEEL_DARK)
        for z in (860, 1020):
            box((x, -D / 2 - 40, z), (380, 12, 12), STEEL_DARK)

    # sign
    box((0, -D / 2 - 30, 1240), (1500, 26, 170), FRAME)
    text3d("SURPLUS & DEFENSE", 96, NEON_ORANGE, (0, -D / 2 - 48, 1232), extrude=2)
    text3d("AMMO", 70, NEON_ORANGE, (0, -D / 2 - 48, 1330), extrude=1.6)

    # razow wire along the roof
    for i in range(26):
        x = -820 + i * 66
        box((x, -D / 2 - 30, H + 46), (46, 6, 6), STEEL_DARK,
            rot=(math.radians(35), 0, math.radians(20 if i % 2 else -20)))

    # floodlights
    for x in (-700, 700):
        box((x, -D / 2 - 40, 1420), (120, 60, 90), FRAME)
        box((x, -D / 2 - 74, 1420), (90, 10, 60), NEON_ORANGE)

    # ammo crates
    for i, (cx, cz) in enumerate(((-600, 70), (-430, 70), (-600, 200))):
        box((cx, -D / 2 - 160, cz), (140, 120, 110), mat("#4B4E3B"))

    return finish("GD_GunDealer")


def build_pawn():
    W, D, H = 2000, 1600, 2800
    box((0, 0, H / 2), (W, D, H), BRICK)
    box((0, 0, H - 40), (W + 70, D + 70, 80), BRICK_DARK)
    # corner pilasters
    for x in (-W / 2 + 30, W / 2 - 30):
        box((x, -D / 2 + 30, H / 2), (110, 110, H), BRICK_LIGHT)

    # storefront
    box((0, -D / 2 + 10, 300), (1350, 36, 420), GLASS)
    box((0, -D / 2 - 90, 520), (1500, 220, 22), CANVAS_DARK, rot=(math.radians(-8), 0, 0))
    for i in range(3):
        box((0, -D / 2 - 60, 90 + i * 40), (1370, 10, 8), STEEL_DARK)

    # boarded / dark windows above
    for row in range(4):
        for col in range(4):
            x = -720 + col * 480
            z = 900 + row * 420
            window((x, -D / 2, z), 250, 290, GLASS, FRAME)
            if (row * 3 + col) % 4 != 2:
                for k in range(3):
                    box((x, -D / 2 - 12, z - 90 + k * 90), (280, 10, 40), BOARD,
                        rot=(0, 0, math.radians(10 - 10 * k)))

    # fire escape: platforms, railings, ladders
    for z in (760, 1480, 2200):
        box((0, -D / 2 - 250, z), (1050, 500, 14), STEEL_DARK)
        railings((0, -D / 2 - 480, z), 1040, 110, STEEL_DARK, along="x")
        for x in (-520, 520):
            box((x, -D / 2 - 250, z - 20), (16, 500, 20), STEEL_DARK)
        for i in range(3):
            bx = -420 + i * 420
            for k in range(3):
                box((bx, -D / 2 - 250, z - 260 + k * 90), (14, 500, 12), STEEL_DARK)

    # vertical PAWN sign on the corner
    box((W / 2 - 40, -D / 2 - 60, 1900), (250, 260, 1100), FRAME)
    text3d("PAWN", 118, NEON_YELLOW, (W / 2 - 40, -D / 2 - 200, 2150), extrude=2.2)
    text3d("CASH", 92, NEON_YELLOW, (W / 2 - 40, -D / 2 - 200, 1900), extrude=2)
    text3d("24H", 92, NEON_YELLOW, (W / 2 - 40, -D / 2 - 200, 1720), extrude=2)

    # pipes, crates, wires
    for x in (-880, 880):
        cyl((x, -D / 2 - 46, H / 2), 22, H, RUST, verts=8)
    for i, (cx, cz) in enumerate(((900, 60), (750, 60), (900, 190))):
        box((cx, -D / 2 - 170, cz), (130, 110, 100), CRATE)
    wire_run((-W / 2 - 400, -D / 2 - 300, H + 120), (W / 2 + 700, -D / 2 - 260, H + 40),
             120, 5, FRAME)
    wire_run((-W / 2 - 300, -D / 2 - 420, H - 60), (W / 2 + 500, -D / 2 - 380, H - 140),
             90, 4, FRAME)

    return finish("PW_Pawn")


# --------------------------------------------------------------------- previews

def setup_preview():
    scene.render.engine = "BLENDER_WORKBENCH"
    sh = scene.display.shading
    sh.light = "STUDIO"
    sh.studio_light = "Default"
    sh.color_type = "MATERIAL"
    sh.show_shadows = True
    sh.shadow_intensity = 0.35
    sh.show_cavity = True
    sh.cavity_type = "BOTH"
    sh.background_type = "VIEWPORT"
    sh.background_color = (0.06, 0.06, 0.055)
    scene.display.render_aa = "16"
    scene.render.film_transparent = False
    scene.render.image_settings.color_mode = "RGB"

    cam_data = bpy.data.cameras.new("PreviewCam")
    cam_data.type = "ORTHO"
    cam_data.clip_start = 1.0
    cam_data.clip_end = 20000.0
    cam = bpy.data.objects.new("PreviewCam", cam_data)
    scene.collection.objects.link(cam)
    scene.camera = cam
    return cam


def render(cam, center, azim_deg, ortho, path, res=(900, 700), elev=0.18):
    a = math.radians(azim_deg)
    dist = 9000.0
    loc = Vector((center[0] + math.cos(a) * dist, center[1] + math.sin(a) * dist,
                  center[2] + dist * elev))
    cam.data.ortho_scale = ortho
    cam.location = loc
    cam.rotation_euler = (Vector(center) - loc).to_track_quat("-Z", "Y").to_euler()
    scene.render.resolution_x, scene.render.resolution_y = res
    scene.render.resolution_percentage = 100
    scene.render.image_settings.file_format = "PNG"
    scene.render.filepath = path
    bpy.ops.render.render(write_still=True)
    log("preview " + os.path.basename(path))


BUILDERS = [
    ("BK_Bank", build_bank, 2600),
    ("MK_Market", build_market, 2800),
    ("CL_Clinic", build_clinic, 3000),
    ("GD_GunDealer", build_gun_dealer, 2500),
    ("PW_Pawn", build_pawn, 3400),
]

report = {"buildings": [], "errors": []}
log("=== building start, blender " + bpy.app.version_string + " ===")
built = []

for name, fn, _ortho in BUILDERS:
    try:
        ob = fn()
        built.append((name, ob))
        report["buildings"].append({
            "name": name,
            "verts": len(ob.data.vertices),
            "faces": len(ob.data.polygons),
            "materials": len(ob.data.materials),
            "glb_kb": round(os.path.getsize(os.path.join(OUT_DIR, name + ".glb")) / 1024, 1),
        })
    except Exception as exc:
        report["errors"].append("%s: %s" % (name, exc))
        log("FAILED %s: %s" % (name, exc))

try:
    cam = setup_preview()
    for name, ob in built:
        for view, azim in (("front", -90), ("34", -52), ("side", 0)):
            render(cam, (0, 0, 900), azim, 2600.0, os.path.join(PREV_DIR, "%s_%s.png" % (name, view)))
    # whole-street overview: park them in a row
    for i, (name, ob) in enumerate(built):
        ob.location.x = (i - 2) * 3000.0
    render(cam, (0, 0, 900), -90, 15500.0, os.path.join(PREV_DIR, "_Street.png"),
           res=(2000, 620), elev=0.30)
    for i, (name, ob) in enumerate(built):
        ob.location.x = 0.0
except Exception as exc:
    report["errors"].append("preview: " + str(exc))
    log("FAILED preview: " + str(exc))

try:
    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(OUT_DIR, "Source", "DWBuildings.blend"))
except Exception as exc:
    report["errors"].append("save: " + str(exc))

log("DWBUILD_REPORT " + json.dumps(report))
log("=== building end ===")
