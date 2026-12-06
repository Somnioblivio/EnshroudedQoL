# EnshroudedQoL

A standalone, loader-free modular Quality-of-Life mod suite for **Enshrouded 1.0.2.x** (Windows x64 native proxy DLL: `powrprof.dll`).

- **Zero loader required & clash-free:** Uses `powrprof.dll` (statically imported by `enshrouded.exe`), so it works cleanly alongside **Cross-Base Storage** (`dinput8.dll`) and **EML** (`dbghelp.dll`).
- **Vortex & Nexus Mods ready:** Ship only `powrprof.dll` in the release archive. All settings, logs, and persistent mod data are auto-generated outside the game folder in `%LOCALAPPDATA%\EnshroudedQoL\` so Vortex never triggers *"External Changes"* warnings and mod updates never wipe your configuration or locked slots.
- **Modular architecture:** Reusable `core/` engine (`scanner`, `hooks`, `config`, `log`, `input`, `ecs`, `module_registry`) + independent toggleable modules under `modules/`.

## Module #1: `slot_lock` — Per-Slot Item Reservation

Pin an item type to any slot across **any inventory** (chests, magic chests, backpack, hotbar, production stations) in solo worlds:

- **Hover + Middle Mouse Button** (configurable in `EnshroudedQoL.ini`) pins the slot's item type (or unlocks an already-locked slot).
- **Native faded ghost icon:** When a reserved slot hits `0` (empty), a subtle faded ghost image of the reserved item remains in the slot—no cluttered lock icon.
- **Sort-safe:** Locked/reserved slots (occupied or empty) are ignored by Sort (neither moved nor overwritten).
- **Deposit Stacks (`R`) & Quick Stack Stations:** Treat empty reserved chest slots as matching targets and deposit straight back into them, while protecting locked backpack/hotbar slots.
- **Refill (`F`):** Pulls matching items straight back into reserved backpack/hotbar slots even if they hit `0`.
- **Smart auto-transfer protection:** Automated transfers (Sort, Deposit Stacks, Deposit All, Quick Stack Stations, Quick Move, Pickups, Crafting) never place mismatched items into reserved slots—while **manual drag-and-drop** can temporarily place another item there without erasing the reservation.
- **100% save-safe:** Reservations are stored externally in `%LOCALAPPDATA%\EnshroudedQoL\slot_locks.json` (keyed by player slot or container world coordinates). Enshrouded's game save files are never modified.

## Building

Requires Visual Studio 2022/2026 Build Tools with C++ x64 desktop tools (`cl.exe`, `ml64.exe`, `cmake`, `ninja`).

```bat
build.bat
```

Output: `build\powrprof.dll`

## Installing (Vortex or Manual)

- **Manual / Vortex root deploy:** Place `powrprof.dll` directly next to `enshrouded.exe`.
- **Settings & Logs:** Auto-created on first launch at `%LOCALAPPDATA%\EnshroudedQoL\`:
  - `EnshroudedQoL.ini` — toggle modules, change hotkey, adjust `ghost_opacity`
  - `slot_locks.json` — external slot reservation database
  - `EnshroudedQoL.log` — fresh diagnostic log per game session
- **Optional portable mode:** Create an empty `EnshroudedQoL` folder next to `powrprof.dll` to store settings/logs there instead.
