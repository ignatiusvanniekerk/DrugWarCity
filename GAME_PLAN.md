# Drug Wars: City Walk (Working Title) — Game Plan

## 1. Vision
A hybrid **Drug Wars-style trading game** built in **Unreal Engine** where the player **walks a 3D city** in **first person** and makes **text/menu-driven** decisions at locations. The core fantasy is moving through a gritty-but-comedic city, finding contacts, buying low/selling high, managing risk, and surviving a limited-time run.

**Tone:** gritty comedic (dark situations, deadpan/funny event writing).  
**Platform target (initial):** Windows PC.  
**Camera:** first-person (MVP). Third-person can be added later if desired.  
**Scope (MVP):** one city block, expandable later.

---

## 2. Core Pillars
1. **Walk the city** — physical movement between districts/locations matters.
2. **Trade & risk** — classic buy/sell economy with fluctuating prices and danger.
3. **Text-driven encounters** — deals, events, and story beats delivered through clear UI/text.
4. **Short, replayable runs** — a run lasts a fixed number of in-game days/time.

## 2.1 Locked Decisions
- **Engine:** Unreal Engine 5 (use the latest installed 5.4/5.5+; recommend 5.5 if available).
- **Scripting:** Blueprint-first (fastest for MVP). Add C++ only if a system needs it.
- **Tone:** gritty comedic.
- **Goods:** classic Drug Wars-style items/names.
- **Camera:** first-person.
- **Map scope:** one city block for MVP, expandable later.

---

## 3. Core Gameplay Loop
1. **Start day/run** in a safe spot (apartment/hideout) with cash, debt, and limited inventory space.
2. **Walk to a location** (corner, pawn shop, clinic, bank, contact spot) in the city.
3. **Interact** (E key) to open a text/menu panel.
4. **Make decisions**: buy/sell goods, stash items, heal, pay debt, gather intel.
5. **Travel/time passes**; prices and events refresh.
6. **Handle random events**: police checks, muggings, tip-offs, bulk deals, shortages.
7. **End of run** (day limit or death/arrest) → score summary → replay.

**Win condition (MVP):** maximize net worth by the end of the final day.  
**Fail states:** arrested, killed, or bankrupt (soft-fail; can limp to end).

---

## 4. Game Systems (MVP Scope)

### 4.1 Player & Movement
- UE First Person character with walk/sprint, interact, basic collision.
- One city block (MVP) with 4 distinct district/location cues.
- Interaction prompt/crosshair cue when near an NPC or hotspot.
- Optional: simple minimap and location markers.

### 4.2 Economy & Trading (Drug Wars Core)
- Classic Drug Wars-style goods (MVP 6): **Acid, Cocaine, Ecstasy, Heroin, Ludes, Weed** (expandable to include Shrooms/Speed/etc.).
- Per-district price tables with random fluctuation each time period (classic wide swings, e.g. cheap weed / expensive cocaine spikes).
- Buy/sell UI showing price, owned qty, and available space.
- Inventory capacity (trenchcoat slots, MVP 100) + cash.
- Bank (deposit/withdraw) and loan shark (debt with daily interest).

### 4.3 Time & Travel
- Run length: **30 in-game days** (configurable).
- Time advances when traveling between districts / taking certain actions.
- Districts/locations (MVP 4, placed around one city block): **Downtown, Docks, Suburbs, Industrial** (classic-feel locations; names adjustable).

### 4.4 Events & Risk
- Random event system triggered on travel/interaction.
- MVP events (classic-inspired, gritty-comedic tone):
  - Police bust / shakedown (run, fight chance abstracted, bribe, or lose goods)
  - Mugging (lose cash)
  - Market crash/spike ("Cops did a big bust! Prices skyrocketed!" / "Market flooded!")
  - Found goods / cheap offer
  - Tip-off (reveals best deal in a district)
  - Bulk offer (high quantity, risky)
- "Heat" meter: rises with risky actions; increases police event chance.

### 4.5 UI (Text/Menu Layer)
- Dialogue/encounter panel (text + choices).
- Trading panel (list, qty selector, confirm).
- HUD: day, time, cash, debt, heat, inventory slots.
- End-of-run summary screen (net worth, stats).

### 4.6 Save/Progression
- MVP: save current run state (single slot) + settings.
- Meta-progression (post-MVP): unlock starting perks, districts, contacts.

---

## 5. Unreal Engine Implementation Plan

### 5.1 Project Setup
- UE version: **UE 5.4/5.5+** (use latest installed).
- Template: **First Person** (Blueprint-first).
- Project name: `DrugWarsCity`.
- Enable/use: Enhanced Input, UMG for UI, Data Tables/Structs for game data.
- Source control (recommended): Git + Git LFS for `.uasset`/`.umap`.

### 5.2 Suggested Project Structure
```
Content/
  Blueprints/
    Core/        (GM_DrugWars, GS_RunState, GI_DrugWars, PC_DrugWars)
    Player/      (BP_FPCharacter, BPC_Inventory)
    NPC/         (BP_NPC_Contact)
    Interact/    (BP_LocationHotspot, BPI_Interactable)
  Data/
    DT_Goods
    DT_Districts
    DT_Events
    S_Good / S_District / S_Event (structs)
  Maps/
    L_CityBlock_MVP
  UI/
    WBP_HUD, WBP_Trade, WBP_Dialogue, WBP_Summary, WBP_BankLoan
  Art/
  Audio/
```

### 5.3 Core Technical Pieces
- **GM_DrugWars / GS_RunState:** owns run state (day, maxDays=30, heat, current district, market prices).
- **BPC_Inventory (ActorComponent on player):** cash, debt, bank balance, inventory array (good id + qty), maxSlots=100.
- **BPI_Interactable:** interface (`Interact(PC_DrugWars)`).
- **BP_LocationHotspot:** placed in level; defines district + location type (Market/Bank/LoanShark/TravelPoint); opens relevant UI.
- **Market System:** DataTable-driven goods; function to roll prices per district when player travels/advances time (min/max/volatility + random spike/crash rules).
- **Event System:** weighted random selection from DataTable, filtered by context/heat; returns text + choices + effects.
- **UI Flow:** PC_DrugWars manages input mode (game vs UI), crosshair, and opens/closes UMG widgets.
- **Save:** `USaveGame` Blueprint storing run state + inventory.

### 5.4 Data Model (example)
- **Good (S_Good):** id, displayName, minPrice, maxPrice, volatility, spikeChance.
- **District (S_District):** id, displayName, dangerLevel, priceModifiers.
- **Event (S_Event):** id, text, choices[], effects (cash/items/heat/health/day), weight, conditions.

---

## 6. Content & Art Direction (MVP)
- **Greybox city block** using UE primitives/modular packs (Quixel/Megascans/Fab free assets).
- 4 visually distinct district cues around the block (signage, lighting, props): Downtown, Docks, Suburbs, Industrial.
- First-person arms/mannequin (default FP template) + 2–3 simple NPC/contact meshes.
- Minimal audio: footsteps, UI clicks, ambient loop, police siren/alert sting.
- All narrative/event content in **Data Tables** for easy iteration and gritty-comedic writing.

---

## 7. Milestones

### M0 — Foundation (1–2 days)
- Create UE project, set up folders, source control (Git + LFS for `.uasset`).
- Third-person movement in a greybox map.
- Interact prompt + basic hotspot.

### M1 — Trading Vertical Slice (3–5 days)
- Goods/District DataTables.
- Inventory + cash system.
- Trading UI (buy/sell) at one hotspot.
- Price refresh on time advance.

### M2 — Run Structure (2–4 days)
- Day/time system, 30-day run, end-of-run summary.
- 4 districts, travel/time cost.
- Bank + debt/interest.

### M3 — Events & Risk (2–4 days)
- Event DataTable + weighted random resolver.
- Heat system + police/mugging/market events.
- Dialogue/choice UI.

### M4 — Polish & MVP Release (2–4 days)
- HUD polish, SFX, balancing pass.
- Save/load run.
- Bug fixes, playtest, package Windows build.

**MVP total (rough):** ~2–4 weeks solo, depending on UE familiarity and art scope.

---

## 8. Risks & Notes
- **Hybrid UI:** "Text-based" is implemented as **UMG menus/dialogue over first-person exploration** (recommended).
- **Scope creep:** keep to one city block + 4 districts until the trading loop is fun.
- **Blueprint-first:** start with Blueprints; migrate specific systems to C++ only if performance/complexity demands.
- **Art dependency:** rely on greybox + free Fab/Megascans assets for MVP.
- **Content:** uses classic Drug Wars item names as requested; keep writing gritty-comedic and avoid real-world instructional detail.

---

## 9. Immediate Next Steps (concrete)
1. **Create project**: UE 5 First Person (Blueprint) project named `DrugWarsCity` in `F:\DrugWars`.
2. **Set up core data**: create `S_Good`, `S_District`, `S_Event` structs and `DT_Goods` (6 classic items) + `DT_Districts` (4).
3. **Build inventory/economy**: add `BPC_Inventory` (cash, debt, bank, 100 slots) and a market-price roll function in `GS_RunState`.
4. **Build interaction + UI**: `BPI_Interactable` + `BP_LocationHotspot` that opens `WBP_Trade` (buy/sell, qty, price, inventory).
5. **Vertical slice test**: walk to hotspot → buy/sell → travel/action advances time → prices refresh → see profit/loss.
6. **Then expand**: add bank/loan shark, 30-day run/end screen, random events, heat/police.

## 10. Reference (classic Drug Wars mechanics to mirror)
- 30-day run, start with cash + debt to loan shark.
- Travel between locations; each move advances a day/time and rerolls prices.
- Random price spikes/crashes per good/location.
- Random events (busts, cheap goods, muggings, found stash).
- Limited inventory capacity (trenchcoat).
- Score = net worth at end (cash + bank - debt).
