#include "modules/slot_lock/slot_lock_module.h"
#include "modules/slot_lock/slot_store.h"

#include "core/config.h"
#include "core/ecs.h"
#include "core/input.h"
#include "core/log.h"

#include <windows.h>
#include <algorithm>

namespace eqol::slot_lock {

// Defined in slot_hooks.cpp
bool InstallSlotLockHooks(const input::Hotkey& hotkey);

namespace {
SlotLockConfig g_cfg{};
} // namespace

const SlotLockConfig& GetConfig() { return g_cfg; }

bool SlotLockModule::Init() {
    if (!ecs::IsReady()) {
        log::Error("SlotLock: ECS core not ready, cannot initialize");
        return false;
    }

    g_cfg.ghostOpacity         = std::clamp(config::GetFloat("slot_lock", "ghost_opacity", 0.35f), 0.0f, 0.95f);
    g_cfg.protectPlayerSlots   = config::GetBool("slot_lock", "protect_player_slots", true);
    g_cfg.depositEmptyReserved = config::GetBool("slot_lock", "deposit_empty_reserved", true);
    g_cfg.refillEmptyReserved  = config::GetBool("slot_lock", "refill_empty_reserved", true);
    g_cfg.blockMismatchedAuto  = config::GetBool("slot_lock", "block_mismatched_auto", true);

    std::string hkSpec = config::GetString("slot_lock", "hotkey", "MBUTTON");
    input::Hotkey fallback{VK_MBUTTON, false, false, false};
    input::Hotkey hotkey = input::ParseHotkey(hkSpec, fallback);

    log::Info(
        "SlotLock config: hotkey=%s ghost_opacity=%.2f protect_player=%d deposit_empty=%d refill_empty=%d block_mismatch=%d",
        input::FormatHotkey(hotkey).c_str(),
        g_cfg.ghostOpacity,
        g_cfg.protectPlayerSlots ? 1 : 0,
        g_cfg.depositEmptyReserved ? 1 : 0,
        g_cfg.refillEmptyReserved ? 1 : 0,
        g_cfg.blockMismatchedAuto ? 1 : 0
    );

    const std::wstring storePath = config::GetDataDir() + L"\\slot_locks.json";
    SlotStore::Instance().Load(storePath);

    return InstallSlotLockHooks(hotkey);
}

void SlotLockModule::Shutdown() {
    SlotStore::Instance().Save();
}

} // namespace eqol::slot_lock
