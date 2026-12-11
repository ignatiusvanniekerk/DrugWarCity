"""
Import the Blender landmark buildings into Unreal and place them in the map.

Headless:
    UnrealEditor-Cmd.exe DrugWarsCity.uproject -ExecutePythonScript="Scripts\\import_buildings.py" -unattended -nosplash -nullrhi
Environment:
    DW_RESET_BUILDINGS=1   delete previously imported building assets first
    DW_PLACE_BUILDINGS=1   (default) place/refresh the actors in L_CityBlock_MVP
"""

import math
import os

import unreal

SRC_DIR = r"F:\DrugWars\DrugWarsCity\Content\Buildings"
DEST_PATH = "/Game/Buildings"
MAP_PATH = "/Game/Maps/L_CityBlock_MVP"

RESET = os.environ.get("DW_RESET_BUILDINGS") == "1"
PLACE = os.environ.get("DW_PLACE_BUILDINGS", "1") == "1"

MESHES = ["BK_Bank", "MK_Market", "CL_Clinic", "GD_GunDealer", "PW_Pawn"]

# name, world location (cm), yaw (model front is -Y), collider size (cm), collider offset
PLACEMENTS = [
    ("BK_Bank",      (-1500.0, 0.0, 0.0),       90.0, (2200.0, 1400.0, 1500.0), (0.0, 0.0, 750.0)),
    ("PW_Pawn",      (0.0, -1700.0, 0.0),      180.0, (2000.0, 1600.0, 2600.0), (0.0, 0.0, 1300.0)),
    ("MK_Market",    (4107.0, 4107.0, 0.0),    -45.0, (1800.0, 1600.0, 2100.0), (0.0, 200.0, 1050.0)),
    ("MK_Market",    (4107.0, -4107.0, 0.0),   135.0, (1800.0, 1600.0, 2100.0), (0.0, 200.0, 1050.0)),
    ("MK_Market",    (-4107.0, -4107.0, 0.0),   45.0, (1800.0, 1600.0, 2100.0), (0.0, 200.0, 1050.0)),
    ("MK_Market",    (-4107.0, 4107.0, 0.0),  -135.0, (1800.0, 1600.0, 2100.0), (0.0, 200.0, 1050.0)),
    ("CL_Clinic",    (-4607.0, -4607.0, 0.0),  135.0, (1600.0, 1200.0, 2200.0), (0.0, 0.0, 1100.0)),
    ("GD_GunDealer", (3607.0, -3607.0, 0.0),  -135.0, (1800.0, 1300.0, 1400.0), (0.0, 0.0, 700.0)),
]

BUILDING_LABELS = ("BLD_", "BLDCOL_")


def reset_assets():
    lib = unreal.EditorAssetLibrary
    assets = lib.list_assets(DEST_PATH, recursive=True, include_folder=False)
    for path in assets:
        lib.delete_asset(path)
    unreal.log("[DW] reset: deleted %d old building assets" % len(assets))


def import_meshes():
    tasks = []
    for name in MESHES:
        src = os.path.join(SRC_DIR, name + ".glb")
        if not os.path.exists(src):
            unreal.log_error("[DW] missing building source " + src)
            continue
        t = unreal.AssetImportTask()
        t.set_editor_property("filename", src)
        t.set_editor_property("destination_path", DEST_PATH)
        t.set_editor_property("destination_name", name)
        t.set_editor_property("automated", True)
        t.set_editor_property("replace_existing", True)
        t.set_editor_property("save", True)
        tasks.append(t)
    if tasks:
        unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
    return len(tasks)


def mesh_of(name):
    for base in ("%s/%s" % (DEST_PATH, name), "%s/%s/%s" % (DEST_PATH, name, name)):
        asset = unreal.load_asset(base)
        if asset and isinstance(asset, unreal.StaticMesh):
            return asset
    matches = [p for p in unreal.EditorAssetLibrary.list_assets(DEST_PATH, recursive=True)
               if p.split(".")[-1].split("/")[-1] == name]
    return unreal.load_asset(matches[0]) if matches else None


def place_buildings():
    level = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    if not level.load_level(MAP_PATH):
        unreal.log_error("[DW] could not load " + MAP_PATH)
        return

    removed = 0
    for a in actors.get_all_level_actors():
        if a.get_actor_label().startswith(BUILDING_LABELS):
            actors.destroy_actor(a)
            removed += 1
    if removed:
        unreal.log("[DW] removed %d old building actors" % removed)

    cube = unreal.load_asset("/Engine/BasicShapes/Cube.Cube")
    placed = 0
    for name, loc, yaw, col_size, col_off in PLACEMENTS:
        mesh = mesh_of(name)
        if not mesh:
            unreal.log_warning("[DW] no static mesh imported for " + name)
            continue
        rot = unreal.Rotator(roll=0.0, pitch=0.0, yaw=yaw)
        actor = actors.spawn_actor_from_class(unreal.StaticMeshActor,
                                              unreal.Vector(*loc), rot)
        comp = actor.get_editor_property("static_mesh_component")
        comp.set_editor_property("mobility", unreal.ComponentMobility.STATIC)
        comp.set_static_mesh(mesh)
        comp.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
        actor.set_actor_label("BLD_" + name)

        col = actors.spawn_actor_from_class(unreal.StaticMeshActor,
                                            unreal.Vector(loc[0] + col_off[0],
                                                          loc[1] + col_off[1],
                                                          col_off[2]), rot)
        ccomp = col.get_editor_property("static_mesh_component")
        ccomp.set_editor_property("mobility", unreal.ComponentMobility.STATIC)
        ccomp.set_static_mesh(cube)
        ccomp.set_collision_profile_name("BlockAll")
        col.set_actor_scale3d(unreal.Vector(col_size[0] / 100.0,
                                           col_size[1] / 100.0,
                                           col_size[2] / 100.0))
        col.set_actor_label("BLDCOL_" + name)
        col.set_actor_hidden_in_game(True)
        col.set_is_temporarily_hidden_in_editor(True)
        placed += 1

    level.save_current_level()
    unreal.log("[DW] placed %d buildings (+colliders) in %s" % (placed, MAP_PATH))


def main():
    unreal.log("[DW] import_buildings.py start (reset=%s, place=%s)" % (RESET, PLACE))
    if RESET:
        reset_assets()
    count = import_meshes()
    unreal.log("[DW] imported %d building files" % count)
    if PLACE:
        place_buildings()
    unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True)
    unreal.log("[DW] import_buildings.py done")


main()
