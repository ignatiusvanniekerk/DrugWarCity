# Drug Wars: City Walk

First-person Drug Wars-style trading game built in **Unreal Engine 5.8** (C++ + Slate UI).

Walk a greybox city block in first person, move between four market districts, and buy low /
sell high before your 30 days run out. Classic 1984 Drug Wars rules: $2,000 cash, $5,500 debt,
daily interest, a trench coat with limited pockets, random events, heat and cops.

## Requirements

- Unreal Engine 5.8 (installed at `E:\epic\UE_5.8`)
- Visual Studio 2022 Build Tools with the C++ workload (`F:\VSBuildTools`)

## Build

```powershell
powershell -ExecutionPolicy Bypass -File .\Scripts\build.ps1
```

or directly:

```powershell
$env:UE_SDKS_ROOT = 'F:\UE_AutoSDK'
& 'E:\epic\UE_5.8\Engine\Build\BatchFiles\Build.bat' DrugWarsCityEditor Win64 Development `
  -Project='F:\DrugWars\DrugWarsCity\DrugWarsCity.uproject' -WaitMutex
```

> UE 5.8's editor modules require a .NET Framework SDK that the VS Build Tools C++
> workload does not install. `F:\UE_AutoSDK` is a small AutoSDK stub containing the
> marker file UBT checks for; `UE_SDKS_ROOT` makes the build find it.

## Run

```powershell
powershell -ExecutionPolicy Bypass -File .\Scripts\run_game.ps1
```

Or open `DrugWarsCity.uproject` in Unreal Editor and press Play. The playable map
`/Game/Maps/L_CityBlock_MVP` is already generated; the city itself spawns at runtime.
Keep Unreal's derived data cache off the small C: drive (`${env:UE-LocalDataCachePath}`).

## Controls

| Input | Action |
| --- | --- |
| WASD | Move |
| Mouse | Look |
| Shift | Sprint |
| Space | Jump |
| E | Interact with the highlighted business |
| Esc | Leave a menu |
| H | Help |

> If the mouse cursor is visible and the view does not turn, click once inside the game
> window to give it focus. `Scripts\run_game.ps1` focuses the window automatically.

## The block

- **The Bronx** (center): bank, loan shark, stash, your apartment
- **Downtown** (NE): market — cocaine pays best here
- **Docks** (SE): market — cheap weed and heroin; the gun dealer
- **Suburbs** (SW): market — cheap ludes; the clinic
- **Industrial** (NW): market — cheap acid and ecstasy

Walking into a new district advances the day, rerolls prices and can trigger an event.

## Systems

- 6 classic goods with per-district price bias and wide daily swings
- Inventory (100-coat capacity, upgradeable to 200), bank, loan shark with 6% daily interest
- Random events: police shakedowns, muggings, market crashes/spikes, found stashes,
  cheap bulk offers, tip-offs
- Heat meter raises police event odds
- 30-day run with net-worth summary screen

## Project layout

```
Source/DrugWarsCity/
  DWTypes.h              goods, enums, market struct
  DWGameMode.*           run state, economy, events, procedural city block
  DWCharacter.*          first person movement + interaction trace
  DWPlayerController.*   screen state, input mode, event state
  DWInteractable.*       walk-up hotspots with floating labels
  UI/SDWGameUI.*         HUD + trade/bank/loan/stash/clinic/dealer/event/summary panels
Config/                  engine/game/input config
Scripts/create_map.py    creates the empty level (run once via UnrealEditor-Cmd)
```
