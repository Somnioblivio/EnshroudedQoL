#include "core/ecs.h"
#include "core/log.h"
#include "core/scanner.h"

#include <windows.h>
#include <cstdio>
#include <cstring>

namespace eqol::ecs {

namespace {

using ComponentFn = void** (*)(void** result, uint8_t* world, uint32_t typeHash, uint32_t entityId);
using IsPlayerEquipFn = bool (*)(const void* equip);

// Verified from cross-base-storage & Enshrouded 1.0.2.x (0x1409B9890).
constexpr const char* kComponentFnPattern =
    "48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 20 48 8D BA ?? ?? ?? ?? "
    "44 89 44 24 40 48 8B F1 48 8D 54 24 40 48 8B 0F 41 8B D9 48 81 C1 88 00 00 00";
constexpr size_t kStorageOffsetDispAt = 18;
constexpr size_t kContextStorageOffset = 0x30;

// Verified at 0x140EC0BC0: checks equip && equip->actionbar0 != 0.
constexpr const char* kIsPlayerEquipPattern =
    "48 85 C9 75 03 32 C0 C3 83 B9 A0 00 00 00 00 0F 95 C0 C3";

ComponentFn g_getComponent = nullptr;
IsPlayerEquipFn g_isPlayerEquip = nullptr;
uint32_t g_storageOffset = 0;

void* SafeGetComponentImpl(uint8_t* world, uint32_t typeHash, uint32_t entityId) {
    if (!g_getComponent || !world || entityId == 0) return nullptr;
    // getComponent writes 16 bytes (pointer + metadata) into result[0..1].
    void* out[2] = {nullptr, nullptr};
    __try {
        void** res = g_getComponent(out, world, typeHash, entityId);
        return res ? res[0] : nullptr;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return nullptr;
    }
}

uint8_t* SafeWorldFromTxImpl(void* tx) {
    if (!tx || g_storageOffset == 0) return nullptr;
    __try {
        uint8_t* ctxPtr = *reinterpret_cast<uint8_t**>(tx);
        if (!ctxPtr) return nullptr;
        uint8_t* worldCtx = *reinterpret_cast<uint8_t**>(ctxPtr);
        if (!worldCtx) return nullptr;
        uint8_t* storage = *reinterpret_cast<uint8_t**>(worldCtx + kContextStorageOffset);
        if (!storage) return nullptr;
        return storage - g_storageOffset;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return nullptr;
    }
}

bool SafeReadPlayerEquipBars(const void* equip, uint32_t& outBar0, uint32_t& outBar1) {
    if (!equip || !g_isPlayerEquip) return false;
    __try {
        if (!g_isPlayerEquip(equip)) return false;
        const auto* bytes = static_cast<const uint8_t*>(equip);
        std::memcpy(&outBar0, bytes + 0xA0, sizeof(outBar0));
        std::memcpy(&outBar1, bytes + 0xA4, sizeof(outBar1));
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

bool SafeReadWorldTransform(const WorldTransform* tr, int64_t& outX, int64_t& outY, int64_t& outZ) {
    if (!tr) return false;
    __try {
        outX = tr->x;
        outY = tr->y;
        outZ = tr->z;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

void CollectChunksRecursive(uint8_t* world, uint32_t entityId, std::vector<uint32_t>& out, int depth) {
    if (depth > 8 || entityId == 0 || out.size() >= 64) return;
    auto* inv = static_cast<const InventoryComponent*>(SafeGetComponentImpl(world, types::kInventorySetup, entityId));
    if (!inv || (depth == 0 && !inv->initialized)) return;

    for (int i = 0; i < 16; ++i) {
        uint32_t linkId = inv->linkEntityIds[i];
        if (linkId == 0) break;
        uint8_t linkType = inv->linkTypes[i];
        if (linkType == 5) {
            CollectChunksRecursive(world, linkId, out, depth + 1);
        } else if (linkType == 4) {
            out.push_back(linkId);
        }
    }
}

} // namespace

bool Init() {
    uint8_t* compAddr = scanner::FindUniqueInText(kComponentFnPattern);
    if (!compAddr) {
        log::Error("ECS: getComponent pattern not found uniquely");
        return false;
    }

    uint8_t* isPlayerAddr = scanner::FindUniqueInText(kIsPlayerEquipPattern);
    if (!isPlayerAddr) {
        log::Error("ECS: isPlayerEquipment pattern not found uniquely");
        return false;
    }

    g_getComponent = reinterpret_cast<ComponentFn>(compAddr);
    g_isPlayerEquip = reinterpret_cast<IsPlayerEquipFn>(isPlayerAddr);
    std::memcpy(&g_storageOffset, compAddr + kStorageOffsetDispAt, sizeof(g_storageOffset));

    const auto& mod = scanner::GetMainModule();
    log::Info(
        "ECS ready: getComponent=+0x%llx storageOffset=0x%x isPlayerEquip=+0x%llx",
        static_cast<unsigned long long>(compAddr - mod.imageBase),
        g_storageOffset,
        static_cast<unsigned long long>(isPlayerAddr - mod.imageBase)
    );
    return true;
}

bool IsReady() { return g_getComponent != nullptr && g_storageOffset != 0; }
uint32_t GetStorageOffset() { return g_storageOffset; }

void* GetComponent(uint8_t* world, uint32_t typeHash, uint32_t entityId) {
    return SafeGetComponentImpl(world, typeHash, entityId);
}

uint8_t* WorldFromTx(void* tx) {
    return SafeWorldFromTxImpl(tx);
}

uint32_t ResolveOwnerEntity(uint8_t* world, uint32_t chunkEntityId) {
    if (!world || chunkEntityId == 0) return 0;
    uint32_t current = chunkEntityId;
    for (int hops = 0; hops < 16; ++hops) {
        auto* ownerPtr = static_cast<const uint32_t*>(SafeGetComponentImpl(world, types::kOwnerRelationship, current));
        if (!ownerPtr || *ownerPtr == 0 || *ownerPtr == current) {
            break;
        }
        current = *ownerPtr;
    }
    return current;
}

std::vector<uint32_t> CollectChunkEntityIds(uint8_t* world, uint32_t ownerEntityId) {
    std::vector<uint32_t> chunks;
    if (!world || ownerEntityId == 0) return chunks;
    CollectChunksRecursive(world, ownerEntityId, chunks, 0);
    return chunks;
}

ResolvedSlotIdentity ResolvePersistentSlot(
    uint8_t* world,
    uint32_t chunkEntityId,
    uint8_t slotIndex,
    const void* playerEquipmentOpt
) {
    ResolvedSlotIdentity res{};
    if (!world || chunkEntityId == 0 || slotIndex >= 8) return res;

    uint32_t owner = ResolveOwnerEntity(world, chunkEntityId);
    if (owner == 0) return res;
    res.ownerEntityId = owner;

    // Check if owner is a player via SlotSelection component (actionbarEntityIds at +0xA0/+0xA4).
    const void* equip = playerEquipmentOpt;
    if (!equip) {
        equip = SafeGetComponentImpl(world, types::kSlotSelection, owner);
    }

    uint32_t bar0 = 0;
    uint32_t bar1 = 0;
    bool isPlayer = SafeReadPlayerEquipBars(equip, bar0, bar1);

    res.isPlayer = isPlayer;
    if (isPlayer) {
        char buf[64];
        if (chunkEntityId == bar0) {
            std::snprintf(buf, sizeof(buf), "player:bar0:%u", static_cast<unsigned>(slotIndex));
            res.persistentKey = buf;
            res.valid = true;
            return res;
        }
        if (chunkEntityId == bar1) {
            std::snprintf(buf, sizeof(buf), "player:bar1:%u", static_cast<unsigned>(slotIndex));
            res.persistentKey = buf;
            res.valid = true;
            return res;
        }
        // Backpack / extender chunk: index among non-actionbar chunks.
        auto chunks = CollectChunkEntityIds(world, owner);
        int bagIdx = 0;
        for (uint32_t cid : chunks) {
            if (cid == bar0 || cid == bar1) continue;
            if (cid == chunkEntityId) {
                std::snprintf(buf, sizeof(buf), "player:bag%d:%u", bagIdx, static_cast<unsigned>(slotIndex));
                res.persistentKey = buf;
                res.valid = true;
                return res;
            }
            ++bagIdx;
        }
        return res;
    }

    // Non-player container (Chest, Magic Chest, Production Station):
    // Key by exact integer world transform coordinates + deterministic chunk index + slotIndex.
    const auto* tr = static_cast<const WorldTransform*>(
        SafeGetComponentImpl(world, types::kCurrentTransform, owner)
    );
    if (!tr) {
        tr = static_cast<const WorldTransform*>(
            SafeGetComponentImpl(world, types::kStaticTransform, owner)
        );
    }
    if (!tr) return res;

    int64_t x = 0, y = 0, z = 0;
    if (!SafeReadWorldTransform(tr, x, y, z)) {
        return res;
    }

    auto chunks = CollectChunkEntityIds(world, owner);
    int chunkIdx = -1;
    for (size_t i = 0; i < chunks.size(); ++i) {
        if (chunks[i] == chunkEntityId) {
            chunkIdx = static_cast<int>(i);
            break;
        }
    }
    if (chunkIdx < 0) return res;

    char buf[128];
    std::snprintf(
        buf, sizeof(buf),
        "world:%lld,%lld,%lld:c%d:%u",
        static_cast<long long>(x),
        static_cast<long long>(y),
        static_cast<long long>(z),
        chunkIdx,
        static_cast<unsigned>(slotIndex)
    );
    res.persistentKey = buf;
    res.valid = true;
    return res;
}

} // namespace eqol::ecs
