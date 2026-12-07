# Changelog

All notable changes to **EnshroudedQoL** are documented in this file.
Format follows [Keep a Changelog](https://keepachangelog.com/en/1.1.0/).

---

## [Unreleased]
- See [ROADMAP.md](ROADMAP.md) for planned features (modifier-key row/column/inventory batch locking, crafting UI QoL, multi-world scoping, dedicated server support, additional QoL modules).

---

## [0.1.12] - 2026-12-06

### Fixed
- **Overgrowth Tool, Decay Tool, and all other mode-switching tools now stay matched to their locked slots across mode/AoE changes:** Generalized `ItemsMatchForLock` to cover all 5 of Enshrouded's native mode-switching tool flags (verified in `0x1404933B0`): `IsBlueprint` (`0x008`, Construction Hammer), `IsBuildingOvergrowthTool` (`0x010`, Overgrowth Tool), `IsBuildingDecayTool` (`0x020`, Decay Tool), `IsBuildingScrewdriverTool` (`0x040`, Logic/Screwdriver Tool), and `IsNpc` (`0x100`, Summoning Staff) — keeping each tool family strictly distinct while ignoring `IsTerraformer` so different Rake tiers stay separate.

---

## [0.1.11] - 2026-12-06

### Fixed
- **Quick Stack Station red "chest full" animation restored:** Resolved vanilla `overflowSetInsert` (`0x1403B0080`) inside `depositOrRefill` and recorded any matching item that still has leftover unlocked player stacks when a target chest fills up (matching vanilla `0x1404195C7..0x1404195E2`, while still ignoring locked/protected player slots so they never cause false red alerts).
- **Default Summoning Staff ghost icon:** Dynamically resolves the unassigned/default Summoning Staff `itemId` from Enshrouded's `ItemRegistry` + `NpcRegistry` (zero hardcoded IDs) and uses it when rendering empty-slot ghosts for any locked Summoning Staff slot, instead of showing whichever survivor's portrait was selected at lock time.

---

## [0.1.10] - 2026-12-06

### Fixed
- **True root cause of post-restart player backpack lock mismatch (`keen::ecs::SlotSelection` vs `keen::ecs::Equipment`):** `ResolvePersistentSlot` previously queried `keen::ecs::Equipment` (`0x633BFBC9`, visual/impact equipment) when called from UI (`ToggleSlot` / `LookupForUi`), where `+0xA0/+0xA4` held unrelated `equipmentImpacts` bytes instead of `actionbarEntityIds`. That caused UI calls to never filter out the 2 actionbar chunks (saving bottom-row slots as `player:bag8:*`), while inv-action hooks passed the real `SlotSelection` pointer from `getPlayerEquip` (which properly filtered the 2 actionbars and resolved the exact same row as `player:bag6:*`). Switched `ecs::types` to `keen::ecs::SlotSelection` (`0x34BC3E2F`) so UI and inv actions always produce identical player keys (`player:bar0:*`, `player:bar1:*`, `player:bag0..6:*`) before and after restarts.

---

## [0.1.9] - 2026-12-06

### Fixed
- **Post-restart slot lock persistence & phantom-lock bug (client vs. server ECS world key mismatch):** In solo worlds, UI calls (`ToggleSlot`, `LookupForUi`) resolved persistent keys via `worlds_[0]` (client world), while inv-action hooks (`Sort`, `Deposit`, `Refill`, `TransferAll`, `QuickMove`) previously prioritized `worldHint` (server world), which could resolve to a different key on cache miss and poison `runtimeBindings_`. `SlotStore::IsSlotLocked` and `ToggleSlot` now always use the same canonical world order (`worlds_[0]`, `worlds_[1]`, ..., then unseen `worldHint`) and check all active worlds for an existing saved lock so locked slots survive restarts cleanly without phantom locks.
- **Drag-to-lock hitting the drag-source slot instead of the destination slot:** At the end of each frame during an LMB drag, Enshrouded renders the floating dragged-item preview directly under the cursor via `doItemSlot` with `uiState == nullptr` and `params->data` pointing at the drag-source slot, which overwrote `cursorSlot`. `Hook_DoItemSlot` now ignores non-interactive `uiState == nullptr` calls (and refuses to let a duplicate drag-source render overwrite a distinct destination slot), so drag-to-lock targets the exact destination slot under the mouse cursor.
- **Summoning Staff variant matching across NPC targets:** Switching the Summoning Staff's selected survivor/villager swaps its `itemId` in the slot, previously breaking its lock on inv actions. Added `ItemsMatchForLock` using Enshrouded's native `keen::ItemFlag::IsNpc` bit (`0x100` at `ItemInfo + 0x5DC`) across all inv-action hooks so a locked Summoning Staff slot recognizes and pulls back the Summoning Staff regardless of which craftsman, assistant, or villager is currently selected.

---

## [0.1.8] - 2026-12-06

### Fixed
- **Drag-to-lock now accurately hits the destination slot under the cursor:** Enshrouded's `isMouseOver` (`+0x12`) is suppressed on empty slots (`params+0x70`) and `isMouseHovered` (`+0x13`) stays captured on the drag-source slot while LMB is held. Hooked `getUiCursorPos` (`0x1411E19B0`) and added pure geometric rect hit-testing against `ItemSlotResult::rect` (`{x, y, w, h}`) so drag-to-lock always targets the exact slot physically under your mouse cursor (immune to LMB pointer capture and works on empty slots at any resolution or UI scale).

---

## [0.1.7] - 2026-12-06

### Fixed
- **Drag-to-lock now locks the destination slot instead of the drag-source slot:** During an LMB drag, `isMouseHovered` (`+0x13`) remains captured on the drag-source widget while `isMouseOver` (`+0x12`, geometric hit-test `0x1411D5920`) tracks the slot physically under the mouse cursor. `Hook_DoItemSlot` now tracks `mouseOver` and `mouseHovered` separately, preferring `mouseOver` first and refusing to fall back to the captured drag-source slot while dragging.

---

## [0.1.6] - 2026-12-06

### Changed
- **Strictly hover-only middle-click targeting (rolled back selected-slot priority):** Middle-click now acts **only** on the slot under the mouse cursor and completely ignores whichever slot is selected/focused. Keeps drag-to-lock (dragging an item + middle-clicking a hovered slot locks it to the dragged item) and empty-locked-slot clearing on hover.

---

## [0.1.5] - 2026-12-06

### Added
- **Drag-to-lock ("paint" locks):** While holding/dragging an item (LMB click/drag or split-drag), middle-clicking any hovered slot locks that slot to the dragged item (even if the hovered slot is empty), read directly from Enshrouded's `uiState` drag buffer (`+0x144` / `+0x184`).

### Changed
- **Unified middle-click targeting priority** (per-frame snapshot across all rendered slots):
  1. **Dragging an item + hovering a slot** → locks/toggles the hovered slot to the dragged item.
  2. **Hovering an empty locked slot** → immediately clears that hovered slot's lock without needing to select it first.
  3. **Selected/focused slot containing an item** → prioritizes toggling the selected item slot even if the cursor moved off it or onto an unselected slot.
  4. **Hovered slot fallback** → locks/unlocks the hovered slot when no occupied slot is selected (empty unlocked slots remain a safe no-op).

---

## [0.1.4] - 2026-12-06

### Fixed
- **Middle-click now targets the slot under the mouse cursor instead of the selected/focused slot:** `ItemSlotResult+0x10` is Enshrouded's UI focus/selected slot flag (`isFocused`), while `ItemSlotResult+0x13` (`isMouseHovered`, set by `0x140D81C10`) is pure mouse cursor hover. Switched `Hook_DoItemSlot` to use `isMouseHovered || isMouseOver` (`+0x13` / `+0x12`), so hovering any slot (occupied or empty, selected or unselected) and middle-clicking locks/unlocks that exact slot immediately without clicking to select it first.

---

## [0.1.3] - 2026-12-06

### Fixed
- **Sort (`T`) now commits when all unlocked items consolidate into locked slots (including single-stack inventories):** Previously, when pre-sort consolidation moved every unlocked stack into locked slots (e.g., 1 stack in a chest with an empty matching locked slot), vanilla `sortInventory` saw 0 remaining unlocked stacks and jumped to `txRollback` (`0x14041D430`), undoing the move. Added a `sortInventory` rollback call-site hook that calls `txCommit` (`0x140415110`) instead whenever consolidation moved items and no unlocked items remained.

---

## [0.1.2] - 2026-12-06

### Fixed
- **Sort (`T`) now prioritizes filling locked slots first:** Before vanilla sort runs, an atomic pre-sort consolidation pass inside the same inventory transaction pulls matching items from unlocked slots in that container into any empty or partial locked slots reserved for that item (while still skipping player hotbar chunks and leaving manually placed mismatched items untouched). Remaining unlocked items then sort normally around locked slots.

---

## [0.1.1] - 2026-12-06

### Fixed
- **Crash on Transfer All (`Deposit All` / `Take All`) & Quick Move:** Split 8-byte `StatusResult` (used by `transferAll` and `quickMoveActionbarStorage`) from 12-byte `TransferResult` (used by `depositOrRefill` and `addItemToInventory`). Writing `out->count` past the 8-byte return struct previously corrupted the caller's saved `R13` register (`ACCESS_VIOLATION` at `enshrouded.exe+0xEBB4B0`).
- **Chest column-mirroring lock bug & player backpack `runtime:` fallback:** Switched container lookups from `keen::ecs::Inventory` (`0xB19528A9`, 8-slot storage chunk) to `keen::ecs::InventorySetup` (`0xC24DF82A`, container link list with `initialized` flag at `+0x53`), and fixed `getComponent` output buffer size from 8 bytes to 16 bytes (`void* out[2]`). Chest rows now resolve individually (`c0`, `c1`, `c2`, ...) and player slots resolve to persistent `player:barN:...` / `player:bagN:...` keys.
- **Shift+Click backpack -> chest not moving items:** Resolved by the `kInventorySetup` fix in `AddItemToInventoryImpl` (previously returned status `0x15`).
- **Middle-click clearing empty locked slots:** Upgraded hotkey polling from 15.6 ms `GetTickCount64` to high-resolution `QueryPerformanceCounter` (2 ms poll, 120 ms window) + `GetAsyncKeyState` tap-bit (`0x0001`) detection and multi-key alias cleanup in `SlotStore::ToggleSlot`.

### Changed
- **Inv actions prioritize locked slots first:** `Deposit Stacks (R)`, `Refill (F)`, `Quick Stack Stations`, `Deposit All` / `Take All`, `Shift+Click`, and Loot/Pickup/Craft now fill matching locked/reserved slots (empty or partial) before topping off unlocked partial stacks or placing into unlocked empty slots.
- Added [ROADMAP.md](ROADMAP.md) to track future feature ideas (including modifier-key row/column/whole-inventory locking).

---

## [0.1.0] - 2026-12-06

### Added
- **Standalone proxy architecture (`powrprof.dll`):** Loader-free Windows x64 proxy forwarding all 137 exports of `System32\powrprof.dll` via lazy-loading x64 MASM tail-jump stubs (`core/proxy/`), statically linked MSVC runtime (`/MT`), background-thread initialization (Loader-Lock-safe), clash-free with Cross-Base Storage (`dinput8.dll`) and EML (`dbghelp.dll`).
- **Reusable `core/` library:** AOB pattern scanner (`scanner`), MinHook detours & call-site redirection (`hooks`), ECS helpers (`ecs`), INI config (`config`), hotkey tracker (`input`), logger (`log`), and modular registry (`module_registry`).
- **Vortex-safe & save-safe storage:** Auto-generates `EnshroudedQoL.ini`, `slot_locks.json`, and `EnshroudedQoL.log` under `%LOCALAPPDATA%\EnshroudedQoL\` (with optional portable `<dll_dir>\EnshroudedQoL\` override); never modifies game saves.
- **First feature module (`slot_lock`):**
  - Hover any slot + hotkey (`MBUTTON` default, INI-configurable) to pin an item type to that slot across chests, magic chests, backpack, hotbar, and production stations.
  - Native faded ghost item icon (`ghost_opacity=0.35`, no lock icon clutter) rendered via `doItemSlotMainContent` when a locked slot hits 0.
  - Sort ignores locked slots (neither moved nor overwritten).
  - Deposit Stacks (`R`), Quick Stack Stations, and Refill (`F`) fill matching empty reserved slots and protect locked player backpack/hotbar slots.
  - Automated inv actions block mismatched items from entering locked slots while allowing manual drag-and-drop without erasing the reservation.
- **Offline verification tooling (`tools/verify_patterns.py`):** Verifies all 23 top-level AOB patterns and 8 call-site patterns uniquely against `enshrouded.exe`.
