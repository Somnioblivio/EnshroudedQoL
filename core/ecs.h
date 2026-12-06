#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace eqol::ecs {

constexpr uint32_t Fnv1a32(const char* s) {
    uint32_t h = 2166136261u;
    while (*s) {
        h ^= static_cast<uint8_t>(*s++);
        h *= 16777619u;
    }
    return h;
}

// Verified Enshrouded 1.0.2.x keen::ecs component type hashes (FNV-1a 32-bit).
namespace types {
constexpr uint32_t kInventorySlots      = Fnv1a32("keen::ecs::Inventory");           // 0xB19528A9 (8-slot chunk, 0x60 bytes)
constexpr uint32_t kInventorySetup      = Fnv1a32("keen::ecs::InventorySetup");      // 0xC24DF82A (container links, 0x54 bytes)
constexpr uint32_t kInventoryEmptyState = Fnv1a32("keen::ecs::InventoryEmptyState"); // 0x37C4CFE7
constexpr uint32_t kOwnerRelationship   = Fnv1a32("keen::ecs::OwnerRelationship");   // 0xD7361788
constexpr uint32_t kCurrentTransform    = Fnv1a32("keen::ecs::CurrentTransform");    // 0x027AC564
constexpr uint32_t kStaticTransform     = Fnv1a32("keen::ecs::StaticTransform");     // 0x5458E4A3
constexpr uint32_t kSlotSelection       = Fnv1a32("keen::ecs::SlotSelection");       // 0x34BC3E2F (actionbarEntityIds at +0xA0)
} // namespace types

// Matches keen::ecs::InventorySetup layout verified in getSlotLinks (0x140EA8E10) & depositOrRefill (0x140418F70).
#pragma pack(push, 1)
struct InventoryComponent {
    uint32_t linkEntityIds[16]; // +0x00 (0 terminates)
    uint8_t  linkTypes[16];     // +0x40 (4 = 8-slot storage chunk, 5 = nested Inventory)
    uint8_t  pad[3];            // +0x50
    uint8_t  initialized;       // +0x53
};

struct WorldTransform {
    int64_t x; // +0x00 fixed-point world coordinate
    int64_t y; // +0x08
    int64_t z; // +0x10
};
#pragma pack(pop)

struct ResolvedSlotIdentity {
    bool valid = false;
    bool isPlayer = false;
    uint32_t ownerEntityId = 0;
    std::string persistentKey; // e.g. "player:bar0:3", "player:bag1:5", "world:1234,5678,90:c0:2"
};

bool Init();
bool IsReady();

// Low-level ECS world accessors (SEH-guarded).
void* GetComponent(uint8_t* world, uint32_t typeHash, uint32_t entityId);
uint8_t* WorldFromTx(void* tx);
uint32_t GetStorageOffset();

// Walks OwnerRelationship chain from a chunkEntityId to its root container entity.
uint32_t ResolveOwnerEntity(uint8_t* world, uint32_t chunkEntityId);

// Recursively flattens an Inventory component's type-4 chunk entity IDs in deterministic order.
std::vector<uint32_t> CollectChunkEntityIds(uint8_t* world, uint32_t ownerEntityId);

// Resolves a runtime (chunkEntityId, slotIndex) into a save-safe persistent key.
ResolvedSlotIdentity ResolvePersistentSlot(
    uint8_t* world,
    uint32_t chunkEntityId,
    uint8_t slotIndex,
    const void* playerEquipmentOpt = nullptr
);

} // namespace eqol::ecs
