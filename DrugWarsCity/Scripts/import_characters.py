"""
Drug Wars: City Walk - import characters and place NPCs in the map.

Two jobs:
  1. import the Blender-built mannequin GLBs from Content\\Characters
  2. place NPC actors next to the hotspot pillars in L_CityBlock_MVP

Headless:
    UnrealEditor-Cmd.exe DrugWarsCity.uproject -ExecutePythonScript="Scripts\\import_characters.py" ^
        -unattended -nosplash -nullrhi

Environment switches:
    DW_PLACE_NPCS=1   place/refresh the NPC actors (built-in layout)
    DW_RESET=1        delete the previously imported assets first
    DW_SKIP_IMPORT=1  don't import the GLBs (use this after you add your own
                      purchased character meshes and only want to place them)

Custom layouts: create Scripts\\npc_placements.json (see npc_placements.example.json).
When that file exists it replaces the built-in layout, so you can point NPCs at any
skeletal mesh OR character blueprint in the project without editing this script.

Entries may use either:
    "mesh": "/Game/Pack/.../SK_Name"      raw skeletal mesh (T-pose unless it has an anim)
    "blueprint": "/Game/Pack/.../BP_Name" a character/actor blueprint (animated, keeps its components)

Position/orientation: "x","y","z" in cm; either "yaw" directly, or "face_x"/"face_y"
(a world point to look at) plus "forward": "-Y" (placeholder meshes, default) or
"+X" (most UE-blueprint characters). "scale" is optional.

Scripts\\list_character_assets.py prints every skeletal mesh + character blueprint
path in the project, which is the fastest way to find the value to paste here.
"""

import json
import math
import os
import sys

import unreal

SRC_DIR = r"F:\DrugWars\DrugWarsCity\Content\Characters"
DEST_PATH = "/Game/Characters"
MAP_PATH = "/Game/Maps/L_CityBlock_MVP"
SCRIPT_DIR = os.path.dirname(os.path.abspath(__file__))
PLACEMENT_JSON = os.path.join(SCRIPT_DIR, "npc_placements.json")

PLACE = os.environ.get("DW_PLACE_NPCS") == "1" or any("dwplace" in a.lower() for a in sys.argv)
RESET = os.environ.get("DW_RESET") == "1"
SKIP_IMPORT = os.environ.get("DW_SKIP_IMPORT") == "1"

# GLB -> asset name (Blender exported them with these names)
MESHES = ["SK_LoanShark", "SK_MarketDealer", "SK_Clinic", "SK_GunDealer", "SK_PlayerHands"]

# Built-in layout: (mesh, hotspot position, offset, face toward) - all in cm.
PLACEMENTS = [
    ("SK_LoanShark", (-500.0, 0.0, 0.0),    (-180.0, 0.0, 0.0), (0.0, 0.0)),
    ("SK_LoanShark", (500.0, 0.0, 0.0),     (180.0, 0.0, 0.0), (0.0, 0.0)),
    ("SK_MarketDealer", (3400.0, 3400.0, 0.0), (260.0, 260.0, 0.0), (0.0, 0.0)),
    ("SK_MarketDealer", (3400.0, -3400.0, 0.0), (260.0, -260.0, 0.0), (0.0, 0.0)),
    ("SK_MarketDealer", (-3400.0, -3400.0, 0.0), (-260.0, -260.0, 0.0), (0.0, 0.0)),
    ("SK_MarketDealer", (-3400.0, 3400.0, 0.0), (-260.0, 260.0, 0.0), (0.0, 0.0)),
    ("SK_Clinic", (-3900.0, -3900.0, 0.0), (-220.0, -220.0, 0.0), (0.0, 0.0)),
    ("SK_GunDealer", (2900.0, -2900.0, 0.0), (220.0, -220.0, 0.0), (0.0, 0.0)),
]


def import_meshes():
    tasks = []
    for name in MESHES:
        src = os.path.join(SRC_DIR, name + ".glb")
        if not os.path.exists(src):
            unreal.log_error("[DW] missing source file: " + src)
            continue
        task = unreal.AssetImportTask()
        task.set_editor_property("filename", src)
        task.set_editor_property("destination_path", DEST_PATH)
        task.set_editor_property("destination_name", name)
        task.set_editor_property("automated", True)
        task.set_editor_property("replace_existing", True)
        task.set_editor_property("save", True)
        tasks.append(task)

    if not tasks:
        return []

    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
    imported = []
    for task in tasks:
        paths = list(task.get_editor_property("imported_object_paths"))
        unreal.log("[DW] imported %s -> %s" % (os.path.basename(task.get_editor_property("filename")), paths))
        imported.extend(paths)
    return imported


def face_yaw(location, target):
    """Model front is -Y after glTF import, so yaw = atan2(dx, -dy)."""
    dx = target[0] - location[0]
    dy = target[1] - location[1]
    return math.degrees(math.atan2(dx, -dy))


def blueprint_class(path):
    """Load a Blueprint class from '/Game/.../BP_Foo' or '/Game/.../BP_Foo.BP_Foo'."""
    candidate = path if "." in path.split("/")[-1] else path + "." + path.rsplit("/", 1)[-1]
    return unreal.load_class(None, candidate)


def entry_yaw(entry):
    """Explicit yaw wins; otherwise look at face_x/face_y using the given forward axis."""
    if "yaw" in entry:
        return float(entry["yaw"])
    if "face_x" in entry or "face_y" in entry:
        x = float(entry.get("x", 0.0))
        y = float(entry.get("y", 0.0))
        dx = float(entry.get("face_x", x)) - x
        dy = float(entry.get("face_y", y)) - y
        if entry.get("forward", "-Y") == "+X":
            return math.degrees(math.atan2(dy, dx))
        return math.degrees(math.atan2(dx, -dy))
    return 0.0


def built_in_rows():
    rows = []
    for mesh_name, hotspot, offset, target in PLACEMENTS:
        mesh = unreal.load_asset("%s/%s/SkeletalMeshes/%s" % (DEST_PATH, mesh_name, mesh_name))
        if not mesh:
            unreal.log_warning("[DW] no skeletal mesh for " + mesh_name)
            continue
        loc = (hotspot[0] + offset[0], hotspot[1] + offset[1], 0.0)
        yaw = face_yaw((loc[0], loc[1]), (hotspot[0] + target[0], hotspot[1] + target[1]))
        rows.append({"kind": "mesh", "asset": mesh, "name": mesh_name,
                     "loc": loc, "yaw": yaw, "scale": 1.0, "anim": None})
    return rows


def json_rows():
    """Scripts\\npc_placements.json -> list of row dicts."""
    with open(PLACEMENT_JSON, encoding="utf-8") as fh:
        data = json.load(fh)
    rows = []
    for entry in data:
        loc = (float(entry.get("x", 0.0)), float(entry.get("y", 0.0)), float(entry.get("z", 0.0)))
        yaw = entry_yaw(entry)
        scale = float(entry.get("scale", 1.0))

        if entry.get("blueprint"):
            path = entry["blueprint"]
            cls = blueprint_class(path)
            if not cls:
                unreal.log_warning("[DW] npc_placements.json: blueprint not found: " + path)
                continue
            rows.append({"kind": "blueprint", "asset": cls, "name": cls.get_name(),
                         "loc": loc, "yaw": yaw, "scale": scale, "anim": None})
            continue

        path = entry.get("mesh", "")
        mesh = unreal.load_asset(path)
        if not mesh:
            unreal.log_warning("[DW] npc_placements.json: mesh not found: " + path)
            continue
        anim = None
        if entry.get("anim"):
            anim = unreal.load_class(None, entry["anim"])
            if not anim:
                unreal.log_warning("[DW] npc_placements.json: anim blueprint not found: " + entry["anim"])
        rows.append({"kind": "mesh", "asset": mesh, "name": mesh.get_name(),
                     "loc": loc, "yaw": yaw, "scale": scale, "anim": anim})
    return rows


def place_npcs():
    level_subsystem = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    actor_subsystem = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)

    if not level_subsystem.load_level(MAP_PATH):
        unreal.log_error("[DW] could not load " + MAP_PATH)
        return

    # re-running this script must not stack duplicate NPCs (mesh actors or blueprints)
    removed = 0
    for existing in actor_subsystem.get_all_level_actors():
        if existing.get_actor_label().startswith("NPC_"):
            actor_subsystem.destroy_actor(existing)
            removed += 1
    if removed:
        unreal.log("[DW] removed %d old NPC actors" % removed)

    if os.path.exists(PLACEMENT_JSON):
        rows = json_rows()
        unreal.log("[DW] using %s (%d rows)" % (PLACEMENT_JSON, len(rows)))
    else:
        rows = built_in_rows()

    spawned = 0
    for row in rows:
        # NOTE: unreal.Rotator positional args are (roll, pitch, yaw), so name them.
        rot = unreal.Rotator(roll=0.0, pitch=0.0, yaw=row["yaw"])

        if row["kind"] == "blueprint":
            actor = actor_subsystem.spawn_actor_from_class(row["asset"],
                                                          unreal.Vector(*row["loc"]), rot)
        else:
            actor = actor_subsystem.spawn_actor_from_class(unreal.SkeletalMeshActor,
                                                          unreal.Vector(*row["loc"]), rot)
        if not actor:
            unreal.log_warning("[DW] could not spawn NPC " + row["name"])
            continue

        label = "NPC_%s_%02d" % (row["name"], spawned)
        actor.set_actor_label(label)
        if abs(row["scale"] - 1.0) > 0.001:
            actor.set_actor_scale3d(unreal.Vector(row["scale"], row["scale"], row["scale"]))

        if row["kind"] == "mesh":
            component = actor.get_editor_property("skeletal_mesh_component")
            component.set_skeletal_mesh(row["asset"])
            try:
                component.set_mobility(unreal.ComponentMobility.MOVABLE)
            except Exception:
                pass
            if row["anim"]:
                try:
                    component.set_editor_property("anim_class", row["anim"])
                except Exception:
                    unreal.log_warning("[DW] could not set anim_class on " + label)
        spawned += 1

    level_subsystem.save_current_level()
    unreal.log("[DW] placed %d NPCs in %s" % (spawned, MAP_PATH))


def reset_assets():
    """Delete previously imported character assets (meshes, skeletons, physics)."""
    library = unreal.EditorAssetLibrary
    assets = library.list_assets(DEST_PATH, recursive=True, include_folder=False)
    for path in assets:
        library.delete_asset(path)
    unreal.log("[DW] reset: deleted %d old assets under %s" % (len(assets), DEST_PATH))


def main():
    unreal.log("[DW] import_characters.py start (place=%s, reset=%s, skip_import=%s)"
               % (PLACE, RESET, SKIP_IMPORT))
    if RESET:
        reset_assets()
    if not SKIP_IMPORT:
        imported = import_meshes()
        unreal.log("[DW] imported %d object paths" % len(imported))
    if PLACE:
        place_npcs()
    unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True)
    unreal.log("[DW] import_characters.py done")


main()
