#include "modules/slot_lock/game_inventory.h"
#include "modules/slot_lock/slot_lock_module.h"
#include "modules/slot_lock/slot_store.h"

#include "core/ecs.h"
#include "core/hooks.h"
#include "core/input.h"
#include "core/log.h"

#include <windows.h>
#include <atomic>
#include <vector>

namespace eqol::slot_lock {

namespace {

GameFunctions g_fn{};
input::HotkeyTracker g_hotkeyTracker;

// Original trampoline pointers for MinHook detours
DoItemSlotFn                 g_origDoItemSlot = nullptr;
DoItemSlotMainContentFn      g_origDoItemSlotMainContent = nullptr;
GetUiCursorPosFn             g_origGetUiCursorPos = nullptr;
SortInventoryFn              g_origSortInventory = nullptr;
DepositOrRefillFn            g_origDepositOrRefill = nullptr;
TransferAllFn                g_origTransferAll = nullptr;
AddItemToInventoryFn         g_origAddItemToInventory = nullptr;
QuickMoveActionbarStorageFn  g_origQuickMove = nullptr;
GetComponentFn               g_origGetComponent = nullptr;

// Original targets for call-site redirects inside sortInventory
TakeItemStackFn              g_origSortTakeItemStack = nullptr;
MakeSlotKeyFn                g_origSortMakeSlotKey = nullptr;
TxFinishFn                   g_origSortRollback = nullptr;

// Passive ECS world observer cache (lock-free fast path for multiple worlds: client + server)
std::atomic<uint8_t*> g_observedWorlds[4]{};
std::atomic<uint32_t> g_observedWorldCursor{0};

// UI hover + selection + drag + hotkey toggle coordination (runs exclusively on UI thread)
struct UiSlotRef {
    bool valid = false;
    uint32_t chunkId = 0;
    uint8_t slotIdx = 0;
    uint32_t itemId = 0;
};

struct DragInfo {
    uint32_t itemId = 0;
    uint32_t srcChunkId = 0;
    uint8_t srcSlotIdx = 0;
};

struct UiFrameSnapshot {
    UiSlotRef cursorSlot{};    // Pure geometric rect hit-test vs Enshrouded's UI cursor (immune to drag capture!)
    UiSlotRef mouseOver{};     // +0x12 fallback
    UiSlotRef mouseHovered{};  // +0x13 fallback
    DragInfo drag{};
    uint64_t startMs = 0;
};

uint64_t g_qpcFreq = 0;
UiFrameSnapshot g_curFrame{};
UiFrameSnapshot g_lastCompleteFrame{};
uint64_t g_lastHotkeyPollMs = 0;
bool g_hasUiCursor = false;
float g_uiCursorX = 0.0f;
float g_uiCursorY = 0.0f;

float* Hook_GetUiCursorPos(float* outPos, void* widget) {
    float* res = g_origGetUiCursorPos(outPos, widget);
    if (res) {
        g_uiCursorX = res[0];
        g_uiCursorY = res[1];
        g_hasUiCursor = true;
    }
    return res;
}

uint64_t NowQpcMs() {
    if (g_qpcFreq == 0) {
        LARGE_INTEGER f{};
        QueryPerformanceFrequency(&f);
        g_qpcFreq = (f.QuadPart > 0) ? static_cast<uint64_t>(f.QuadPart) : 1000ULL;
    }
    LARGE_INTEGER c{};
    QueryPerformanceCounter(&c);
    return (static_cast<uint64_t>(c.QuadPart) * 1000ULL) / g_qpcFreq;
}

// Reads active LMB/split drag state from doItemSlot's uiState (verified in doItemSlot 0x140C10438 & 0x140D62FB0).
DragInfo SafeReadDragInfo(const void* uiState) {
    DragInfo info{};
    if (!uiState) return info;
    __try {
        const auto* b = static_cast<const uint8_t*>(uiState);
        uint32_t srcChunk = 0;
        uint8_t  srcIdx = 0;
        uint32_t itemId = 0;
        uint32_t amount = 0;
        std::memcpy(&srcChunk, b + 0x13C, sizeof(srcChunk));
        std::memcpy(&srcIdx,   b + 0x140, sizeof(srcIdx));
        std::memcpy(&itemId,   b + 0x144, sizeof(itemId));
        std::memcpy(&amount,   b + 0x184, sizeof(amount));
        if ((srcChunk != 0 || srcIdx != 0) && itemId != 0 && amount > 0) {
            info.itemId = itemId;
            info.srcChunkId = srcChunk;
            info.srcSlotIdx = srcIdx;
        }
        return info;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return info;
    }
}

void ExecuteSlotToggle(const UiFrameSnapshot& snap) {
    const bool usingDrag = (snap.drag.itemId != 0);

    // Priority: pure geometric UI rect hit-test (cursorSlot), which works identically during
    // LMB drag on empty destination slots even when the drag-source widget holds mouse capture!
    UiSlotRef target{};
    if (snap.cursorSlot.valid) {
        target = snap.cursorSlot;
    } else if (!usingDrag) {
        if (snap.mouseOver.valid) {
            target = snap.mouseOver;
        } else if (snap.mouseHovered.valid) {
            target = snap.mouseHovered;
        }
    }

    if (!target.valid) return;

    const uint32_t effectiveItemId = usingDrag ? snap.drag.itemId : target.itemId;
    const char* reason = usingDrag ? "drag-hover" : "hover";

    auto tr = SlotStore::Instance().ToggleSlot(target.chunkId, target.slotIdx, effectiveItemId);
    if (tr.changed) {
        log::Info(
            "SlotLock: %s slot %s via %s (chunk=%u idx=%u pinned=%u empty=%u)",
            tr.nowLocked ? "LOCKED" : "UNLOCKED",
            tr.persistentKey.c_str(),
            reason,
            target.chunkId,
            static_cast<unsigned>(target.slotIdx),
            tr.pinnedItemId,
            target.itemId == 0 ? 1u : 0u
        );
    }
}

// Thread-local state for sortInventory (runs on simulation thread)
struct SortContext {
    bool active = false;
    bool consolidated = false;
    bool movedDuringConsolidation = false;
    bool tookAnyUnlocked = false;
    uint8_t* world = nullptr;
    std::vector<uint64_t> unlockedSlots;
    size_t putCursor = 0;
};
thread_local SortContext g_sortCtx;

// ============================================================================
// Hook 0: Passive ECS World Observer (getComponent)
// ============================================================================
void** Hook_GetComponent(void** result, uint8_t* world, uint32_t typeHash, uint32_t entityId) {
    if (world) {
        bool seen = false;
        for (int i = 0; i < 4; ++i) {
            if (g_observedWorlds[i].load(std::memory_order_relaxed) == world) {
                seen = true;
                break;
            }
        }
        if (!seen) {
            uint32_t slot = g_observedWorldCursor.fetch_add(1, std::memory_order_relaxed) & 3u;
            g_observedWorlds[slot].store(world, std::memory_order_relaxed);
            SlotStore::Instance().RegisterWorld(world);
        }
    }
    return g_origGetComponent(result, world, typeHash, entityId);
}

// ============================================================================
// Hook 1: doItemSlot (hover detection + hotkey lock toggle)
// ============================================================================
ItemSlotResult* Hook_DoItemSlot(ItemSlotResult* out, SlotParams* params, void* arg3, void* uiState) {
    ItemSlotResult* res = g_origDoItemSlot(out, params, arg3, uiState);

    const uint64_t nowMs = NowQpcMs();
    // Detect start of a new UI frame (>2ms since the previous frame's first slot).
    if (g_curFrame.startMs != 0 && (nowMs - g_curFrame.startMs) >= 2) {
        g_lastCompleteFrame = g_curFrame;
        g_curFrame = {};
        g_curFrame.startMs = nowMs;
    } else if (g_curFrame.startMs == 0) {
        g_curFrame.startMs = nowMs;
    }

    if (uiState && g_curFrame.drag.itemId == 0) {
        g_curFrame.drag = SafeReadDragInfo(uiState);
    }

    // Ignore non-interactive doItemSlot calls (uiState == nullptr), such as recipe previews,
    // tooltips, and especially the floating dragged-item preview rendered centered on the mouse
    // cursor at the end of each frame (which otherwise overwrites cursorSlot with the drag source!).
    if (uiState && res && params && params->data) {
        const uint32_t chunkId = params->data->chunkEntityId;
        const uint8_t slotIdx = params->data->slotIndex;
        const uint32_t itemId = params->data->itemId;
        if (chunkId != 0 && slotIdx < 8) {
            if (g_hasUiCursor && res->rect[2] > 0.0f && res->rect[3] > 0.0f) {
                if (g_uiCursorX >= res->rect[0] && g_uiCursorX < (res->rect[0] + res->rect[2]) &&
                    g_uiCursorY >= res->rect[1] && g_uiCursorY < (res->rect[1] + res->rect[3])) {
                    const bool isDragSource = (g_curFrame.drag.itemId != 0 &&
                                               chunkId == g_curFrame.drag.srcChunkId &&
                                               slotIdx == g_curFrame.drag.srcSlotIdx);
                    if (!isDragSource || !g_curFrame.cursorSlot.valid) {
                        g_curFrame.cursorSlot = UiSlotRef{true, chunkId, slotIdx, itemId};
                    }
                }
            }
            if (res->isMouseOver) {
                g_curFrame.mouseOver = UiSlotRef{true, chunkId, slotIdx, itemId};
            }
            if (res->isMouseHovered) {
                g_curFrame.mouseHovered = UiSlotRef{true, chunkId, slotIdx, itemId};
            }
        }
    }

    if (nowMs - g_lastHotkeyPollMs >= 2) {
        g_lastHotkeyPollMs = nowMs;
        if (g_hotkeyTracker.PollJustPressed()) {
            // Use the most complete recent frame snapshot (prefer last finished frame if fresh <=150ms,
            // merged with any current-frame observations already captured).
            UiFrameSnapshot snap = (g_lastCompleteFrame.startMs != 0 && (nowMs - g_lastCompleteFrame.startMs) <= 150)
                                       ? g_lastCompleteFrame
                                       : g_curFrame;
            if (g_curFrame.cursorSlot.valid) snap.cursorSlot = g_curFrame.cursorSlot;
            if (g_curFrame.mouseOver.valid) snap.mouseOver = g_curFrame.mouseOver;
            if (g_curFrame.mouseHovered.valid) snap.mouseHovered = g_curFrame.mouseHovered;
            if (g_curFrame.drag.itemId != 0) snap.drag = g_curFrame.drag;
            ExecuteSlotToggle(snap);
        }
    }

    return res;
}

// ============================================================================
// Hook 2: doItemSlotMainContent (native faded ghost item icon when empty)
// ============================================================================
void* g_cachedItemRegistry = nullptr;
uint32_t g_defaultStaffItemId = 0;
bool g_loggedDefaultStaff = false;

bool SafeGetActiveRegistries(void*& outItemReg, const void*& outNpcReg) {
    outItemReg = nullptr;
    outNpcReg = nullptr;
    if (!g_fn.globalGameCtxPtr || g_fn.worldItemRegistryOffset == 0) return false;
    __try {
        uint8_t* ctx = *g_fn.globalGameCtxPtr;
        if (!ctx) return false;
        uint8_t** holder = *reinterpret_cast<uint8_t***>(ctx + 0xD0);
        if (!holder || !*holder) return false;
        uint8_t* worldObj = *reinterpret_cast<uint8_t**>(*holder + 0x38);
        if (!worldObj) return false;
        outItemReg = *reinterpret_cast<void**>(worldObj + g_fn.worldItemRegistryOffset);
        if (g_fn.worldNpcRegistryOffset != 0) {
            outNpcReg = *reinterpret_cast<const void**>(worldObj + g_fn.worldNpcRegistryOffset);
        }
        return outItemReg != nullptr;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        outItemReg = nullptr;
        outNpcReg = nullptr;
        return false;
    }
}

uint32_t SafeScanDefaultSummoningStaff(
    void* itemRegistry, const void* npcRegistry, uint32_t& outTotalIsNpc, uint32_t& outNpcRegCount
) {
    outTotalIsNpc = 0;
    outNpcRegCount = 0;
    if (!itemRegistry) return 0;
    __try {
        NpcSpan npcSpan{nullptr, 0};
        if (npcRegistry && g_fn.getNpcSpan) {
            g_fn.getNpcSpan(&npcSpan, npcRegistry);
            outNpcRegCount = static_cast<uint32_t>(npcSpan.count);
        }

        // Open-addressed hash table layout at itemRegistry + 0x38 (verified in 0x140EA72B0).
        const auto* map = static_cast<const uint8_t*>(itemRegistry) + 0x38;
        const auto* occupied = *reinterpret_cast<const uint64_t* const*>(map + 0x08);
        const uint64_t capacity = *reinterpret_cast<const uint64_t*>(map + 0x10);
        const auto* keys = *reinterpret_cast<const uint32_t* const*>(map + 0x28);
        const auto* values = *reinterpret_cast<const void* const* const*>(map + 0x40);
        const uint32_t count = *reinterpret_cast<const uint32_t*>(map + 0x54);

        if (!occupied || !keys || !values || count == 0 || capacity == 0 || capacity > 65536 ||
            (capacity & (capacity - 1)) != 0) {
            return 0;
        }

        uint32_t bestBoth = 0;     // IsNpc && not in NpcRegistry && placedEntity == 0
        uint32_t bestNotNpc = 0;   // IsNpc && not in NpcRegistry
        uint32_t bestNoPlace = 0;  // IsNpc && placedEntity == 0

        for (uint64_t i = 0; i < capacity; ++i) {
            if (((occupied[i >> 6] >> (i & 63u)) & 1ULL) == 0) continue;
            const void* info = values[i];
            if (!info || !ItemInfoIsNpcSummoner(info)) continue;

            const uint32_t id = keys[i];
            ++outTotalIsNpc;

            bool inNpcReg = false;
            if (npcSpan.data && npcSpan.count > 0 && npcSpan.count <= 4096) {
                for (uint64_t n = 0; n < npcSpan.count; ++n) {
                    const uint32_t npcItemId = *reinterpret_cast<const uint32_t*>(npcSpan.data + n * 0x88 + 0x24);
                    if (npcItemId == id) {
                        inNpcReg = true;
                        break;
                    }
                }
            }

            const bool nullPlaced = ItemInfoPlacedEntityIsNull(info);
            if (!inNpcReg && nullPlaced && bestBoth == 0) bestBoth = id;
            if (!inNpcReg && bestNotNpc == 0) bestNotNpc = id;
            if (nullPlaced && bestNoPlace == 0) bestNoPlace = id;
        }

        if (bestBoth != 0) return bestBoth;
        if (bestNotNpc != 0) return bestNotNpc;
        return bestNoPlace;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
}

uint32_t ResolveGhostDisplayItemId(uint32_t pinnedItemId) {
    if (pinnedItemId == 0 || !g_fn.getItemInfo) return pinnedItemId;

    void* itemReg = nullptr;
    const void* npcReg = nullptr;
    if (!SafeGetActiveRegistries(itemReg, npcReg)) return pinnedItemId;

    bool isNpcItem = false;
    __try {
        const void* info = g_fn.getItemInfo(pinnedItemId, itemReg);
        isNpcItem = ItemInfoIsNpcSummoner(info);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return pinnedItemId;
    }
    if (!isNpcItem) return pinnedItemId;

    if (itemReg != g_cachedItemRegistry) {
        g_cachedItemRegistry = itemReg;
        uint32_t totalIsNpc = 0;
        uint32_t npcRegCount = 0;
        g_defaultStaffItemId = SafeScanDefaultSummoningStaff(itemReg, npcReg, totalIsNpc, npcRegCount);
        if (!g_loggedDefaultStaff) {
            g_loggedDefaultStaff = true;
            log::Info(
                "SlotLock: default Summoning Staff ghost itemId=%u (total IsNpc=%u, npcRegistry=%u)",
                g_defaultStaffItemId, totalIsNpc, npcRegCount
            );
        }
    }

    return (g_defaultStaffItemId != 0) ? g_defaultStaffItemId : pinnedItemId;
}

void Hook_DoItemSlotMainContent(SlotParams* params, void* visualState, void* displayInfo) {
    const auto& cfg = GetConfig();
    if (cfg.ghostOpacity > 0.01f && params && params->data) {
        const ItemSlotData* data = params->data;
        if (data->chunkEntityId != 0 && data->slotIndex < 8 && data->itemId == 0 && data->amount == 0) {
            uint32_t pinnedItemId = 0;
            if (SlotStore::Instance().LookupForUi(data->chunkEntityId, data->slotIndex, pinnedItemId) &&
                pinnedItemId != 0) {
                ItemSlotData ghostData = *data;
                ghostData.itemId = ResolveGhostDisplayItemId(pinnedItemId);
                ghostData.pide = 0;
                ghostData.amount = 0;
                // Clear durability / overlay flags inside rest[] (offsets 0x34 and 0x3B in ItemSlotData)
                ghostData.rest[0x34 - 0x14] = 0;
                ghostData.rest[0x3B - 0x14] = 0;

                SlotParams ghostParams = *params;
                ghostParams.data = &ghostData;
                ghostParams.showDurability = 0;
                ghostParams.showCount = 0;
                ghostParams.showZeroCount = 0;
                ghostParams.opacity = params->opacity * cfg.ghostOpacity;

                g_origDoItemSlotMainContent(&ghostParams, visualState, displayInfo);
                return;
            }
        }
    }

    g_origDoItemSlotMainContent(params, visualState, displayInfo);
}

// ============================================================================
// Hook 3: sortInventory + internal takeItemStack & makeSlotKey call sites
// ============================================================================
void Hook_SortInventory(void* worldCtx, void* actionCtx) {
    SortContext prev = std::move(g_sortCtx);
    g_sortCtx = {};
    g_sortCtx.active = true;
    g_sortCtx.unlockedSlots.reserve(128);

    g_origSortInventory(worldCtx, actionCtx);

    g_sortCtx = std::move(prev);
}

void FilterOutActionbarChunks(ChunkArray64& arr, const void* equip);
bool ItemsMatchForLock(uint32_t pinnedId, uint32_t candidateId, void* itemRegistry);

// Pre-sort consolidation: pulls matching items from UNLOCKED slots in the same inventory
// into any empty or partial LOCKED slots reserved for that item before vanilla Sort runs.
void ConsolidateLockedSlotsForSort(void* tx, uint8_t* world, uint32_t sampleChunkId) {
    if (!tx || !world || sampleChunkId == 0) return;

    const uint32_t ownerEntityId = ecs::ResolveOwnerEntity(world, sampleChunkId);
    if (ownerEntityId == 0) return;

    auto* inv = static_cast<ecs::InventoryComponent*>(
        ecs::GetComponent(world, ecs::types::kInventorySetup, ownerEntityId)
    );
    if (!inv || !inv->initialized) return;

    ChunkArray64 chunks{};
    g_fn.collectChunks(&chunks, tx, inv);
    if (chunks.count == 0) return;

    void* worldCtx = *reinterpret_cast<void**>(tx);
    const void* equip = g_fn.getPlayerEquip(worldCtx, TxEquipStorage(tx), ownerEntityId);
    // Match vanilla sortInventory: never touch player actionbar chunks during Sort.
    if (g_fn.isPlayerEquip(equip)) {
        FilterOutActionbarChunks(chunks, equip);
    }

    void* itemRegistry = TxItemRegistry(tx);

    auto findUnlockedSourceSlot = [&](uint32_t pinnedItemId) -> uint64_t {
        for (uint64_t c = 0; c < chunks.count; ++c) {
            SlotEntry* slots = chunks.data[c].slots;
            if (!slots) continue;
            const uint32_t cid = chunks.data[c].chunkEntityId;
            for (uint8_t s = 0; s < 8; ++s) {
                if (slots[s].amount > 0 && ItemsMatchForLock(pinnedItemId, slots[s].itemId, itemRegistry)) {
                    if (!SlotStore::Instance().IsSlotLocked(world, cid, s, nullptr, nullptr, equip)) {
                        return MakeSlotId(cid, s);
                    }
                }
            }
        }
        return 0;
    };

    for (uint64_t c = 0; c < chunks.count; ++c) {
        SlotEntry* slots = chunks.data[c].slots;
        if (!slots) continue;
        const uint32_t dstChunkId = chunks.data[c].chunkEntityId;
        for (uint8_t s = 0; s < 8; ++s) {
            uint32_t pinnedId = 0;
            if (!SlotStore::Instance().IsSlotLocked(world, dstChunkId, s, &pinnedId, nullptr, equip) ||
                pinnedId == 0) {
                continue;
            }

            // Leave manually overridden (mismatched) items untouched.
            if (slots[s].amount > 0 && !ItemsMatchForLock(pinnedId, slots[s].itemId, itemRegistry)) {
                continue;
            }

            const void* itemInfo = g_fn.getItemInfo(pinnedId, itemRegistry);
            if (!itemInfo) continue;
            const uint16_t maxStack = ItemInfoMaxStack(itemInfo);
            if (slots[s].amount >= maxStack) continue;

            const uint64_t dstSlotId = MakeSlotId(dstChunkId, s);
            for (int guard = 0; guard < 128 && slots[s].amount < maxStack; ++guard) {
                const uint64_t srcSlotId = findUnlockedSourceSlot(pinnedId);
                if (SlotIdIsNull(srcSlotId)) break;

                TransferResult step{};
                g_fn.transferSlotToSlot(&step, tx, dstSlotId, srcSlotId, 0);
                if (step.status != 0 || step.count == 0) break;
                g_sortCtx.movedDuringConsolidation = true;
            }
        }
    }
}

void SafeConsolidateLockedSlotsForSort(void* tx, uint8_t* world, uint32_t sampleChunkId) {
    __try {
        ConsolidateLockedSlotsForSort(tx, world, sampleChunkId);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        log::Error("SlotLock: exception during pre-sort locked consolidation");
    }
}

TakeStackResult* Hook_SortTakeItemStack(TakeStackResult* out, void* tx, uint64_t slotId, uint32_t mode, uint8_t flag) {
    if (g_sortCtx.active && out) {
        if (!g_sortCtx.world) {
            g_sortCtx.world = ecs::WorldFromTx(tx);
            if (g_sortCtx.world) SlotStore::Instance().RegisterWorld(g_sortCtx.world);
        }

        const uint32_t chunkId = SlotIdChunk(slotId);
        const uint8_t slotIdx = SlotIdIndex(slotId);

        if (!g_sortCtx.consolidated && g_sortCtx.world) {
            g_sortCtx.consolidated = true;
            SafeConsolidateLockedSlotsForSort(tx, g_sortCtx.world, chunkId);
        }

        if (SlotStore::Instance().IsSlotLocked(g_sortCtx.world, chunkId, slotIdx)) {
            // Skip locked slot completely: do NOT take its item and do NOT include it as a put target.
            *out = {};
            out->status = 0;
            out->amount = 0;
            out->tookAll = 1;
            return out;
        }

        g_sortCtx.unlockedSlots.push_back(slotId);
        TakeStackResult* res = g_origSortTakeItemStack(out, tx, slotId, mode, flag);
        if (res && res->status == 0 && res->amount > 0) {
            g_sortCtx.tookAnyUnlocked = true;
        }
        return res;
    }

    return g_origSortTakeItemStack(out, tx, slotId, mode, flag);
}

void Hook_SortRollback(void* tx) {
    // If pre-sort consolidation moved every item into locked slots, vanilla sortInventory sees
    // takenStacks.count == 0 and tries to roll back the transaction; commit our consolidation instead!
    if (g_sortCtx.active && g_sortCtx.movedDuringConsolidation && !g_sortCtx.tookAnyUnlocked && g_fn.txCommit) {
        g_fn.txCommit(tx);
        return;
    }
    g_origSortRollback(tx);
}

uint64_t Hook_SortMakeSlotKey(uint32_t chunkEntityId, uint8_t slotIndex) {
    if (g_sortCtx.active && g_sortCtx.putCursor < g_sortCtx.unlockedSlots.size()) {
        return g_sortCtx.unlockedSlots[g_sortCtx.putCursor++];
    }
    return g_origSortMakeSlotKey(chunkEntityId, slotIndex);
}

// ============================================================================
// Shared helpers for transfer hooks
// ============================================================================
void FilterOutActionbarChunks(ChunkArray64& arr, const void* equip) {
    if (!equip || !g_fn.isPlayerEquip(equip)) return;
    const uint32_t bar0 = EquipActionbar0(equip);
    const uint32_t bar1 = EquipActionbar1(equip);
    uint64_t writeIdx = 0;
    for (uint64_t i = 0; i < arr.count; ++i) {
        if (arr.data[i].chunkEntityId == bar0 || arr.data[i].chunkEntityId == bar1) {
            continue;
        }
        arr.data[writeIdx++] = arr.data[i];
    }
    arr.count = writeIdx;
}

// Returns true when candidateId satisfies a slot locked to pinnedId.
// Exact itemId equality covers all standard and durable (PIDE) items; Enshrouded's 5 mode-switching
// tools (Construction Hammer, Overgrowth Tool, Decay Tool, Logic/Screwdriver Tool, Summoning Staff)
// swap itemId when changing AoE size/shape/mode/NPC, while preserving their dedicated ItemFlag bit.
bool ItemsMatchForLock(uint32_t pinnedId, uint32_t candidateId, void* itemRegistry) {
    if (pinnedId == 0 || candidateId == 0) return false;
    if (pinnedId == candidateId) return true;
    if (!itemRegistry || !g_fn.getItemInfo) return false;
    const void* pinnedInfo = g_fn.getItemInfo(pinnedId, itemRegistry);
    const void* candInfo = g_fn.getItemInfo(candidateId, itemRegistry);
    if (!pinnedInfo || !candInfo) return false;
    if (ItemInfoMaxStack(pinnedInfo) != 1 || ItemInfoMaxStack(candInfo) != 1) return false;
    const uint32_t pinnedGroup = ItemInfoModeSwitchToolGroup(pinnedInfo);
    const uint32_t candGroup = ItemInfoModeSwitchToolGroup(candInfo);
    return pinnedGroup != 0 && pinnedGroup == candGroup;
}

bool IsTargetSlotCompatibleForAuto(
    uint8_t* world, uint32_t chunkId, uint8_t slotIdx, uint32_t itemId, const void* targetEquipOpt, void* itemRegistry
) {
    if (!GetConfig().blockMismatchedAuto) return true;
    uint32_t pinnedId = 0;
    if (!SlotStore::Instance().IsSlotLocked(world, chunkId, slotIdx, &pinnedId, nullptr, targetEquipOpt)) {
        return true;
    }
    return ItemsMatchForLock(pinnedId, itemId, itemRegistry);
}

// ============================================================================
// Hook 4: depositOrRefillMatching (Deposit Stacks R, Refill F, Quick Stack Stations)
// ============================================================================
TransferResult* DepositOrRefillImpl(
    TransferResult* out, void* tx, uint32_t targetEntityId, uint32_t sourceEntityId, void* depositedSet
) {
    uint8_t* world = ecs::WorldFromTx(tx);
    if (!world) {
        return g_origDepositOrRefill(out, tx, targetEntityId, sourceEntityId, depositedSet);
    }
    SlotStore::Instance().RegisterWorld(world);

    auto* srcInv = static_cast<ecs::InventoryComponent*>(ecs::GetComponent(world, ecs::types::kInventorySetup, sourceEntityId));
    auto* dstInv = static_cast<ecs::InventoryComponent*>(ecs::GetComponent(world, ecs::types::kInventorySetup, targetEntityId));
    if (!srcInv || !srcInv->initialized || !dstInv || !dstInv->initialized) {
        out->status = 0x15;
        out->unk4 = 0;
        out->count = 0;
        return out;
    }

    ChunkArray64 targetChunks{};
    ChunkArray64 sourceChunks{};
    g_fn.collectChunks(&targetChunks, tx, dstInv);
    g_fn.collectChunks(&sourceChunks, tx, srcInv);

    void* worldCtx = *reinterpret_cast<void**>(tx);
    const void* sourceEquip = g_fn.getPlayerEquip(worldCtx, TxEquipStorage(tx), sourceEntityId);
    const void* targetEquip = g_fn.getPlayerEquip(worldCtx, TxEquipStorage(tx), targetEntityId);
    const bool isSourcePlayer = g_fn.isPlayerEquip(sourceEquip);

    // Vanilla Deposit Stacks (R) & Quick Stack Stations exclude player actionbar chunks as sources.
    if (isSourcePlayer) {
        FilterOutActionbarChunks(sourceChunks, sourceEquip);
    }

    const auto& cfg = GetConfig();
    void* itemRegistry = TxItemRegistry(tx);
    const bool txNoStackMerge = (TxFlags(tx) & 0x80) != 0;

    auto isSourceSlotBlocked = [&](uint32_t chunkId, uint8_t slotIdx) -> bool {
        uint64_t sid = MakeSlotId(chunkId, slotIdx);
        if (sourceEquip && g_fn.isSlotProtectedDeposit(sid, sourceEquip)) {
            return true;
        }
        if (isSourcePlayer && cfg.protectPlayerSlots) {
            if (SlotStore::Instance().IsSlotLocked(world, chunkId, slotIdx, nullptr, nullptr, sourceEquip)) {
                return true;
            }
        }
        return false;
    };

    auto findMatchingSourceSlot = [&](uint32_t targetItemId) -> uint64_t {
        for (uint64_t c = 0; c < sourceChunks.count; ++c) {
            SlotEntry* slots = sourceChunks.data[c].slots;
            if (!slots) continue;
            uint32_t cid = sourceChunks.data[c].chunkEntityId;
            for (uint8_t s = 0; s < 8; ++s) {
                if (slots[s].amount > 0 && ItemsMatchForLock(targetItemId, slots[s].itemId, itemRegistry)) {
                    if (!isSourceSlotBlocked(cid, s)) {
                        return MakeSlotId(cid, s);
                    }
                }
            }
        }
        return 0;
    };

    auto findTargetOverflowSlot = [&](uint32_t itemId, const void* itemInfo) -> uint64_t {
        const uint16_t maxStack = ItemInfoMaxStack(itemInfo);
        const bool canMerge = !ItemInfoIsNonStackableFlag(itemInfo) && !txNoStackMerge;

        // 1. FIRST PRIORITY: Slot reserved specifically for this itemId (partial or empty)
        for (uint64_t c = 0; c < targetChunks.count; ++c) {
            SlotEntry* slots = targetChunks.data[c].slots;
            if (!slots) continue;
            uint32_t cid = targetChunks.data[c].chunkEntityId;
            for (uint8_t s = 0; s < 8; ++s) {
                uint32_t pinnedId = 0;
                if (!SlotStore::Instance().IsSlotLocked(world, cid, s, &pinnedId, nullptr, targetEquip) ||
                    !ItemsMatchForLock(pinnedId, itemId, itemRegistry)) {
                    continue;
                }
                if (slots[s].amount == 0 ||
                    (canMerge && slots[s].itemId == itemId && slots[s].amount < maxStack)) {
                    return MakeSlotId(cid, s);
                }
            }
        }

        // 2. Existing partial matching stack in an unlocked target slot
        if (canMerge) {
            for (uint64_t c = 0; c < targetChunks.count; ++c) {
                SlotEntry* slots = targetChunks.data[c].slots;
                if (!slots) continue;
                uint32_t cid = targetChunks.data[c].chunkEntityId;
                for (uint8_t s = 0; s < 8; ++s) {
                    if (slots[s].itemId == itemId && slots[s].amount > 0 && slots[s].amount < maxStack) {
                        if (IsTargetSlotCompatibleForAuto(world, cid, s, itemId, targetEquip, itemRegistry)) {
                            return MakeSlotId(cid, s);
                        }
                    }
                }
            }
        }

        // 3. Empty UNLOCKED slot in target (never spill into a slot reserved for another item!)
        for (uint64_t c = 0; c < targetChunks.count; ++c) {
            SlotEntry* slots = targetChunks.data[c].slots;
            if (!slots) continue;
            uint32_t cid = targetChunks.data[c].chunkEntityId;
            for (uint8_t s = 0; s < 8; ++s) {
                if (slots[s].amount == 0) {
                    if (IsTargetSlotCompatibleForAuto(world, cid, s, itemId, targetEquip, itemRegistry)) {
                        return MakeSlotId(cid, s);
                    }
                }
            }
        }
        return 0;
    };

    // Records an itemId into Quick Stack Station's overflowItemSet (matches vanilla 0x1404195C7..0x1404195E2)
    // so Quick Stack Stations trigger their red "chest full" animation when leftover unlocked items couldn't fit.
    auto markOverflowItem = [&](const void* itemInfo) {
        if (!isSourcePlayer || !depositedSet || !itemInfo || !g_fn.txInsertOverflow) return;
        const uint64_t cap = *reinterpret_cast<const uint64_t*>(static_cast<const uint8_t*>(depositedSet) + 0x10);
        const uint32_t cnt = *reinterpret_cast<const uint32_t*>(static_cast<const uint8_t*>(depositedSet) + 0x38);
        if (cnt < static_cast<uint32_t>(cap >> 1)) {
            uint16_t outInserted = 0;
            g_fn.txInsertOverflow(depositedSet, &outInserted, itemInfo);
        }
    };

    uint32_t totalMoved = 0;

    // ------------------------------------------------------------------------
    // PASS 1: Reserved slots in target (fills even when they hit 0 / empty!)
    //   - Deposit Stacks (R) & Quick Stack Stations -> fills empty/partial reserved chest slots
    //   - Refill (F) -> refills empty/partial reserved player backpack & hotbar slots
    // ------------------------------------------------------------------------
    const bool enableReservedPass = isSourcePlayer ? cfg.depositEmptyReserved : cfg.refillEmptyReserved;
    if (enableReservedPass) {
        for (uint64_t c = 0; c < targetChunks.count; ++c) {
            SlotEntry* slots = targetChunks.data[c].slots;
            if (!slots) continue;
            const uint32_t dstChunkId = targetChunks.data[c].chunkEntityId;
            for (uint8_t s = 0; s < 8; ++s) {
                uint32_t pinnedId = 0;
                if (!SlotStore::Instance().IsSlotLocked(world, dstChunkId, s, &pinnedId, nullptr, targetEquip) ||
                    pinnedId == 0) {
                    continue;
                }

                // Skip if player manually placed a different item here right now.
                if (slots[s].amount > 0 && !ItemsMatchForLock(pinnedId, slots[s].itemId, itemRegistry)) {
                    continue;
                }

                const void* itemInfo = g_fn.getItemInfo(pinnedId, itemRegistry);
                if (!itemInfo) continue;
                const uint16_t maxStack = ItemInfoMaxStack(itemInfo);

                const uint64_t dstSlotId = MakeSlotId(dstChunkId, s);
                bool recordedDeposited = false;
                for (int guard = 0; guard < 128 && slots[s].amount < maxStack; ++guard) {
                    const uint64_t srcSlotId = findMatchingSourceSlot(pinnedId);
                    if (SlotIdIsNull(srcSlotId)) break;

                    if (depositedSet && !recordedDeposited) {
                        g_fn.txAddDeposited(depositedSet, itemInfo);
                        recordedDeposited = true;
                    }

                    TransferResult step{};
                    g_fn.transferSlotToSlot(&step, tx, dstSlotId, srcSlotId, 0);
                    if (step.status != 0) {
                        out->status = step.status;
                        out->unk4 = 0;
                        out->count = 0;
                        return out;
                    }
                    totalMoved += step.count;
                    if (step.count == 0) break;
                }

                if (isSourcePlayer && depositedSet && slots[s].amount >= maxStack &&
                    !SlotIdIsNull(findMatchingSourceSlot(pinnedId)) &&
                    SlotIdIsNull(findTargetOverflowSlot(pinnedId, itemInfo))) {
                    markOverflowItem(itemInfo);
                }
            }
        }
    }

    // ------------------------------------------------------------------------
    // PASS 2: Standard matching stacks in target (with reservation-safe overflow)
    // ------------------------------------------------------------------------
    for (uint64_t c = 0; c < targetChunks.count; ++c) {
        SlotEntry* slots = targetChunks.data[c].slots;
        if (!slots) continue;
        const uint32_t dstChunkId = targetChunks.data[c].chunkEntityId;

        for (uint8_t s = 0; s < 8; ++s) {
            const uint32_t itemId = slots[s].itemId;
            if (itemId == 0 || slots[s].amount == 0) continue;

            // If this slot is reserved for a DIFFERENT item (manual override), don't treat it as a match anchor.
            if (!IsTargetSlotCompatibleForAuto(world, dstChunkId, s, itemId, targetEquip, itemRegistry)) {
                continue;
            }

            const void* itemInfo = g_fn.getItemInfo(itemId, itemRegistry);
            if (!itemInfo) continue;
            const uint16_t maxStack = ItemInfoMaxStack(itemInfo);

            // Non-stackable items never auto-merge in vanilla matching stacks.
            if (ItemInfoIsNonStackableFlag(itemInfo) || txNoStackMerge) continue;

            // Refill (F) only refills stacks that are below maxStack.
            if (!isSourcePlayer && slots[s].amount >= maxStack) continue;

            uint64_t curDstSlotId = MakeSlotId(dstChunkId, s);
            bool recordedDeposited = false;

            for (int guard = 0; guard < 256; ++guard) {
                // Ensure current target slot still has room; if full and depositing, pick safe overflow slot.
                if (SlotIdChunk(curDstSlotId) == dstChunkId && SlotIdIndex(curDstSlotId) == s) {
                    if (slots[s].amount >= maxStack) {
                        if (!isSourcePlayer) break;
                        curDstSlotId = findTargetOverflowSlot(itemId, itemInfo);
                        if (SlotIdIsNull(curDstSlotId)) break;
                    }
                }

                const uint64_t srcSlotId = findMatchingSourceSlot(itemId);
                if (SlotIdIsNull(srcSlotId)) break;

                if (depositedSet && !recordedDeposited) {
                    g_fn.txAddDeposited(depositedSet, itemInfo);
                    recordedDeposited = true;
                }

                TransferResult step{};
                g_fn.transferSlotToSlot(&step, tx, curDstSlotId, srcSlotId, 0);
                if (step.status != 0) {
                    out->status = step.status;
                    out->unk4 = 0;
                    out->count = 0;
                    return out;
                }
                totalMoved += step.count;
                if (step.count == 0) {
                    // Target slot probably filled up; if depositing, try next overflow slot.
                    if (!isSourcePlayer) break;
                    uint64_t nextDst = findTargetOverflowSlot(itemId, itemInfo);
                    if (SlotIdIsNull(nextDst) || nextDst == curDstSlotId) break;
                    curDstSlotId = nextDst;
                } else if (!isSourcePlayer && slots[s].amount >= maxStack) {
                    break;
                }
            }

            // If target chest ran out of room while the player still has leftover unlocked stacks of this item,
            // notify Quick Stack Station's overflowItemSet so it plays the red "chest full" animation!
            if (isSourcePlayer && depositedSet && !SlotIdIsNull(findMatchingSourceSlot(itemId))) {
                markOverflowItem(itemInfo);
            }
        }
    }

    out->status = 0;
    out->unk4 = 0;
    out->count = totalMoved;
    return out;
}

TransferResult* Hook_DepositOrRefill(
    TransferResult* out, void* tx, uint32_t targetEntityId, uint32_t sourceEntityId, void* depositedSet
) {
    __try {
        return DepositOrRefillImpl(out, tx, targetEntityId, sourceEntityId, depositedSet);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        log::Error("SlotLock: exception in Hook_DepositOrRefill, falling back to vanilla");
        return g_origDepositOrRefill(out, tx, targetEntityId, sourceEntityId, depositedSet);
    }
}

// ============================================================================
// Hook 5: addItemToInventory (Quick Move, Deposit All, Take All, Loot, Pickup, Craft)
// ============================================================================
TransferResult* AddItemToInventoryImpl(
    TransferResult* out, void* tx, uint32_t targetEntityId, uint32_t itemId, uint32_t pide, uint32_t amount, uint8_t allowActionbar
) {
    if (itemId == 0 || amount == 0) {
        out->status = 0;
        out->unk4 = 0;
        out->count = 0;
        return out;
    }

    uint8_t* world = ecs::WorldFromTx(tx);
    if (!world) {
        return g_origAddItemToInventory(out, tx, targetEntityId, itemId, pide, amount, allowActionbar);
    }
    SlotStore::Instance().RegisterWorld(world);

    void* itemRegistry = TxItemRegistry(tx);
    const void* itemInfo = g_fn.getItemInfo(itemId, itemRegistry);
    auto* targetInv = static_cast<ecs::InventoryComponent*>(ecs::GetComponent(world, ecs::types::kInventorySetup, targetEntityId));
    if (!itemInfo || !targetInv || !targetInv->initialized) {
        out->status = 0x15;
        out->unk4 = 0;
        out->count = 0;
        return out;
    }

    void* worldCtx = *reinterpret_cast<void**>(tx);
    const void* targetEquip = g_fn.getPlayerEquip(worldCtx, TxEquipStorage(tx), targetEntityId);

    ChunkArray64 chunks{};
    g_fn.collectSortedChunks(&chunks, tx, targetInv, itemInfo, targetEquip);

    if (!allowActionbar && g_fn.isPlayerEquip(targetEquip)) {
        FilterOutActionbarChunks(chunks, targetEquip);
    }

    uint32_t remaining = amount;
    const uint16_t maxStack = ItemInfoMaxStack(itemInfo);
    const bool canMerge = !ItemInfoIsNonStackableFlag(itemInfo) && !(TxFlags(tx) & 0x80);

    auto tryPutIntoSlot = [&](uint64_t slotId) -> bool {
        PutSlotResult pr{};
        g_fn.putItemInSlot(&pr, tx, slotId, itemInfo, pide, remaining);
        if (pr.status != 0) {
            out->status = pr.status;
            out->unk4 = 0;
            out->count = 0;
            return false; // fatal error
        }
        remaining = pr.remaining;
        return true;
    };

    // 1. FIRST PRIORITY: Any slot reserved specifically for THIS itemId (partial or empty!)
    for (uint64_t c = 0; c < chunks.count && remaining > 0; ++c) {
        SlotEntry* slots = chunks.data[c].slots;
        if (!slots) continue;
        const uint32_t cid = chunks.data[c].chunkEntityId;
        for (uint8_t s = 0; s < 8 && remaining > 0; ++s) {
            uint32_t pinnedId = 0;
            if (!SlotStore::Instance().IsSlotLocked(world, cid, s, &pinnedId, nullptr, targetEquip) ||
                !ItemsMatchForLock(pinnedId, itemId, itemRegistry)) {
                continue;
            }
            const bool isEmpty = g_fn.isSlotEmpty(&slots[s], itemRegistry);
            const bool isPartialMatch = canMerge && slots[s].itemId == itemId && slots[s].amount < maxStack;
            if (isEmpty || isPartialMatch) {
                if (!tryPutIntoSlot(MakeSlotId(cid, s))) return out;
            }
        }
    }

    // 2. Vanilla special slot (e.g. ammo/consumable/equipment slot when allowActionbar == 1)
    if (remaining > 0 && allowActionbar) {
        struct Span { ChunkRef* data; uint64_t count; } span{chunks.data, chunks.count};
        const uint8_t catFlags = (ItemInfoCategory(itemInfo) == 7) ? 0x08 : 0x0B;
        uint64_t specialSlot = g_fn.findSpecialSlot(tx, &span, targetEntityId, itemInfo, catFlags);
        if (!SlotIdIsNull(specialSlot) &&
            IsTargetSlotCompatibleForAuto(world, SlotIdChunk(specialSlot), SlotIdIndex(specialSlot), itemId, targetEquip, itemRegistry)) {
            if (!tryPutIntoSlot(specialSlot)) return out;
        }
    }

    // 3. Existing partial matching stacks (skip slots reserved for a DIFFERENT item!)
    if (remaining > 0 && canMerge) {
        for (uint64_t c = 0; c < chunks.count && remaining > 0; ++c) {
            SlotEntry* slots = chunks.data[c].slots;
            if (!slots) continue;
            const uint32_t cid = chunks.data[c].chunkEntityId;
            for (uint8_t s = 0; s < 8 && remaining > 0; ++s) {
                if (slots[s].itemId == itemId && slots[s].amount > 0 && slots[s].amount < maxStack) {
                    if (!IsTargetSlotCompatibleForAuto(world, cid, s, itemId, targetEquip, itemRegistry)) continue;
                    if (!tryPutIntoSlot(MakeSlotId(cid, s))) return out;
                }
            }
        }
    }

    // 4. Secondary vanilla special slot check (matches 0x14041CAB3..0x14041CB5B)
    if (remaining > 0 && allowActionbar && !(TxFlags(tx) & 0x20)) {
        struct Span { ChunkRef* data; uint64_t count; } span{chunks.data, chunks.count};
        const uint8_t catFlags = (ItemInfoCategory(itemInfo) == 7) ? 0x00 : 0x03;
        uint64_t specialSlot = g_fn.findSpecialSlot(tx, &span, targetEntityId, itemInfo, catFlags);
        if (!SlotIdIsNull(specialSlot) &&
            IsTargetSlotCompatibleForAuto(world, SlotIdChunk(specialSlot), SlotIdIndex(specialSlot), itemId, targetEquip, itemRegistry)) {
            if (!tryPutIntoSlot(specialSlot)) return out;
        }
    }

    // 5. Empty UNLOCKED slots ONLY (never place mismatched item into a reserved slot!)
    if (remaining > 0) {
        for (uint64_t c = 0; c < chunks.count && remaining > 0; ++c) {
            SlotEntry* slots = chunks.data[c].slots;
            if (!slots) continue;
            const uint32_t cid = chunks.data[c].chunkEntityId;
            for (uint8_t s = 0; s < 8 && remaining > 0; ++s) {
                if (!g_fn.isSlotEmpty(&slots[s], itemRegistry)) continue;
                if (!IsTargetSlotCompatibleForAuto(world, cid, s, itemId, targetEquip, itemRegistry)) continue;
                if (!tryPutIntoSlot(MakeSlotId(cid, s))) return out;
            }
        }
    }

    if (remaining > 0) {
        uint8_t catBit = g_fn.resolveItemCategory(ItemInfoCategory(itemInfo));
        TxSetOverflowCategoryBit(tx, catBit);
    }

    out->status = 0;
    out->unk4 = 0;
    out->count = remaining;
    return out;
}

TransferResult* Hook_AddItemToInventory(
    TransferResult* out, void* tx, uint32_t targetEntityId, uint32_t itemId, uint32_t pide, uint32_t amount, uint8_t allowActionbar
) {
    __try {
        return AddItemToInventoryImpl(out, tx, targetEntityId, itemId, pide, amount, allowActionbar);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        log::Error("SlotLock: exception in Hook_AddItemToInventory, falling back to vanilla");
        return g_origAddItemToInventory(out, tx, targetEntityId, itemId, pide, amount, allowActionbar);
    }
}

// ============================================================================
// Hook 6: transferAll (Deposit All / Take All) — returns 8-byte StatusResult!
// ============================================================================
StatusResult* TransferAllImpl(
    StatusResult* out, void* tx, uint32_t sourceEntityId, uint32_t targetEntityId, uint32_t mode, uint8_t includeActionbar
) {
    uint8_t* world = ecs::WorldFromTx(tx);
    if (!world) {
        return g_origTransferAll(out, tx, sourceEntityId, targetEntityId, mode, includeActionbar);
    }
    SlotStore::Instance().RegisterWorld(world);

    auto* srcInv = static_cast<ecs::InventoryComponent*>(ecs::GetComponent(world, ecs::types::kInventorySetup, sourceEntityId));
    auto* dstInv = static_cast<ecs::InventoryComponent*>(ecs::GetComponent(world, ecs::types::kInventorySetup, targetEntityId));
    if (!srcInv || !srcInv->initialized || !dstInv || !dstInv->initialized) {
        out->status = 0x15;
        out->unk4 = 0;
        return out;
    }

    ChunkArray64 sourceChunks{};
    ChunkArray64 targetChunks{};
    g_fn.collectChunks(&sourceChunks, tx, srcInv);
    g_fn.collectChunks(&targetChunks, tx, dstInv);

    void* worldCtx = *reinterpret_cast<void**>(tx);
    const void* sourceEquip = g_fn.getPlayerEquip(worldCtx, TxEquipStorage(tx), sourceEntityId);
    const void* targetEquip = g_fn.getPlayerEquip(worldCtx, TxEquipStorage(tx), targetEntityId);
    const bool isSourcePlayer = g_fn.isPlayerEquip(sourceEquip);
    const uint32_t bar0 = isSourcePlayer ? EquipActionbar0(sourceEquip) : 0;
    const uint32_t bar1 = isSourcePlayer ? EquipActionbar1(sourceEquip) : 0;

    void* itemRegistry = TxItemRegistry(tx);
    const auto& cfg = GetConfig();
    const bool txNoStackMerge = (TxFlags(tx) & 0x80) != 0;

    bool movedAnything = false;
    uint8_t curIncludeActionbar = includeActionbar;

    // Vanilla runs once with includeActionbar; if nothing moved & includeActionbar was 0, retries with 1.
    for (int outer = 0; outer < 2; ++outer) {
        for (int pass = 0; pass < 2; ++pass) {
            for (uint64_t c = 0; c < sourceChunks.count; ++c) {
                SlotEntry* srcSlots = sourceChunks.data[c].slots;
                if (!srcSlots) continue;
                const uint32_t srcChunkId = sourceChunks.data[c].chunkEntityId;

                if (isSourcePlayer && !curIncludeActionbar && (srcChunkId == bar0 || srcChunkId == bar1)) {
                    continue;
                }

                for (uint8_t s = 0; s < 8; ++s) {
                    if (g_fn.isSlotEmpty(&srcSlots[s], itemRegistry)) continue;

                    const uint64_t srcSlotId = MakeSlotId(srcChunkId, s);
                    if (sourceEquip && g_fn.isSlotProtectedTransferAll(srcSlotId, sourceEquip)) {
                        continue;
                    }

                    // Protect locked backpack/hotbar slots from Deposit All!
                    if (isSourcePlayer && cfg.protectPlayerSlots &&
                        SlotStore::Instance().IsSlotLocked(world, srcChunkId, s, nullptr, nullptr, sourceEquip)) {
                        continue;
                    }

                    if (pass == 0) {
                        // Pass 0: prioritize filling ALL matching reserved slots (empty or partial),
                        // then top off unlocked partial matching stacks.
                        const uint32_t itemId = srcSlots[s].itemId;
                        const void* itemInfo = g_fn.getItemInfo(itemId, itemRegistry);
                        if (!itemInfo) continue;
                        const uint16_t maxStack = ItemInfoMaxStack(itemInfo);

                        for (int guard = 0; guard < 64 && srcSlots[s].amount > 0; ++guard) {
                            uint64_t dstSlotId = 0;
                            // 1. Reserved slots matching itemId (empty or partial) FIRST
                            for (uint64_t tc = 0; tc < targetChunks.count && SlotIdIsNull(dstSlotId); ++tc) {
                                SlotEntry* dstSlots = targetChunks.data[tc].slots;
                                if (!dstSlots) continue;
                                uint32_t tcid = targetChunks.data[tc].chunkEntityId;
                                for (uint8_t ts = 0; ts < 8; ++ts) {
                                    uint32_t pinnedId = 0;
                                    if (!SlotStore::Instance().IsSlotLocked(world, tcid, ts, &pinnedId, nullptr, targetEquip) ||
                                        !ItemsMatchForLock(pinnedId, itemId, itemRegistry)) {
                                        continue;
                                    }
                                    if (dstSlots[ts].amount == 0 ||
                                        (!txNoStackMerge && dstSlots[ts].itemId == itemId && dstSlots[ts].amount < maxStack)) {
                                        dstSlotId = MakeSlotId(tcid, ts);
                                        break;
                                    }
                                }
                            }

                            // 2. Existing unlocked partial matching stacks in target
                            if (SlotIdIsNull(dstSlotId) && !txNoStackMerge) {
                                for (uint64_t tc = 0; tc < targetChunks.count && SlotIdIsNull(dstSlotId); ++tc) {
                                    SlotEntry* dstSlots = targetChunks.data[tc].slots;
                                    if (!dstSlots) continue;
                                    uint32_t tcid = targetChunks.data[tc].chunkEntityId;
                                    for (uint8_t ts = 0; ts < 8; ++ts) {
                                        if (dstSlots[ts].itemId == itemId && dstSlots[ts].amount > 0 && dstSlots[ts].amount < maxStack) {
                                            if (IsTargetSlotCompatibleForAuto(world, tcid, ts, itemId, targetEquip, itemRegistry)) {
                                                dstSlotId = MakeSlotId(tcid, ts);
                                                break;
                                            }
                                        }
                                    }
                                }
                            }

                            if (SlotIdIsNull(dstSlotId)) break;

                            TransferResult step{};
                            g_fn.transferSlotToSlot(&step, tx, dstSlotId, srcSlotId, 0);
                            if (step.status != 0 || step.count == 0) break;
                            movedAnything = true;
                        }
                    } else {
                        // Pass 1: move remaining stack via takeItemAmount + transferStackToInventory
                        // (which invokes our hooked addItemToInventory!).
                        GetSlotPtrResult slotPtrRes{};
                        g_fn.getSlotPtr(&slotPtrRes, tx, srcSlotId);
                        if (slotPtrRes.status != 0 || !slotPtrRes.entry) continue;
                        if (g_fn.isSlotEmpty(slotPtrRes.entry, itemRegistry)) continue;

                        struct AmountRange { uint32_t minAmt; uint32_t maxAmt; uint32_t takeAmt; uint32_t pad; } rng{};
                        g_fn.getSlotTransferAmount(&rng, slotPtrRes.entry);
                        if (rng.takeAmt == 0) continue;

                        TakeStackResult taken{};
                        g_fn.takeItemAmount(&taken, tx, srcSlotId, rng.takeAmt, 1);
                        if (taken.status != 0) {
                            out->status = taken.status;
                            out->unk4 = 0;
                            return out;
                        }

                        TransferResult putRes{};
                        g_fn.transferStackToInventory(&putRes, tx, srcSlotId, targetEntityId, &taken.itemId, mode, curIncludeActionbar);
                        if (putRes.status != 0) {
                            out->status = putRes.status;
                            out->unk4 = 0;
                            return out;
                        }
                        if (srcSlots[s].amount == 0) {
                            movedAnything = true;
                        }
                    }
                }
            }
        }

        if (movedAnything || curIncludeActionbar != 0) break;
        curIncludeActionbar = 1;
    }

    out->status = 0;
    out->unk4 = 0;
    return out;
}

StatusResult* Hook_TransferAll(
    StatusResult* out, void* tx, uint32_t sourceEntityId, uint32_t targetEntityId, uint32_t mode, uint8_t includeActionbar
) {
    __try {
        return TransferAllImpl(out, tx, sourceEntityId, targetEntityId, mode, includeActionbar);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        log::Error("SlotLock: exception in Hook_TransferAll, falling back to vanilla");
        return g_origTransferAll(out, tx, sourceEntityId, targetEntityId, mode, includeActionbar);
    }
}

// ============================================================================
// Hook 7: quickMoveActionbarStorage (Shift+Click actionbar <-> storage) — 8-byte StatusResult!
// ============================================================================
StatusResult* QuickMoveImpl(
    StatusResult* out, void* tx, uint32_t targetEntityId, uint64_t sourceSlotId, uint8_t toActionbar
) {
    uint8_t* world = ecs::WorldFromTx(tx);
    if (!world) {
        return g_origQuickMove(out, tx, targetEntityId, sourceSlotId, toActionbar);
    }
    SlotStore::Instance().RegisterWorld(world);

    GetSlotPtrResult srcRes{};
    g_fn.getSlotPtrConst(&srcRes, tx, sourceSlotId);
    if (srcRes.status != 0 || !srcRes.entry) {
        out->status = 0x1F;
        out->unk4 = 0;
        return out;
    }

    SlotEntry* srcEntry = srcRes.entry;
    void* itemRegistry = TxItemRegistry(tx);
    const void* itemInfo = g_fn.getItemInfo(srcEntry->itemId, itemRegistry);
    if (!itemInfo) {
        out->status = 0x1F;
        out->unk4 = 0;
        return out;
    }

    auto* dstInv = static_cast<ecs::InventoryComponent*>(ecs::GetComponent(world, ecs::types::kInventorySetup, targetEntityId));
    if (!dstInv || !dstInv->initialized) {
        out->status = 0x15;
        out->unk4 = 0;
        return out;
    }

    ChunkArray64 targetChunks{};
    g_fn.collectChunks(&targetChunks, tx, dstInv);

    void* worldCtx = *reinterpret_cast<void**>(tx);
    const void* targetEquip = g_fn.getPlayerEquip(worldCtx, TxEquipStorage(tx), targetEntityId);
    if (g_fn.isPlayerEquip(targetEquip)) {
        const uint32_t bar0 = EquipActionbar0(targetEquip);
        const uint32_t bar1 = EquipActionbar1(targetEquip);
        uint64_t writeIdx = 0;
        for (uint64_t i = 0; i < targetChunks.count; ++i) {
            bool isBar = (targetChunks.data[i].chunkEntityId == bar0 || targetChunks.data[i].chunkEntityId == bar1);
            if (isBar == (toActionbar != 0)) {
                targetChunks.data[writeIdx++] = targetChunks.data[i];
            }
        }
        targetChunks.count = writeIdx;
    }

    const uint32_t itemId = srcEntry->itemId;
    const uint16_t maxStack = ItemInfoMaxStack(itemInfo);

    // 1. FIRST PRIORITY: Matching reserved target slots (even if empty!).
    for (uint64_t c = 0; c < targetChunks.count && srcEntry->amount > 0; ++c) {
        SlotEntry* slots = targetChunks.data[c].slots;
        if (!slots) continue;
        const uint32_t cid = targetChunks.data[c].chunkEntityId;
        for (uint8_t s = 0; s < 8 && srcEntry->amount > 0; ++s) {
            uint32_t pinnedId = 0;
            if (!SlotStore::Instance().IsSlotLocked(world, cid, s, &pinnedId, nullptr, targetEquip) ||
                !ItemsMatchForLock(pinnedId, itemId, itemRegistry)) {
                continue;
            }
            if (slots[s].amount == 0 || (slots[s].itemId == itemId && slots[s].amount < maxStack)) {
                TransferResult step{};
                g_fn.transferSlotToSlot(&step, tx, MakeSlotId(cid, s), sourceSlotId, 0);
                if (step.status != 0) {
                    out->status = step.status;
                    out->unk4 = 0;
                    return out;
                }
            }
        }
    }

    // 2. Stack into compatible partial matching stacks, while remembering the first compatible empty slot.
    uint64_t firstEmptySlot = 0;
    for (uint64_t c = 0; c < targetChunks.count && srcEntry->amount > 0; ++c) {
        SlotEntry* slots = targetChunks.data[c].slots;
        if (!slots) continue;
        const uint32_t cid = targetChunks.data[c].chunkEntityId;
        for (uint8_t s = 0; s < 8 && srcEntry->amount > 0; ++s) {
            if (SlotIdIsNull(firstEmptySlot) && slots[s].amount == 0) {
                if (IsTargetSlotCompatibleForAuto(world, cid, s, itemId, targetEquip, itemRegistry)) {
                    firstEmptySlot = MakeSlotId(cid, s);
                }
            }
            if (slots[s].itemId == itemId && slots[s].amount > 0 && slots[s].amount < maxStack) {
                if (!IsTargetSlotCompatibleForAuto(world, cid, s, itemId, targetEquip, itemRegistry)) continue;
                TransferResult step{};
                g_fn.transferSlotToSlot(&step, tx, MakeSlotId(cid, s), sourceSlotId, 0);
                if (step.status != 0) {
                    out->status = step.status;
                    out->unk4 = 0;
                    return out;
                }
            }
        }
    }

    // 3. Remainder -> move into firstEmptySlot (guaranteed unlocked / compatible!).
    if (srcEntry->amount > 0 && !SlotIdIsNull(firstEmptySlot)) {
        TransferResult step{};
        g_fn.transferSlotToSlot(&step, tx, firstEmptySlot, sourceSlotId, 0);
        if (step.status != 0) {
            out->status = step.status;
            out->unk4 = 0;
            return out;
        }
    }

    out->status = 0;
    out->unk4 = 0;
    return out;
}

StatusResult* Hook_QuickMove(
    StatusResult* out, void* tx, uint32_t targetEntityId, uint64_t sourceSlotId, uint8_t toActionbar
) {
    __try {
        return QuickMoveImpl(out, tx, targetEntityId, sourceSlotId, toActionbar);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        log::Error("SlotLock: exception in Hook_QuickMove, falling back to vanilla");
        return g_origQuickMove(out, tx, targetEntityId, sourceSlotId, toActionbar);
    }
}

} // namespace

bool InstallSlotLockHooks(const input::Hotkey& hotkey) {
    g_hotkeyTracker.SetHotkey(hotkey);

    if (!ResolveGameFunctions(g_fn)) {
        log::Error("SlotLock: pattern resolution failed; leaving game untouched");
        return false;
    }

    bool ok = true;
    ok &= hooks::CreateDetour(g_fn.getComponent,              reinterpret_cast<void*>(&Hook_GetComponent),           reinterpret_cast<void**>(&g_origGetComponent));
    ok &= hooks::CreateDetour(g_fn.doItemSlot,                reinterpret_cast<void*>(&Hook_DoItemSlot),             reinterpret_cast<void**>(&g_origDoItemSlot));
    ok &= hooks::CreateDetour(g_fn.doItemSlotMainContent,     reinterpret_cast<void*>(&Hook_DoItemSlotMainContent),  reinterpret_cast<void**>(&g_origDoItemSlotMainContent));
    ok &= hooks::CreateDetour(g_fn.getUiCursorPos,            reinterpret_cast<void*>(&Hook_GetUiCursorPos),         reinterpret_cast<void**>(&g_origGetUiCursorPos));
    ok &= hooks::CreateDetour(g_fn.sortInventory,             reinterpret_cast<void*>(&Hook_SortInventory),          reinterpret_cast<void**>(&g_origSortInventory));
    ok &= hooks::CreateDetour(g_fn.depositOrRefill,           reinterpret_cast<void*>(&Hook_DepositOrRefill),        reinterpret_cast<void**>(&g_origDepositOrRefill));
    ok &= hooks::CreateDetour(g_fn.transferAll,               reinterpret_cast<void*>(&Hook_TransferAll),            reinterpret_cast<void**>(&g_origTransferAll));
    ok &= hooks::CreateDetour(g_fn.addItemToInventory,        reinterpret_cast<void*>(&Hook_AddItemToInventory),     reinterpret_cast<void**>(&g_origAddItemToInventory));
    ok &= hooks::CreateDetour(g_fn.quickMoveActionbarStorage, reinterpret_cast<void*>(&Hook_QuickMove),              reinterpret_cast<void**>(&g_origQuickMove));

    if (!ok) {
        log::Error("SlotLock: one or more MinHook detours failed");
        return false;
    }

    ok &= hooks::RedirectCallSite(g_fn.sortTakeCallSite,       reinterpret_cast<void*>(&Hook_SortTakeItemStack), reinterpret_cast<void**>(&g_origSortTakeItemStack));
    ok &= hooks::RedirectCallSite(g_fn.sortPutSlotKeyCallSite, reinterpret_cast<void*>(&Hook_SortMakeSlotKey),   reinterpret_cast<void**>(&g_origSortMakeSlotKey));
    ok &= hooks::RedirectCallSite(g_fn.sortRollbackCallSite,   reinterpret_cast<void*>(&Hook_SortRollback),      reinterpret_cast<void**>(&g_origSortRollback));

    if (!ok) {
        log::Error("SlotLock: sortInventory call-site redirection failed");
        return false;
    }

    log::Info("SlotLock: all 9 detours + 3 sort call-site hooks installed cleanly");
    return true;
}

} // namespace eqol::slot_lock
