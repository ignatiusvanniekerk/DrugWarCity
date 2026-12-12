# Drug Wars: City Walk — How to Test & Change Things

Everything here is copy-paste. Paths are absolute so you can run them from anywhere.

---

## 1. Start the game

### A. Fastest way (no editor window)

```powershell
powershell -ExecutionPolicy Bypass -File F:\DrugWars\DrugWarsCity\Scripts\run_game.ps1
```

Boots standalone at 1600x900 and focuses the window so the mouse is captured.
Add `-ResX 1920 -ResY 1080` for a different size.

**Only needed if you changed C++ code** — rebuild first:

```powershell
powershell -ExecutionPolicy Bypass -File F:\DrugWars\DrugWarsCity\Scripts\build.ps1
```

### B. Inside Unreal Editor (best for changing things visually)

Fastest way:

```powershell
powershell -ExecutionPolicy Bypass -File F:\DrugWars\DrugWarsCity\Scripts\open_editor.ps1
```

It opens the project and loads `L_CityBlock_MVP` (the map with the buildings and
NPCs). You can also double-click `F:\DrugWars\DrugWarsCity\DrugWarsCity.uproject`.

Then press **Play** (or `Alt+P`). Press `Esc` or `Shift+F1` to get the mouse back.

> Before you press Play the viewport only shows the **saved** actors: the `BLD_*`
> buildings and `NPC_*` characters. Streets, generic blocks, hotspot pillars and
> the HUD are spawned by `BuildCity()` at Play time, so an empty-looking map is normal.

### C. Automated smoke test (no human input, writes screenshots + log)

```powershell
powershell -ExecutionPolicy Bypass -File F:\DrugWars\DrugWarsCity\Scripts\smoke_test.ps1
```

It opens the game, clicks through HUD → trade → day → event, screenshots each step,
and quits. Check:

- `F:\DrugWars\DrugWarsCity\Saved\Screenshots\Windows\` — the pictures
- `F:\DrugWars\DrugWarsCity\Saved\Logs\DrugWarsCity.log` — lines starting with `[DW]`

### Controls

| Key | Action |
| --- | --- |
| W A S D | Walk |
| Mouse | Look |
| Shift | Sprint |
| Space | Jump |
| E | Interact with the glowing pillar you're looking at |
| Esc | Close a menu |
| H | Help screen |

**If the mouse doesn't turn the camera:** click once inside the game window.
`run_game.ps1` does this for you; launching from the editor sometimes doesn't.

---

## 2. How the world is put together

Three layers, easy to tell apart:

- **Runtime islands (code).** `ADWGameMode::BuildCity()` spawns the open-water
  plane, five islands (Old Town hub + 4 districts) joined by bridges, plazas,
  MedievalPack town houses and forest trees every time you press Play
  (`Source\DrugWarsCity\DWGameMode.cpp`, `BuildCity()`). There are no boundary
  walls: walk off an island edge and you fall in the water, then `Tick()`
  returns you to the last shore.
- **Landmark buildings (assets).** MedievalPack landmark bodies are placed in the
  map as `BLD_*` actors, with AdvancedVillagePack cottage clusters (`MED_*`)
  around each bazaar. See **section 5**.
- **Characters (assets).** CR-pack characters (Manny skeleton, `ABP_Manny` idle) stand at the
  hotspots as `CHAR_*` SkeletalMeshActors. See **section 6**.

The map `Content\Maps\L_CityBlock_MVP.umap` holds the PlayerStart plus those placed
actors; the islands, bridges, houses and trees are generated at runtime. Hotspots ("MERCHANTS GUILD", "APOTHECARY"…)
are `ADWInteractable`: a glowing cylinder + floating text + point light
(`DWInteractable.cpp`). The HUD/menus are **Slate C++** (`Source\DrugWarsCity\UI\SDWGameUI.cpp`),
not UMG widgets.

So "changing models" means editing the Blender scripts and re-importing (sections 5
and 6), or swapping a mesh inside the editor. "Changing the level" means editing
`BuildCity()` or switching maps (section 3).

---

## 3. Change the level

### 3a. Load a different map

`Config\DefaultEngine.ini`, lines 2–3:

```ini
GameDefaultMap=/Game/Maps/L_CityBlock_MVP
EditorStartupMap=/Game/Maps/L_CityBlock_MVP
```

Copy `Content\Maps\L_CityBlock_MVP.umap`, rename it (e.g. `L_MyBlock`), then point both
lines at `/Game/Maps/L_MyBlock`.

> The city still spawns on top of whatever map loads, because `BuildCity()` always runs.
> For a hand-made level, also do 3b.

### 3b. Hand-build a level in the editor (and stop the code city)

1. In the editor: **File → New Level → Basic**, then build your block.
2. **File → Save Current Level As…** into `Content\Maps`, e.g. `L_HandBuilt`.
3. Point `DefaultEngine.ini` at it (3a).
4. Comment out the city spawn: `DWGameMode.cpp` line ~119, in `StartPlay()`:

```cpp
BuildGoods();
//BuildCity();   // <-- disable the runtime city block
RollPrices();
```

Rebuild (build.ps1) and play. The trading logic and hotspots stay broken until you
re-add hotspots — see 3d (hotspots are code, not level actors).

### 3c. Change the generated city (layout, buildings, lighting)

All in `ADWGameMode::BuildCity()` — one function, very readable:

| What | Where (approx. line) |
| --- | --- |
| District positions | `DistrictCenters[]` at the top of the file, line 28 |
| Water, islands, bridges, roads | start of `BuildCity()` (cylinder islands + bridge decks/rails/pillars) |
| Town houses (MedievalPack bodies) | grid loop in `BuildCity()`, helpers `GetMedievalHouseMeshes()` / `SpawnMedievalHouse()` near the top of the file; land-only via `IsOnIsland()` |
| Forest + small props (AdvancedVillagePack) | `GetForestTreeMeshes()` / `GetSmallPropMeshes()` / `SpawnForestTree()`; trees fill housing gaps + outer island belts, props clutter beside houses |
| Falling in water | `Tick()` in `DWGameMode.cpp` (`LastSafeGroundLocation` in the header) |
| Sun angle/intensity, fill light, fog density, skylight | lighting block near the end of `BuildCity()` (only creates what the map is missing) |

The old square cube blocks are gone: the grid now spawns MedievalPack house bodies
(scaled to fit the 11 m grid, each with an invisible footprint collider), falling
back to plain boxes only if the pack assets are missing. Housing gaps on land are
planted with AdvancedVillagePack trees, and the island grass is tinted mossy green.
There are no boundary walls any more: the world is five islands in open water
(hub + 4 districts at the same centres as before), joined by four bridges along
the diagonals; falling off an edge returns you to the last shore. The authored landmarks
(guild, bazaars, apothecary, blacksmith…) are saved actors in the map — see **section 5**.

Example — wider spacing and bigger houses: change the loop steps `1100.f` → `1400.f`,
and the `980.f` max-footprint value in `SpawnMedievalHouse()`.

### 3d. Move or add an interaction spot

Bottom of `BuildCity()`, lines 1072–1083. Each line is one spot:

```cpp
AddSpot(EDWSpot::Bank, 0, FVector(-500.f, 0.f, 0.f), TEXT("MERCHANTS GUILD"), FLinearColor(0.9f, 0.85f, 0.55f));
```

| Argument | Meaning |
| --- | --- |
| `EDWSpot::…` | what opens: `Market`, `Bank`, `LoanShark`, `Stash`, `Clinic`, `Dealer`, `Apartment` |
| `0…3` | which district's prices apply (only used by `Market`) |
| `FVector` | position, in cm. 500 ≈ 5 m |
| `TEXT("…")` | floating label |
| colour | pillar + label + glow colour |

Copy a line, change the position and label. That's the whole "add a shop" workflow.

### 3e. Lighting (bright daytime in the editor and in game)

The map ships a complete outdoor daytime rig as **saved actors** in
`L_CityBlock_MVP.umap`, so the level is lit as soon as you open it — you do not
need to press Play. `BuildCity()` only creates light actors that are **missing**,
so nothing gets double-lit at runtime.

| Actor label | What it is |
| --- | --- |
| `SUN_Sun` | Directional Light, **Movable**, **10 lux**, pitch −48° / yaw 25°, Atmosphere Sun Light on |
| `SUN_Fill` | second Directional Light, Movable, 1.5 lux, no shadows, cool blue (lifts shaded facades) |
| `SKY_Light` | Sky Light, Movable, **Real Time Capture** on, intensity 1.0 |
| `SKY_Atmosphere` | Sky Atmosphere (gives the physical sky + sun disc) |
| `FOG_Haze` | Exponential Height Fog, low density |
| `SUN_PostProcess` | Post Process Volume, **Infinite Extent (Unbound)** on |
| `EDITOR_Ground` | big flat ground plane for the editor only, **Hidden in Game** |

Exposure: `SUN_PostProcess` uses **Auto Exposure → Metering Mode: Auto Exposure
Basic**, **Min Brightness = Max Brightness = 1.0** (EV100). Fixed exposure means
the image cannot drift dark or blown-out as you walk around. Tune brightness in
the editor by selecting `SUN_PostProcess` → *Exposure* → **Min/Max Brightness**
(raise = brighter, lower = darker). To let the engine adapt automatically
instead, untick *Metering Mode* override or set it to Histogram.

Regenerate / re-apply the whole rig with the script (it also verifies the saved
values and prints them to the log):

```powershell
# close the Unreal Editor first — it holds the map, so a headless save fails
cd F:\DrugWars\DrugWarsCity
powershell -ExecutionPolicy Bypass -File Scripts\setup_lighting.ps1
```

The script is `Scripts\setup_lighting.py`. It spawns/refreshes `SUN_*`, `SKY_*`,
`FOG_*`, `SUN_PostProcess` and `EDITOR_Ground`, then saves the map. Environment
optional overrides: `DW_EXPOSURE=none` (leave engine auto exposure alone) and
`DW_EV=1.0` (the fixed EV100 when using Basic).

Gotcha: in the Python API, `unreal.Rotator(a, b, c)` is **(roll, pitch, yaw)** —
not (pitch, yaw, roll). A sun built positionally ends up pointing at the sky and
lights nothing. The script passes angles by keyword (`pitch=-48, yaw=25`); do the
same if you edit it. If the level ever goes dark again, check `SUN_Sun` has a
**negative pitch** (shining down) and that its mobility is **Movable**.

---

## 4. Change the models

### 4a. Import a model into Unreal

1. Make sure your asset is **FBX or GLB**, 1 unit = 1 m in Blender (UE imports as cm).
   In Blender: select object → `Ctrl+A` → **Scale**, then **File → Export → FBX**.
2. In the editor, create the folder `Content\Characters\` (or `Content\Props\`).
3. Drag the `.fbx` into that folder, press **Import**.
   Defaults are fine; tick **Generate Missing Collision** if you'll walk into it.
4. The asset is now `/Game/Characters/YourMesh`.

> Generated/imported assets live in `Content`, which is git-ignored except for
> `.uproject` + `Config` + `Source` — back up or commit them explicitly if needed.

### 4b. Swap the cube for a real mesh (buildings, stalls, props)

`DWGameMode.cpp` has two helpers at the top (lines 36–72):

- `GetCubeMesh()` — returns `/Engine/BasicShapes/Cube.Cube`
- `SpawnBox(World, Location, Size, Color, Rotation)` — spawns a coloured box

To use a real mesh, add a loader next to them:

```cpp
UStaticMesh* GetMesh(const TCHAR* Path)
{
    return LoadObject<UStaticMesh>(nullptr, Path);
}
```

…then replace `GetCubeMesh()` inside `SpawnBox` with your mesh, or add a new helper:

```cpp
AStaticMeshActor* SpawnProp(UWorld* World, const FVector& Loc, const FVector& Size,
                            const TCHAR* MeshPath, const FRotator& Rot = FRotator::ZeroRotator)
{
    AStaticMeshActor* A = World->SpawnActor<AStaticMeshActor>(Loc, Rot);
    A->GetStaticMeshComponent()->SetStaticMesh(GetMesh(MeshPath));
    A->SetActorScale3D(Size / 100.f);   // if the mesh is 1 m, this treats Size as cm
    return A;
}
```

Call it from `BuildCity()`:

```cpp
SpawnProp(World, FVector(0.f, 1250.f, 300.f), FVector(600.f, 600.f, 600.f),
          TEXT("/Game/Props/HotDogStand.HotDogStand"));
```

**Important:** `SpawnBox` scales a 100 cm cube by `Size/100`. A real mesh has its own size,
so start with scale `1` (`A->SetActorScale3D(FVector(1.f))`) and adjust from there.

### 4c. Change the hotspot pillar (the glowing marker at every shop)

`DWInteractable.cpp` lines 24–29: it loads `/Engine/BasicShapes/Cylinder.Cylinder`.
Change that path to your own mesh, and tweak `SetRelativeScale3D(0.9f, 0.9f, 2.2f)` for size.
The label / colour / glow logic below it needs no change.

### 4d. NPC characters

The NPC stand-ins are already on the map. To swap them for your own purchased
characters, follow **section 6** — it is a JSON edit plus one script run, no code.

### 4e. First-person hands / coat sleeves (your image 1 design)

`ADWCharacter` currently has a camera and nothing else (`DWCharacter.cpp` lines 31–36).
Add a `USkeletalMeshComponent` attached to the camera, with `SetOnlyOwnerSee(true)` and
`CastShadow = false`; the mesh appears glued to the view like classic FPS arms:

```cpp
// in DWCharacter.h
UPROPERTY(VisibleAnywhere) TObjectPtr<USkeletalMeshComponent> ViewModel;

// in DWCharacter.cpp constructor
ViewModel = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("ViewModel"));
ViewModel->SetupAttachment(Camera);
ViewModel->SetOnlyOwnerSee(true);
ViewModel->SetCastShadow(false);
ViewModel->SetRelativeLocation(FVector(20.f, 0.f, -18.f));
ViewModel->SetCollisionEnabled(ECollisionEnabled::NoCollision);
```

Assign the mesh + anim blueprint in a `BP_DWCharacter` child blueprint (or with
`ConstructorHelpers::FObjectFinder`) — that's where the grimy hands and rolled coat cuffs go.

### 4f. Colours and materials

`SpawnBox` makes a *Material Instance Dynamic* and sets a parameter called `Color`
(lines 63–70) — that only works on a material that has a `Color` vector parameter
(`BasicShapeMaterial` does). Palette values from your two design sheets, if you want the
block to match them:

| Sheet | Colours |
| --- | --- |
| Image 1 (dealer / market) | `#534B34`, `#67634E`, `#453A27`, highlight `#A08C6A` |
| Image 2 | `#585952`, `#A1A195`, `#3B4749`, highlight `#978C70` |

Use them as `FLinearColor` (0–1, divide each hex byte by 255) for buildings, signs, or lights.

---

## 5. Landmark buildings

The map currently uses the **MedievalPack ("Fantastic Village")** buildings at the
same reserved landmark footprints: Merchants' Guild, tavern/hideout, four bazaar
buildings with stalls, apothecary, and blacksmith. The runtime city keeps its
random blocks away from those footprints (`ReservedCenters[]` in `BuildCity()`).

> **Warning:** `Scripts\import_buildings.py` (5c) deletes every `BLD_*` / `BLDCOL_*`
> actor and puts the older procedural Blender facades back. Do **not** run it unless
> you want to undo the MedievalPack town. The `MED_*` props would be left behind.

### 5a. What exists now (MedievalPack)

| Place | Mesh / actor | Placed at (cm) | Yaw | Height |
| --- | --- | --- | --- | --- |
| Merchants' Guild (bank) | `SM_BLD_body_v07_01` / `BLD_BK_Guild` | -1500, 0 | 90 | 10.8 m |
| Tavern / hideout (pawn) | `SM_BLD_body_v01_01` / `BLD_PW_Tavern` | 0, -1700 | 180 | 14.3 m |
| Market Square bazaar | `SM_BLD_body_v03_01` / `BLD_MK_Market_NE` | 4107, 4107 | -45 | 8.4 m |
| Riverside bazaar | `SM_BLD_body_v04_01` / `BLD_MK_Market_SE` | 4107, -4107 | 135 | 10.8 m |
| Outskirts bazaar | `SM_BLD_body_v06_01` / `BLD_MK_Market_SW` | -4107, -4107 | 45 | 10.8 m |
| Forge District bazaar | `SM_BLD_body_v05_01` / `BLD_MK_Market_NW` | -4107, 4107 | -135 | 10.8 m |
| Apothecary (clinic) | `SM_BLD_body_v02_01` / `BLD_CL_Apothecary` | -4607, -4607 | 135 | 8.5 m |
| Blacksmith (gun dealer) | `SM_BLD_body_add_v03_01` / `BLD_GD_Blacksmith` | 3607, -3607 | -135 | 10.8 m |

Plus 74 `MED_*` actors: one market stall + shelf + barrel in front of each
bazaar (`MED_Stall_*` at ±4000, ±4000), trees behind the bazaars and beside the
guild/tavern/apothecary/blacksmith, a watchtower and brazier at the forge district,
a well and cart near Old Town, a signpost, a tavern lantern and a treasure chest at
the hideout — and a **little town around each bazaar**: three AdvancedVillagePack
cottages (`SM_House_Var01/02`, `MED_House_<district>A/B/C`) spaced around the
district centre (their positions are in `ReservedCenters[]`, so runtime houses and
forest trees stay clear), AdvancedVillagePack trees between them, a street light,
barrel, crate and fence per town, plus small props (sacks, pots, hay, stones,
flowers, mushrooms) scattered around the cottages. The four places sit on their
own islands, spaced out with bridges between (district centres ±4600 cm). The old placeholder NPCs have been replaced by the imported knight /
CR characters — see section 6f.

Each `BLD_*` building has an invisible `BLDCOL_*` cube with **BlockAll** collision,
resized to the MedievalPack body, so you can't walk through the walls.

Where things live:

- Source pack (FBX + textures + `.blend`, not usable until imported):
  `Content\Imported\MedievalPack\fbx_and_textures_fantastic_village_pack\3d\…`
- Unreal assets: `/Game/Imported/MedievalPack/Buildings|Props|Environment/…`
  (52 static meshes plus their materials, saved to disk)
- Imported/placed through the live editor MCP (`StaticMeshTools.import_file` →
  `SceneTools.add_to_scene_from_asset`); the old procedural `BLD_*` actors were
  removed and the `BLDCOL_*` colliders resized, then the level was saved.
- Older procedural pipeline (no longer placed): `Scripts\blender_build_buildings.py`,
  GLBs in `Content\Buildings\*.glb`, assets under `/Game/Buildings/…`,
  `Scripts\import_buildings.py`. Previews: `Content\Buildings\Previews\*_sheet.jpg`.

### 5b. Rebuild from Blender

```powershell
& 'C:\Program Files\Blender Foundation\Blender 5.1\blender.exe' `
  --background --factory-startup `
  --python 'F:\DrugWars\DrugWarsCity\Scripts\blender_build_buildings.py'
```

It exits with code 1 even on success (Blender quirk) — look for `DWBUILD_REPORT`
with `"errors": []` instead. Previews are rewritten at the same time.

### 5c. Import and place in Unreal

> **Close the Unreal Editor first.** It holds the map open, so a headless run cannot
> save over it (`Error Code 32`). Importing assets is fine, placing actors is not.

```powershell
$env:UE_SDKS_ROOT='F:\UE_AutoSDK'
${env:UE-LocalDataCachePath}='F:\UnrealDDC'
$env:DW_RESET_BUILDINGS='1'      # wipe /Game/Buildings first
$env:DW_PLACE_BUILDINGS='1'      # place/refresh the actors

& 'E:\epic\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe' `
  'F:\DrugWars\DrugWarsCity\DrugWarsCity.uproject' `
  -ExecutePythonScript='F:\DrugWars\DrugWarsCity\Scripts\import_buildings.py' `
  -unattended -nosplash -nullrhi
```

The script deletes old `BLD_*` / `BLDCOL_*` actors before placing, so it is safe
to re-run. It also saves the level.

### 5d. Move a building

1. Edit the `PLACEMENTS` table at the top of `Scripts\import_buildings.py`
   (`name, (x, y, z), yaw, collider size, collider offset`).
   Yaw rule: the model front is **-Y**, so `yaw = atan2(dx, -dy)`.
2. Re-run 5c with `DW_PLACE_BUILDINGS=1`.
3. **Also update `ReservedCenters[]`** in
   `Source\DrugWarsCity\DWGameMode.cpp` (inside the grid loop of `BuildCity()`,
   ~line 1000). That's the list that tells the runtime city not to spawn a block
   on top of a building. Anything within 2300 cm of those points stays clear.
4. `build.ps1` so the new free space takes effect.

### 5e. Make a new building

Copy one `build_*` function in `blender_build_buildings.py`, change the geometry,
add it to the `BUILDERS` list at the bottom, then run 5b → 5c. Give it a row in
`PLACEMENTS` and, if you want the area kept clear, an entry in `ReservedCenters[]`.

### 5f. Collision

The collider is a plain cube scaled to the `col_size` in `PLACEMENTS`, centred on
the building plus `col_off`. If a wall feels too far in or out, tweak those two
tuples; you do not need to touch the mesh.

---

## 6. Characters (and bringing your own)

The current characters are **placeholders**: five rigged mannequins built by
`Scripts\blender_build_characters.py`, using UE5-Manny bone names so a bought
asset can drop into the same slots later. Eight of them stand around the hotspots.

### 6a. What exists

| Role | Mesh | Used for |
| --- | --- | --- |
| Loan shark | `SK_LoanShark` | both sides of the BANK hotspot |
| Market dealer | `SK_MarketDealer` | the four district markets |
| Clinic | `SK_Clinic` | Suburbs clinic |
| Gun dealer | `SK_GunDealer` | Docks gun dealer |
| Player hands | `SK_PlayerHands` | first-person view model (see 4e) |

- Blender source: `Scripts\blender_build_characters.py`
- GLBs: `Content\Characters\SK_*.glb`
- Unreal assets: `/Game/Characters/SK_*/…`
- Preview lineup: `Content\Characters\Previews\_Lineup.jpg`
- Placement + import: `Scripts\import_characters.py`

### 6b. Where the NPCs stand

Placement is **data**, not code. There are two levels:

**Built-in layout** — the `PLACEMENTS` list at the top of `import_characters.py`
(`mesh, hotspot, offset, face-toward`). Fine for the placeholder cast.

**Your own layout** — create `Scripts\npc_placements.json`. If that file exists it
**replaces** the built-in list, so you can point at any skeletal mesh or character
blueprint in the project. Start from `npc_placements.example.json` (placeholders) or
`npc_placements.pack-example.json` (a bought pack).

```json
[
  {
    "blueprint": "/Game/FantasyVillage/Characters/BP_Blacksmith",
    "x": 680.0, "y": 0.0, "z": 0.0,
    "face_x": 0.0, "face_y": 0.0, "forward": "+X",
    "scale": 1.0
  },
  {
    "mesh": "/Game/FantasyVillage/Characters/SK_Guard/SK_Guard",
    "x": -680.0, "y": 0.0, "z": 0.0,
    "yaw": 90.0,
    "anim": "/Game/FantasyVillage/Characters/ABP_Idle.ABP_Idle_C",
    "scale": 1.0
  }
]
```

| Field | Meaning |
| --- | --- |
| `mesh` | skeletal mesh asset path (static unless you add `anim`) |
| `blueprint` | character/actor blueprint path — keeps its own animations and components |
| `anim` | optional Anim Blueprint **class** path for a raw `mesh` (ends in `_C`) |
| `x, y, z` | world position in cm; `z = 0` puts the feet on the pavement |
| `yaw` | explicit facing in degrees (overrides `face_x`/`face_y`) |
| `face_x, face_y` | a world point the NPC should look at |
| `forward` | which way the model faces at yaw 0: `-Y` (placeholders, default) or `+X` (most UE characters) |
| `scale` | optional, default `1.0` |

**Finding the path:** run `Scripts\list_character_assets.py` (section 6c); it prints every
skeletal mesh and character blueprint, and writes `Scripts\character_assets.txt`.

Then apply it:

> **Close the Unreal Editor first.** A second Unreal instance cannot overwrite the map
> while the editor has it open (`Error Code 32` → "failed to save"). Run these scripts
> with the editor closed, or make the changes in the editor itself.

```powershell
$env:UE_SDKS_ROOT='F:\UE_AutoSDK'
${env:UE-LocalDataCachePath}='F:\UnrealDDC'
$env:DW_PLACE_NPCS='1'
$env:DW_SKIP_IMPORT='1'        # keep your own meshes; just place them

& 'E:\epic\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe' `
  'F:\DrugWars\DrugWarsCity\DrugWarsCity.uproject' `
  -ExecutePythonScript='F:\DrugWars\DrugWarsCity\Scripts\import_characters.py' `
  -unattended -nosplash -nullrhi
```

The script deletes every existing `NPC_*` actor first, so re-running never
duplicates anyone. It saves the level at the end.

### 6c. Using a bought character pack (e.g. medieval fantasy)

**1. Get the pack into the project** — pick one:

- **Owned on Fab:** in the editor open **Window → Fab**, find the pack in *My Library*
  and click **Add to Project**. (Epic Launcher → Library → *Add to Project* does the
  same.) If it's already in the Vault, it's just this step.
- **Downloaded ZIP from a store:** unzip it and drag the folder into `Content\`, or
  copy it to `Content\YourPack\`. Keep the folder structure.
- **FBX/GLB files:** import normally (drag into `Content\YourPack\`, import as
  **Skeletal Mesh**).

**2. Find the paths.** Run the lister:

```powershell
$env:UE_SDKS_ROOT='F:\UE_AutoSDK'
${env:UE-LocalDataCachePath}='F:\UnrealDDC'
& 'E:\epic\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe' `
  'F:\DrugWars\DrugWarsCity\DrugWarsCity.uproject' `
  -ExecutePythonScript='F:\DrugWars\DrugWarsCity\Scripts\list_character_assets.py' `
  -unattended -nosplash -nullrhi
```

Then open `Scripts\character_assets.txt`. It lists skeletal meshes and character
blueprints (with their parent class). Paths look like:

```
/Game/FantasyVillage/Characters/SK_Blacksmith/SK_Blacksmith
/Game/FantasyVillage/Characters/BP_Blacksmith
```

You can also right-click an asset in the Content Browser → **Copy Reference**.

**3. Pick the right asset:**

- **Use the `BP_...` blueprint if the pack has one.** Blueprints carry animations,
  clothing, weapons and the correct mesh setup. This is the normal case for packs.
- **Use `SK_...` only** if there's no blueprint and you don't need animation (it will
  stand in its reference pose), or if you add an `anim` class yourself.
- **Modular packs** (separate body/head/outfit meshes) usually ship an assembled
  blueprint — use that, not the parts.

**4. Write the layout.** Copy `npc_placements.pack-example.json` to
`npc_placements.json`, replace the paths with yours, and keep the positions you like
(hotspot coordinates are in section 6b's example and in `npc_placements.example.json`).

**5. Place them:**

```powershell
$env:DW_PLACE_NPCS='1'
$env:DW_SKIP_IMPORT='1'      # don't touch /Game/Characters or your pack
# ... same UnrealEditor-Cmd line, import_characters.py
```

**6. Check in game, then adjust.** Common fixes:

| Symptom | Fix |
| --- | --- |
| Way too big / tiny | set `scale` (e.g. 0.01, 0.05, 2.0) — UE characters are usually ~180 cm tall at scale 1 |
| Facing wrong way | switch `forward` between `+X` and `-Y`, or add 90/180 to `yaw` |
| Sinking into the pavement | the pack's origin may be at the feet or the centre; nudge `z` |
| T-posing | you're using a raw mesh; switch to the pack's `BP_...` entry |
| Animations but no movement | that's expected — these are placed actors, not AI |
| NPC blocks you like a wall | the blueprint has a collision capsule; use the `mesh` entry, or clear the capsule's collision in the pack's BP |

Nothing is uploaded anywhere: the pack just lives in `Content\` and the JSON points
at its asset path. Re-running the placement never deletes your pack — only actors
labelled `NPC_*` are replaced.

> **Licensing:** check the pack's license for commercial use. Also, some packs depend
> on their own plugin or on the "Third Person" template content; if the blueprint
> fails to spawn, install that dependency or use the raw mesh instead.

### 6d. Rebuild the placeholder cast

```powershell
& 'C:\Program Files\Blender Foundation\Blender 5.1\blender.exe' `
  --background --factory-startup `
  --python 'F:\DrugWars\DrugWarsCity\Scripts\blender_build_characters.py'
```

Then re-import without skipping:

```powershell
$env:DW_RESET='1'          # wipe /Game/Characters
$env:DW_PLACE_NPCS='1'
# ... same UnrealEditor-Cmd line, without DW_SKIP_IMPORT
```

The characters are built in centimetres, scaled to metres on export, and their
origin is fixed to the ground so they stand on z = 0.

### 6e. First-person hands

`SK_PlayerHands` is imported but not yet attached to the camera. To see it, add
the `ViewModel` component from **section 4e** and point it at the mesh
(`/Game/Characters/SK_PlayerHands/SkeletalMeshes/SK_PlayerHands`). It has its own
small skeleton but no animations yet, so it will hang rigid until you add an
Anim Blueprint (or replace it with the arms from your bought pack).

### 6f. Characters currently in the map (CR pack, Manny skeleton)

The FBX knight/baseMesh characters have been replaced by the native Unreal
**CR pack** characters (`Content\CR`, added through Unreal). **All eight
placeholder NPCs are gone.** Each CR character is now an `ADWNpc` actor
**spawned by code** in `BuildCity()` (the static placed copies were removed
from the map, so there are no duplicates): main mesh `SKM_<Family><NN>_1` on
the shared UE Manny skeleton (`SK_Mannequin`, 161 bones), wandering around its
home spot with idle/walk animation, and talkable with **E** — each has a name,
a role and a short story (see the `AddNpc` table in `DWGameMode.cpp`).
The `CHAR_` prefix also means re-running `import_characters.py` will not delete
them (but it *would* re-place the placeholders if you run it with
`DW_PLACE_NPCS=1` and no `npc_placements.json` — don't).

| Family (folder) | Main mesh used | NPCs spawned by code (all `CHAR_CR_*` labels) |
| --- | --- | --- |
| Grian (`Modular_012_Grian01–03`) | `SKM_Grian01_1`, `Grian02_1`, `Grian03_1` | Guild guard (-800, 550, yaw -35); forge guard (3500, -2750, yaw -165); blacksmith (3120, -3120, yaw 135) |
| Bergs (`Modular_001_Bergs01–06`) | `SKM_Bergs01_1` … `Bergs06_1` | Tavern (-450, -1050, yaw 50); Old Town (1150, -250, yaw 168); market dealers at (±3660, ±3660) facing centre |
| Suit (`Modular_005_Suit01–03`) | `SKM_Suit01_1`, `Suit02_1`, `Suit03_1` | Moneylenders at (±680, 0); apothecary at (-4120, -4120, yaw 45) |

Each family folder also holds modular parts (chest/head/hair/beard/hands/legs/feet
variants on the same skeleton) if you want to overlay or swap looks later; the
placed instances currently use the main `_1` mesh only. Ten more variants per
family (04–10) are available for extra crowd characters.

- Unreal assets: `/Game/CR/LQ/CharacterModular/Modular_…/Mesh/SKM_…_1` (main
  meshes), skeleton `/Game/CR/Demo/Meshes/SK_Mannequin`, animations in
  `/Game/CR/Demo/Animations/` (`ABP_Manny`, `MM_Idle`, walk/run, Quinn set).
- The earlier FBX-imported knight/baseMesh assets (`/Game/Imported/Characters/…`)
  are no longer placed; they remain in the project if needed.
- **Movement + animation: included.** `ADWNpc` (`Source\DrugWarsCity\DWNpc.cpp`)
  strolls to random points within `WanderRadius` of home (single-node
  `MM_Walk_InPlace`), pauses (`MM_Idle`), turns smoothly, and freezes/faces you
  while you talk to them. Adjust the per-NPC home/radius/lines in the `AddNpc`
  table in `BuildCity()`; walk speed is `WalkSpeed` on the actor class.
- Facing assumes the usual UE front of **+X**; if a character faces
  sideways/backwards in game, rotate its `CHAR_CR_*` actor by ±90°/180°.
- To move/rename one: edit its row in the `AddNpc` table in `BuildCity()`
  (`DWGameMode.cpp`) — label, name, role, mesh, home location/yaw, wander
  radius, story lines — then `build.ps1`. To add more crowd characters, add
  another `AddNpc` row (variants 04–10, or overlay modular parts:
  chest/leg/foot/hand/hair/beard on the same skeleton).

---

## 7. Cheat sheet — "I want to change…"

| I want to change | File | What to touch |
| --- | --- | --- |
| Starting cash / debt / days / health | `Source\DrugWarsCity\DWGameMode.cpp` | constructor, lines 102–110 |
| Goods, prices, names, flavour text | same | `BuildGoods()`, lines 191–202 |
| Which district is cheap for what | same | `RollPrices()` bias table, line 227 |
| Walk / sprint speed | `Source\DrugWarsCity\DWCharacter.h` | `WalkSpeed`, `SprintSpeed` (lines 50–51) |
| Jump height / gravity feel | `DWCharacter.cpp` | constructor lines 25–29 |
| How close you must be to interact | `DWInteractable.cpp` | `InitSphereRadius(320.f)`, line 16 |
| Hotspot look (pillar, label size, glow) | `DWInteractable.cpp` | constructor lines 20–44 |
| All menus, HUD, text, buttons | `Source\DrugWarsCity\UI\SDWGameUI.cpp` | one big Slate file |
| City layout / buildings / fog / sun | `DWGameMode.cpp` | `BuildCity()`, line 978 |
| Keep generated blocks off a building | `DWGameMode.cpp` | `ReservedCenters[]` in `BuildCity()` |
| Landmark building shape/look | `Scripts\blender_build_buildings.py` | one `build_*` function each |
| Where a landmark sits / its collider | `Scripts\import_buildings.py` | `PLACEMENTS` table |
| Which map opens | `Config\DefaultEngine.ini` | lines 2–3 |
| Mouse capture / smoothing | `Config\DefaultEngine.ini` | lines 19–23 |
| Where NPCs stand | `Scripts\npc_placements.json` | one object per NPC |
| Swap in a bought character | `Scripts\npc_placements.json` | `blueprint` (animated) or `mesh`, plus `scale`/`yaw` |
| Move CR characters | editor Outliner (`CHAR_CR_*`) | select the actor, move/rotate it, `Ctrl+S` |
| Find a pack's asset paths | `Scripts\list_character_assets.py` | run it, read `Scripts\character_assets.txt` |
| Character/NPC shape | `Scripts\blender_build_characters.py` | one `build_*` function each |

---

## 8. Workflow in one line each

- **Just play:** `run_game.ps1`
- **Open the editor:** `open_editor.ps1` (loads the map with buildings + NPCs)
- **Changed code:** `build.ps1` → `run_game.ps1`
- **Changed a landmark building:** Blender script → `import_buildings.py` (5c); moved it? also update `ReservedCenters[]` + `build.ps1`
- **Changed the NPC cast/layout:** edit `npc_placements.json` → `import_characters.py` with `DW_PLACE_NPCS=1 DW_SKIP_IMPORT=1`
- **Bought a character pack:** add to project → run `list_character_assets.py` → point `npc_placements.json` at the `BP_...` (6c)
- **Changed assets/map in editor:** press Play
- **Changed map path:** edit `DefaultEngine.ini`, then `run_game.ps1`
- **Something broke:** read `Saved\Logs\DrugWarsCity.log`, search `[DW]` or `Error`
- **Headless script ran but the map didn't change:** the editor is holding the map open (`Error Code 32`) — close it and re-run
