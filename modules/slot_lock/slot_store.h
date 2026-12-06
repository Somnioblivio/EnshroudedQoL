#pragma once

#include <windows.h>
#include <cstdint>
#include <string>
#include <unordered_map>

namespace eqol::slot_lock {

struct RuntimeLockInfo {
    uint32_t pinnedItemId = 0; // 0 = not locked
    bool isPlayerSlot = false;
    std::string persistentKey;
};

struct ToggleResult {
    bool changed = false;
    bool nowLocked = false;
    uint32_t pinnedItemId = 0;
    std::string persistentKey;
};

inline uint64_t PackSlotKey(uint32_t chunkEntityId, uint8_t slotIndex) {
    return (static_cast<uint64_t>(slotIndex) << 32) | static_cast<uint64_t>(chunkEntityId);
}

class SlotStore {
public:
    static SlotStore& Instance();

    bool Load(const std::wstring& jsonPath);
    bool Save();

    // Tracks live ECS world pointers so UI and server threads can resolve persistent keys.
    void RegisterWorld(uint8_t* world);

    // Resolves (chunkEntityId, slotIndex) to a persistent key if not yet cached, and checks lock state.
    bool IsSlotLocked(
        uint8_t* worldHint,
        uint32_t chunkEntityId,
        uint8_t slotIndex,
        uint32_t* outPinnedItemId = nullptr,
        bool* outIsPlayer = nullptr,
        const void* playerEquipOpt = nullptr
    );

    // Fast UI-thread lookup (uses runtime cache, attempts world resolution on miss).
    bool LookupForUi(uint32_t chunkEntityId, uint8_t slotIndex, uint32_t& outPinnedItemId);

    // Toggles lock on hovered slot:
    // - If already locked: unlocks it (even if currently empty or holding a manually placed item).
    // - If unlocked and currentItemId != 0: pins currentItemId to this slot.
    ToggleResult ToggleSlot(uint32_t chunkEntityId, uint8_t slotIndex, uint32_t currentItemId);

    // Clears volatile runtime chunk->persistent cache (e.g. when world changes).
    void ClearRuntimeCache();

    size_t GetPersistentCount() const;

private:
    SlotStore() = default;

    bool TryResolveSlotLocked(
        uint8_t* worldHint,
        uint32_t chunkEntityId,
        uint8_t slotIndex,
        const void* playerEquipOpt,
        std::string& outKey,
        bool& outIsPlayer
    );

    bool SaveUnlocked();

    mutable SRWLOCK lock_ = SRWLOCK_INIT;
    std::wstring filePath_;

    // Persistent map saved to slot_locks.json: persistentKey -> pinnedItemId.
    std::unordered_map<std::string, uint32_t> persistentLocks_;

    // Runtime cache: PackSlotKey(chunkEntityId, slotIndex) -> { persistentKey, isPlayer }.
    struct CachedBinding {
        std::string persistentKey;
        bool isPlayer = false;
    };
    std::unordered_map<uint64_t, CachedBinding> runtimeBindings_;

    // Recently observed active ECS world pointers (client + local server).
    static constexpr size_t kMaxWorlds = 4;
    uint8_t* worlds_[kMaxWorlds]{};
};

} // namespace eqol::slot_lock
