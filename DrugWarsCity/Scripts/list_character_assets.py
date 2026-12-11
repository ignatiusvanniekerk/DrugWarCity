"""
List every character asset in the project so you can paste a path into
Scripts\\npc_placements.json.

Writes the same list to Scripts\\character_assets.txt (open it in any editor).

Headless:
    UnrealEditor-Cmd.exe DrugWarsCity.uproject -ExecutePythonScript="Scripts\\list_character_assets.py" ^
        -unattended -nosplash -nullrhi

In-editor:
    Tools > Execute Python Script...  ->  Scripts\\list_character_assets.py
    (output goes to the Output Log, filter on [DW])
"""

import os

import unreal

SCRIPT_DIR = os.path.dirname(os.path.abspath(__file__))
OUT_PATH = os.path.join(SCRIPT_DIR, "character_assets.txt")

lines = []


def emit(text):
    lines.append(text)
    print(text, flush=True)


def main():
    registry = unreal.AssetRegistryHelpers.get_asset_registry()

    meshes = registry.get_assets_by_class(
        unreal.TopLevelAssetPath("/Script/Engine", "SkeletalMesh"), False)
    mesh_paths = []
    for data in meshes:
        pkg = str(data.package_name)
        if pkg.startswith("/Game/"):
            mesh_paths.append(pkg)
    mesh_paths.sort()

    emit("[DW] === Skeletal meshes (%d) ===" % len(mesh_paths))
    for path in mesh_paths:
        emit("[DW] mesh  " + path)

    blueprints = registry.get_assets_by_class(
        unreal.TopLevelAssetPath("/Script/Engine", "Blueprint"), False)
    bp_rows = []
    for data in blueprints:
        pkg = str(data.package_name)
        if not pkg.startswith("/Game/"):
            continue
        try:
            parent = str(data.get_tag_value("ParentClass") or "")
        except Exception:
            parent = ""
        if any(word in parent for word in ("Character", "Pawn", "NPC")):
            bp_rows.append((pkg, parent))
    bp_rows.sort()

    emit("[DW] === Character / Pawn blueprints (%d) ===" % len(bp_rows))
    for path, parent in bp_rows:
        emit("[DW] bp    " + path + "    (parent: " + parent + ")")

    emit("[DW] Tip: paste the path into npc_placements.json as \"mesh\" or \"blueprint\".")
    emit("[DW] A blueprint keeps its own animations and components; a raw mesh may be T-posed.")


main()

try:
    with open(OUT_PATH, "w", encoding="utf-8") as fh:
        fh.write("\n".join(lines) + "\n")
    print("[DW] wrote " + OUT_PATH, flush=True)
except Exception as exc:
    print("[DW] could not write " + OUT_PATH + ": " + str(exc), flush=True)
