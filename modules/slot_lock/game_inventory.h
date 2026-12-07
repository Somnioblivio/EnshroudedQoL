#pragma once

#include <cstdint>
#include <cstring>

namespace eqol::slot_lock {

// 64-bit SlotId used across Enshrouded UI & server transactions (verified at 0x140EA0490).
inline uint64_t MakeSlotId(uint32_t chunkEntityId, uint8_t slotIndex) {
    uint64_t v = 0;
    v |= static_cast<uint64_t>(chunkEntityId);
    v |= (static_cast<uint64_t>(slotIndex) << 32);
    return v;
}

inline uint32_t SlotIdChunk(uint64_t slotId) {
    return static_cast<uint32_t>(slotId & 0xFFFFFFFFu);
}

inline uint8_t SlotIdIndex(uint64_t slotId) {
    return static_cast<uint8_t>((slotId >> 32) & 0xFFu);
}

inline bool SlotIdIsNull(uint64_t slotId) {
    return SlotIdChunk(slotId) == 0 && SlotIdIndex(slotId) == 0;
}

// 12-byte inventory slot entry inside each 8-slot storage chunk.
#pragma pack(push, 1)
struct SlotEntry {
    uint32_t itemId; // +0x00 (0 = empty)
    uint32_t amount; // +0x04 (0 = empty)
    uint32_t pide;   // +0x08 (persistent item data entity; 0 for normal stackables)
};
static_assert(sizeof(SlotEntry) == 12, "SlotEntry must be 12 bytes");

struct ChunkRef {
    SlotEntry* slots;       // +0x00 pointer to 8 SlotEntry elements
    uint32_t chunkEntityId; // +0x08
    uint32_t pad;           // +0x0C
};
static_assert(sizeof(ChunkRef) == 16, "ChunkRef must be 16 bytes");

// Matches Keen's SmallDynamicArray<ChunkRef, N> header expected by collectInventoryChunks / collectSortedChunks.
struct ChunkArray64 {
    ChunkRef* data = inlineBuf; // +0x00
    uint64_t count = 0;         // +0x08
    uint64_t capacity = 64;     // +0x10
    void* growFn = nullptr;     // +0x18 (never called when capacity=64)
    void* allocator = nullptr;  // +0x20
    ChunkRef inlineBuf[64]{};   // +0x28
};

// 8-byte result returned by transferAll (0x1404196F0) and quickMoveActionbarStorage (0x140418B30).
struct StatusResult {
    uint8_t status = 0; // +0x00 (0 = ok)
    uint8_t pad[3]{};   // +0x01..0x03
    uint32_t unk4 = 0;  // +0x04..0x07
};
static_assert(sizeof(StatusResult) == 8, "StatusResult must be 8 bytes");

// 12-byte result returned by depositOrRefill (0x140418F70), addItemToInventory (0x14041C630),
// transferSlotToSlot (0x140419C90), and transferStackToInventory (0x14041A450).
struct TransferResult {
    uint8_t status = 0; // +0x00 (0 = ok)
    uint8_t pad[3]{};   // +0x01..0x03
    uint32_t unk4 = 0;  // +0x04..0x07
    uint32_t count = 0; // +0x08..0x0B
};
static_assert(sizeof(TransferResult) == 12, "TransferResult must be 12 bytes");

struct TakeStackResult {
    uint8_t status = 0; // +0x00 (0 = ok)
    uint8_t pad[7]{};
    uint32_t itemId = 0; // +0x08
    uint32_t pide = 0;   // +0x0C
    uint32_t amount = 0; // +0x10
    uint8_t tookAll = 0; // +0x14
    uint8_t pad2[3]{};
};

struct PutSlotResult {
    uint8_t status = 0; // +0x00 (0 = ok)
    uint8_t pad[7]{};
    uint32_t remaining = 0; // +0x08
    uint32_t pad2 = 0;
};

struct GetSlotPtrResult {
    uint8_t status = 0; // +0x00 (0 = ok)
    uint8_t pad[7]{};
    SlotEntry* entry = nullptr; // +0x08
};

// Matches ItemSlotData passed to doItemSlot / doItemSlotMainContent (0x48 bytes).
struct ItemSlotData {
    uint32_t chunkEntityId; // +0x00
    uint8_t  slotIndex;     // +0x04
    uint8_t  pad5[3];       // +0x05
    uint32_t itemId;        // +0x08
    uint32_t pide;          // +0x0C
    uint32_t amount;        // +0x10
    uint8_t  rest[0x34];    // +0x14..0x47
};
static_assert(sizeof(ItemSlotData) == 0x48, "ItemSlotData must be 0x48 bytes");

// Matches doItemSlot / doItemSlotMainContent slotParams struct (at least 0xA0 bytes).
struct SlotParams {
    ItemSlotData* data;     // +0x00
    uint8_t  pad08[0x7D];   // +0x08..0x84
    uint8_t  showDurability;// +0x85
    uint8_t  showCount;     // +0x86
    uint8_t  showZeroCount; // +0x87
    uint8_t  pad88[0x08];   // +0x88..0x8F
    float    opacity;       // +0x90
    uint8_t  tail[0x2C];    // +0x94..0xBF
};

// Return value of doItemSlot (0x20 bytes, verified in doItemSlot 0x140C0F870).
struct ItemSlotResult {
    float    rect[4];        // +0x00 {x, y, w, h}
    uint8_t  isFocused;      // +0x10 ([rsp+48h]) active UI focus / selected slot
    uint8_t  pad11;          // +0x11 ([rsp+49h])
    uint8_t  isMouseOver;    // +0x12 ([rsp+4Ah]) cursor hit-test (gated by non-empty flag)
    uint8_t  isMouseHovered; // +0x13 ([rsp+4Bh]) pure mouse cursor hover (works on empty & unselected slots!)
    uint8_t  flags[12];      // +0x14..0x1F
};
#pragma pack(pop)

// Function pointer typedefs for Enshrouded 1.0.2.x inventory & UI functions.
using DoItemSlotFn = ItemSlotResult* (*)(ItemSlotResult* out, SlotParams* params, void* arg3, void* uiState);
using DoItemSlotMainContentFn = void (*)(SlotParams* params, void* visualState, void* displayInfo);
using GetUiCursorPosFn = float* (*)(float* outPos, void* widget);

using SortInventoryFn = void (*)(void* worldCtx, void* actionCtx);
using TakeItemStackFn = TakeStackResult* (*)(TakeStackResult* out, void* tx, uint64_t slotId, uint32_t mode, uint8_t flag);
using MakeSlotKeyFn = uint64_t (*)(uint32_t chunkEntityId, uint8_t slotIndex);
using TxFinishFn = void (*)(void* tx);

using DepositOrRefillFn = TransferResult* (*)(
    TransferResult* out, void* tx, uint32_t targetEntityId, uint32_t sourceEntityId, void* depositedSet
);
using TransferAllFn = StatusResult* (*)(
    StatusResult* out, void* tx, uint32_t sourceEntityId, uint32_t targetEntityId, uint32_t mode, uint8_t includeActionbar
);
using AddItemToInventoryFn = TransferResult* (*)(
    TransferResult* out, void* tx, uint32_t targetEntityId, uint32_t itemId, uint32_t pide, uint32_t amount, uint8_t allowActionbar
);
using QuickMoveActionbarStorageFn = StatusResult* (*)(
    StatusResult* out, void* tx, uint32_t targetEntityId, uint64_t sourceSlotId, uint8_t toActionbar
);

using TransferSlotToSlotFn = TransferResult* (*)(
    TransferResult* out, void* tx, uint64_t targetSlotId, uint64_t sourceSlotId, uint32_t mode
);
using CollectChunksFn = uint64_t (*)(void* chunkArray, void* tx, void* inventoryComp);
using CollectSortedChunksFn = void (*)(void* chunkArray, void* tx, void* inventoryComp, const void* itemInfo, const void* equip);
using PutItemInSlotFn = PutSlotResult* (*)(
    PutSlotResult* out, void* tx, uint64_t slotId, const void* itemInfo, uint32_t pide, uint32_t amount
);
using GetSlotPtrFn = GetSlotPtrResult* (*)(GetSlotPtrResult* out, void* tx, uint64_t slotId);
using GetItemInfoFn = const void* (*)(uint32_t itemId, void* itemRegistry);
using IsSlotEmptyFn = bool (*)(const SlotEntry* entry, void* itemRegistry);
using GetPlayerEquipFn = const void* (*)(void* worldCtx, void* equipStorage, uint32_t entityId);
using IsPlayerEquipFn = bool (*)(const void* equip);
using IsSlotProtectedFn = bool (*)(uint64_t slotId, const void* equip);
using TxAddDepositedFn = void (*)(void* depositedSet, const void* itemInfo);
using TxInsertOverflowFn = void* (*)(void* overflowSet, uint16_t* outInserted, const void* itemInfo);
struct NpcSpan {
    const uint8_t* data;
    uint64_t count;
};
using GetNpcSpanFn = NpcSpan* (*)(NpcSpan* out, const void* npcRegistry);
using FindSpecialSlotFn = uint64_t (*)(void* tx, void* chunkSpan, uint32_t targetEntityId, const void* itemInfo, uint8_t flags);
using ResolveItemCategoryFn = uint8_t (*)(uint8_t itemType);
using TransferStackToInventoryFn = TransferResult* (*)(
    TransferResult* out, void* tx, uint64_t sourceSlotId, uint32_t targetEntityId,
    const void* takenStack, uint32_t mode, uint8_t allowActionbar
);
using TakeItemAmountFn = TakeStackResult* (*)(
    TakeStackResult* out, void* tx, uint64_t slotId, uint32_t amount, uint8_t flag
);
using GetSlotTransferAmountFn = void* (*)(void* outRange, const SlotEntry* entry);
using GetComponentFn = void** (*)(void** result, uint8_t* world, uint32_t typeHash, uint32_t entityId);

struct GameFunctions {
    // Primary hook targets
    uint8_t* doItemSlot = nullptr;
    uint8_t* doItemSlotMainContent = nullptr;
    uint8_t* getUiCursorPos = nullptr;
    uint8_t* sortInventory = nullptr;
    uint8_t* sortTakeCallSite = nullptr;
    uint8_t* sortPutSlotKeyCallSite = nullptr;
    uint8_t* sortRollbackCallSite = nullptr;
    uint8_t* depositOrRefill = nullptr;
    uint8_t* transferAll = nullptr;
    uint8_t* addItemToInventory = nullptr;
    uint8_t* quickMoveActionbarStorage = nullptr;
    uint8_t* getComponent = nullptr;

    // Resolved internal game helpers called by our hooks
    CollectChunksFn collectChunks = nullptr;
    CollectSortedChunksFn collectSortedChunks = nullptr;
    TransferSlotToSlotFn transferSlotToSlot = nullptr;
    PutItemInSlotFn putItemInSlot = nullptr;
    GetSlotPtrFn getSlotPtr = nullptr;
    GetSlotPtrFn getSlotPtrConst = nullptr;
    GetItemInfoFn getItemInfo = nullptr;
    IsSlotEmptyFn isSlotEmpty = nullptr;
    GetPlayerEquipFn getPlayerEquip = nullptr;
    IsPlayerEquipFn isPlayerEquip = nullptr;
    IsSlotProtectedFn isSlotProtectedDeposit = nullptr;
    IsSlotProtectedFn isSlotProtectedTransferAll = nullptr;
    TxAddDepositedFn txAddDeposited = nullptr;
    TxInsertOverflowFn txInsertOverflow = nullptr;
    GetNpcSpanFn getNpcSpan = nullptr;
    FindSpecialSlotFn findSpecialSlot = nullptr;
    ResolveItemCategoryFn resolveItemCategory = nullptr;
    TransferStackToInventoryFn transferStackToInventory = nullptr;
    TakeItemAmountFn takeItemAmount = nullptr;
    GetSlotTransferAmountFn getSlotTransferAmount = nullptr;
    TakeItemStackFn takeItemStack = nullptr;
    MakeSlotKeyFn makeSlotKey = nullptr;
    TxFinishFn txCommit = nullptr;

    // UI/global context pointers for ItemRegistry & NpcRegistry lookup (extracted from code)
    uint8_t** globalGameCtxPtr = nullptr;
    uint32_t worldItemRegistryOffset = 0;
    uint32_t worldNpcRegistryOffset = 0;
};

bool ResolveGameFunctions(GameFunctions& out);

// Convenience helpers reading verified fields of ItemInfo and InventoryTx.
inline uint32_t ItemInfoId(const void* itemInfo) {
    return itemInfo ? *reinterpret_cast<const uint32_t*>(itemInfo) : 0;
}

inline uint16_t ItemInfoMaxStack(const void* itemInfo) {
    return itemInfo ? *reinterpret_cast<const uint16_t*>(static_cast<const uint8_t*>(itemInfo) + 0x14) : 1;
}

inline uint8_t ItemInfoCategory(const void* itemInfo) {
    return itemInfo ? *(static_cast<const uint8_t*>(itemInfo) + 0xCC) : 0;
}

inline uint32_t ItemInfoFlags(const void* itemInfo) {
    return itemInfo ? *reinterpret_cast<const uint32_t*>(static_cast<const uint8_t*>(itemInfo) + 0x5DC) : 0;
}

inline bool ItemInfoIsNonStackableFlag(const void* itemInfo) {
    return (ItemInfoFlags(itemInfo) & 0x00000002u) != 0; // keen::ItemFlag::HasPIDE (bit 1)
}

inline bool ItemInfoIsNpcSummoner(const void* itemInfo) {
    return (ItemInfoFlags(itemInfo) & 0x00000100u) != 0; // keen::ItemFlag::IsNpc (bit 8)
}

// Enshrouded's 5 mode-switching tools swap itemId when changing shape, AoE size, logic mode,
// or NPC target, while preserving their dedicated keen::ItemFlag bit (verified at 0x1404933B0):
//   bit 3 (0x008): IsBlueprint               (Construction Hammer)
//   bit 4 (0x010): IsBuildingOvergrowthTool  (Overgrowth Tool)
//   bit 5 (0x020): IsBuildingDecayTool       (Decay Tool)
//   bit 6 (0x040): IsBuildingScrewdriverTool (Logic / Screwdriver Tool)
//   bit 8 (0x100): IsNpc                     (Summoning Staff)
// (Bit 7 IsTerraformer is intentionally excluded so distinct Rake tiers stay separate.)
inline uint32_t ItemInfoModeSwitchToolGroup(const void* itemInfo) {
    constexpr uint32_t kModeSwitchToolMask = 0x00000178u;
    return ItemInfoFlags(itemInfo) & kModeSwitchToolMask;
}

// keen::ItemInfo::equipment (+0x104) -> EquipmentSetup::placedEntity (+0x2C0) = ItemInfo + 0x3C4 (16-byte GUID).
inline bool ItemInfoPlacedEntityIsNull(const void* itemInfo) {
    if (!itemInfo) return false;
    const auto* p = static_cast<const uint64_t*>(static_cast<const void*>(static_cast<const uint8_t*>(itemInfo) + 0x3C4));
    return p[0] == 0 && p[1] == 0;
}

inline void* TxItemRegistry(void* tx) {
    return *reinterpret_cast<void**>(static_cast<uint8_t*>(tx) + 0x08);
}

inline void* TxEquipStorage(void* tx) {
    return *reinterpret_cast<void**>(static_cast<uint8_t*>(tx) + 0xE8);
}

inline uint8_t TxFlags(void* tx) {
    return *(static_cast<uint8_t*>(tx) + 0xB0);
}

inline void TxSetOverflowCategoryBit(void* tx, uint8_t categoryBit) {
    *(static_cast<uint8_t*>(tx) + 0x71A8) |= static_cast<uint8_t>(1u << categoryBit);
}

inline uint32_t EquipActionbar0(const void* equip) {
    return equip ? *reinterpret_cast<const uint32_t*>(static_cast<const uint8_t*>(equip) + 0xA0) : 0;
}

inline uint32_t EquipActionbar1(const void* equip) {
    return equip ? *reinterpret_cast<const uint32_t*>(static_cast<const uint8_t*>(equip) + 0xA4) : 0;
}

} // namespace eqol::slot_lock
