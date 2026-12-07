# EnshroudedQoL — Future Features & Roadmap

> Ideas logged here are tracked for future modules and enhancements. No code action is taken until approved.

---

## Inventory / Slot Lock (`slot_lock`)
- **Batch Lock Modifiers** — *Difficulty: Low–Medium*
  - Hold a modifier key + lock hotkey (`MBUTTON`) while hovering an occupied slot to lock/unlock an entire **row**, **column**, or **whole container/inventory** to that same item type (inspired by the early column-mirroring bug!).
- **Multi-world / Character Scoping** — *Difficulty: Low–Medium*
  - Namespace `slot_locks.json` per world/character ID for players with multiple saves or multiplayer characters.

---

## UI QoL
- **Collapsible Crafting Sections** *(Crafting UI — 100% client-side, works on dedicated servers)* — *Difficulty: Medium*
  - Add collapse/expand toggles on category headers inside all crafting menus (manual crafting, workbenches, all NPC craftspeople, production stations) and persist collapsed states to JSON.
  - *Scope note:* Requires hooking the crafting list layout/header renderer so clicking a category header toggles visibility of its child recipe rows (and skips rendering collapsed rows cleanly).
- **Favorite Crafting Recipes** *(Crafting UI — 100% client-side, works on dedicated servers)* — *Difficulty: Medium*
  - Mark recipes as favorites for fast repeat crafting; persisted externally to JSON.
  - *Design notes:* A/B candidate between a dedicated top **"Favorites"** category (current frontrunner) vs. a colored border/highlight on favorited items (could even expose both via INI). Tentative control: hover + modifier + left-click (configurable).
- **Hide Crafting Recipes (with "Show All / Default View" Toggle)** *(Crafting UI — 100% client-side, works on dedicated servers)* — *Difficulty: Low–Medium* *(especially once the crafting list hook exists)*
  - Hide obsolete/unwanted recipes across all crafting interfaces (e.g., hiding Shroud Cores in the Alchemist once no longer needed), persisted to JSON, plus a quick toggle to temporarily view the full default list without losing hidden statuses (so hidden recipes can be crafted or unhidden on demand).
  - *Design notes:* Tentative control: hover + modifier + right-click (configurable); when "Show All" is active, hidden recipes render dimmed/marked for easy unhiding.
- **Sort Craftable Recipes to Top** *(Crafting UI — 100% client-side, works on dedicated servers)* — *Difficulty: Low–Medium*
  - Toggleable option inside the crafting menu to push all recipes you currently have the materials to craft to the top of crafting menus so you don't have to scroll past greyed-out recipes.
  - *Scope note:* Enshrouded's crafting UI already computes a `canCraft` flag per recipe (checking your bag + nearby Magic Chests) to dim uncraftable rows; clarify later whether "on your person" means strictly backpack-only or matches Enshrouded's native bag + Magic Chest check.
- **Native Crafting Filter / Toggle Bar** *(Crafting UI — 100% client-side, works on dedicated servers)* — *Difficulty: Medium*
  - Inject a compact native-styled option strip into crafting screens (matching Enshrouded's own font, buttons, checkboxes, and UI scaling) to hold toggles like **Craftable First**, **Show Hidden**, and **Collapse/Expand All**.
  - *Scope note:* Enshrouded uses an immediate-mode native widget system (`doItemSlot`, `TextWidget`, buttons/checkboxes), so resolving a few native UI primitives once into `core/` lets all future UI QoL modules draw clean native controls without needing an external overlay.

---

## Multiplayer / Server
- **Dedicated Server / Co-op Support** — *Difficulty: Medium–High*
  - Server-side DLL (`steam_api64.dll` proxy for Linux/Wine hosts like DatHost, or standalone `powrprof.dll` on Windows) + in-band sync over Enshrouded's native game connection (zero extra ports) + per-player character scoping.

---

## Game QoL
- *(None logged yet.)*

---

## Utility
- *(None logged yet.)*
