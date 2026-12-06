#include "modules/slot_lock/game_inventory.h"

#include "core/log.h"
#include "core/scanner.h"

#include <cstring>

namespace eqol::slot_lock {

namespace {

// Verified unique AOB patterns on Enshrouded 1.0.2.x (build 0x6B10442D).
// Wildcards ("??") replace call displacements and volatile stack offsets where appropriate.

constexpr const char* kPatDoItemSlot =
    "48 8B C4 4C 89 40 18 48 89 48 08 55 53 57 41 55 41 56 41 57 48 8D A8 ?? ?? FF FF 48 81 EC ?? ?? 00 00 4C 8B FA";

constexpr const char* kPatDoItemSlotMainContent =
    "48 8B C4 55 41 57 48 8D A8 ?? ?? FF FF 48 81 EC ?? ?? 00 00 48 89 58 E8 4C 8B F9 4C 89 60 D0 48 8D 8D";

constexpr const char* kPatGetUiCursorPos =
    "4C 8B 42 50 49 8B 40 18 F3 41 0F 10 48 2C 0F 28 C1 F3 0F 59 80 ?? ?? ?? ?? F3 0F 59 88 ?? ?? ?? ?? 48 8B C1 F3 41 0F 58 40 30";

constexpr const char* kPatSortInventory =
    "48 89 4C 24 08 55 53 57 41 56 48 8D AC 24 ?? ?? FF FF B8 ?? ?? 00 00 E8 ?? ?? ?? ?? 48 2B E0 48 8B 5A 10 4C 8B F2";

// Inside sortInventory:
//   0x14040379E: C6 44 24 20 01 4C 8B C0 48 8D 95 B0 0E 00 00 48 8D 4C 24 30 E8 ?? ?? ?? ?? (takeItemStack)
constexpr const char* kPatSortTakeCall =
    "C6 44 24 20 01 4C 8B C0 48 8D 95 ?? ?? 00 00 48 8D 4C 24 30 E8 ?? ?? ?? ?? 80 7C 24 30 00";
constexpr size_t kSortTakeCallOffset = 20;

//   0x140403B28: 41 0F B6 D7 49 8B CF 80 E2 07 48 C1 E9 03 48 8B 0C C8 8B 09 E8 ?? ?? ?? ?? 89 7C 24 28 (makeSlotKey)
constexpr const char* kPatSortPutSlotKeyCall =
    "41 0F B6 D7 49 8B CF 80 E2 07 48 C1 E9 03 48 8B 0C C8 8B 09 E8 ?? ?? ?? ?? 89 7C 24 28";
constexpr size_t kSortPutSlotKeyCallOffset = 20;

constexpr const char* kPatDepositOrRefill =
    "48 89 5C 24 18 48 89 4C 24 08 55 56 57 41 54 41 55 41 56 41 57 48 8D AC 24 ?? ?? FF FF 48 81 EC ?? ?? 00 00 48 8B 72 18";

constexpr const char* kPatTransferAll =
    "48 89 4C 24 08 55 53 56 57 41 54 41 56 48 8D AC 24 ?? ?? FF FF 48 81 EC ?? ?? 00 00 48 8B 7A 18";

constexpr const char* kPatAddItemToInventory =
    "48 89 54 24 10 48 89 4C 24 08 55 56 41 54 41 56 48 8D AC 24 ?? ?? FF FF 48 81 EC ?? ?? 00 00 45 8B F0";

constexpr const char* kPatQuickMoveActionbarStorage =
    "48 89 54 24 10 48 89 4C 24 08 55 53 56 41 54 41 55 41 56 41 57 48 8D AC 24 ?? ?? FF FF 48 81 EC ?? ?? 00 00 41 8B D8";

constexpr const char* kPatGetComponent =
    "48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 20 48 8D BA ?? ?? ?? ?? 44 89 44 24 40 48 8B F1 48 8D 54 24 40 48 8B 0F 41 8B D9 48 81 C1 88 00 00 00";

constexpr const char* kPatCollectChunks =
    "48 8B C4 55 48 81 EC ?? ?? 00 00 4C 8B 0A 4D 8B D0 4C 8B 42 18 33 ED 48 89 70 10 48 89 78 18";

constexpr const char* kPatCollectSortedChunks =
    "4C 8B DC 49 89 5B 08 49 89 6B 10 49 89 73 18 57 41 54 41 55 41 56 41 57 48 81 EC ?? ?? 00 00 49";

constexpr const char* kPatTransferSlotToSlot =
    "48 89 5C 24 18 55 56 57 41 56 41 57 48 8B EC 48 81 EC ?? ?? 00 00 49 8B D9 49 8B F8 4C 8B FA 48";

constexpr const char* kPatPutItemInSlot =
    "48 89 5C 24 10 48 89 6C 24 18 48 89 74 24 20 57 41 56 41 57 48 83 EC 30 4D 8B F1 49 8B D8 48 8B";

constexpr const char* kPatGetSlotPtr =
    "48 89 5C 24 08 48 89 74 24 10 57 41 56 41 57 48 83 EC 30 4C 8B F2 C6 44 24 20 FF 48 8B F9 48 8D";

constexpr const char* kPatGetSlotPtrConst =
    "48 8B C4 48 89 58 08 48 89 68 10 48 89 70 18 57 41 56 41 57 48 83 EC 50 4C 8B F2 C6 40 B8 FF 48";

constexpr const char* kPatGetItemInfo =
    "89 4C 24 08 48 83 EC 28 85 C9 74 1B 48 8D 4A 38 48 8D 54 24 30 E8 ?? ?? ?? ?? 48 85 C0 74 08";

constexpr const char* kPatIsSlotEmpty =
    "48 83 EC 28 83 79 04 00 74 24 8B 01 89 44 24 30 85 C0 74 1A 48 8D 4A 38 48 8D 54 24 30 E8";

constexpr const char* kPatIsPlayerEquip =
    "48 85 C9 75 03 32 C0 C3 83 B9 A0 00 00 00 00 0F 95 C0 C3";

constexpr const char* kPatTxAddDeposited =
    "48 89 5C 24 08 48 89 74 24 10 48 89 7C 24 18 83 79 38 00 4C 8B D1 48 8B 79 10 74 57 44 8B 02";

constexpr const char* kPatResolveItemCategory =
    "80 F9 10 77 1C 48 8D 15 ?? ?? ?? ?? 0F B6 C1 8B 84 82 ?? ?? ?? ?? 48 03 C2 FF E0 B0 04 C3 B0 03";

constexpr const char* kPatTakeItemStack =
    "48 89 5C 24 10 48 89 6C 24 18 48 89 74 24 20 57 48 83 EC 50 48 8B F9 41 8B F1 48 8D 4C 24 40 49";

constexpr const char* kPatTakeItemAmount =
    "40 53 55 57 41 54 41 56 48 83 EC 60 48 8B F9 0F 57 C0 48 8D 4C 24 48 45 8B E1 0F 11 44 24 38 49";

// isItemAssignedNpc (0x140D7DBE0): extracts worldNpcRegistryOffset (+0x469DF8) and getNpcSpan (0x140EB8850).
constexpr const char* kPatIsItemAssignedNpc =
    "48 89 5C 24 18 55 57 41 57 48 83 EC 30 48 8B 05 ?? ?? ?? ?? 8B D9 48 8B 88 D0 00 00 00 48 8B 39 48 85 FF 74 04 48 8B 7F 38 48 8B 97 ?? ?? ?? ?? 48 8D 4C 24 20 48 89 74 24 50 4C 89 74 24 58 E8 ?? ?? ?? ??";
constexpr size_t kNpcRegOffDispAt = 44;
constexpr size_t kGetNpcSpanCallAt = 63;

// Inside doItemSlotMainContent (0x140C108DF): extracts globalGameCtxPtr & worldItemRegistryOffset (+0x469DC8).
constexpr const char* kPatCallUiItemRegistryRef =
    "48 8B 05 ?? ?? ?? ?? 49 8B 0F 48 8B 90 D0 00 00 00 48 8B 12 48 85 D2 75 05 49 8B D6 EB 04 48 8B 52 38 48 8B 92 ?? ?? ?? ??";
constexpr size_t kUiGlobalCtxDispAt = 3;
constexpr size_t kUiItemRegOffDispAt = 37;

// Call-site extractors inside already-uniquely-matched functions (100% unambiguous!).
// Inside sortInventory:
//   +0x8CB: 48 8D 8D B0 0E 00 00 E8 ?? ?? ?? ?? EB 6E -> txRollback (0x14041D430)
constexpr const char* kPatCallSortRollback =
    "48 8D 8D B0 0E 00 00 E8 ?? ?? ?? ?? EB 6E";
constexpr size_t kCallSortRollbackOffset = 7;

//   +0x8F1: 48 8D 8D B0 0E 00 00 E8 ?? ?? ?? ?? 4D 85 ED -> txCommit (0x140415110)
constexpr const char* kPatCallSortCommit =
    "48 8D 8D B0 0E 00 00 E8 ?? ?? ?? ?? 4D 85 ED";
constexpr size_t kCallSortCommitOffset = 7;

// Inside depositOrRefill:
//   +0x121: 49 8B 0F E8 ?? ?? ?? ?? 48 8B C8 48 89 44 24 58 -> getPlayerEquip
constexpr const char* kPatCallGetPlayerEquipInDeposit =
    "44 8B C7 49 8B 0F E8 ?? ?? ?? ?? 48 8B C8 48 89 44 24 58";
constexpr size_t kCallGetPlayerEquipOffset = 6;

//   +0x337: 48 8B D0 48 8B CF E8 ?? ?? ?? ?? 84 C0 0F 85 -> isSlotProtectedDeposit
constexpr const char* kPatCallIsSlotProtDeposit =
    "48 8B D0 48 8B CF E8 ?? ?? ?? ?? 84 C0 0F 85";
constexpr size_t kCallIsSlotProtDepositOffset = 6;

//   +0x657: 48 8B 41 10 48 D1 E8 39 41 38 73 11 4C 8B C6 48 8D 54 24 ?? E8 ?? ?? ?? ?? -> txInsertOverflow (0x1403B0080)
constexpr const char* kPatCallTxInsertOverflow =
    "48 8B 41 10 48 D1 E8 39 41 38 73 11 4C 8B C6 48 8D 54 24 ?? E8 ?? ?? ?? ??";
constexpr size_t kCallTxInsertOverflowOffset = 20;

// Inside transferAll:
//   +0x258: 48 8B D0 48 8B CB E8 ?? ?? ?? ?? 84 C0 0F 85 -> isSlotProtectedTransferAll
constexpr const char* kPatCallIsSlotProtTransferAll =
    "48 8B D0 48 8B CB E8 ?? ?? ?? ?? 84 C0 0F 85";
constexpr size_t kCallIsSlotProtTransferAllOffset = 6;

//   +0x40E: 49 8B D6 48 8D 4D A0 E8 ?? ?? ?? ?? 44 8B 4D A8 -> getSlotTransferAmount
constexpr const char* kPatCallGetTransferAmount =
    "49 8B D6 48 8D 4D A0 E8 ?? ?? ?? ?? 44 8B 4D A8";
constexpr size_t kCallGetTransferAmountOffset = 7;

//   +0x486: 48 89 44 24 20 E8 ?? ?? ?? ?? 0F B6 44 24 60 84 C0 -> transferStackToInventory (0x14041A450)
constexpr const char* kPatCallTransferStackToInv =
    "48 89 44 24 20 E8 ?? ?? ?? ?? 0F B6 44 24 60 84 C0";
constexpr size_t kCallTransferStackToInvOffset = 5;

// Inside addItemToInventory:
//   +0x27D: 48 8B CF 88 44 24 20 E8 ?? ?? ?? ?? 48 8B C8 48 C1 E9 20 -> findSpecialSlot
constexpr const char* kPatCallFindSpecialSlot =
    "48 8B CF 88 44 24 20 E8 ?? ?? ?? ?? 48 8B C8 48 C1 E9 20";
constexpr size_t kCallFindSpecialSlotOffset = 7;

uint8_t* RequireUnique(const char* name, const char* pat) {
    uint8_t* addr = scanner::FindUniqueInText(pat);
    if (!addr) {
        log::Error("SlotLock: pattern '%s' failed to match uniquely", name);
    } else {
        const auto& mod = scanner::GetMainModule();
        log::Info("SlotLock: %-28s = +0x%llx", name, static_cast<unsigned long long>(addr - mod.imageBase));
    }
    return addr;
}

uint8_t* ExtractCallInRange(const char* name, uint8_t* fnStart, size_t maxLen, const char* pat, size_t callOff) {
    uint8_t* match = scanner::FindUnique(fnStart, fnStart + maxLen, pat);
    if (!match) {
        log::Error("SlotLock: call pattern '%s' not found in function", name);
        return nullptr;
    }
    uint8_t* target = scanner::ResolveCallTarget(match + callOff);
    if (!target) {
        log::Error("SlotLock: call target '%s' invalid", name);
        return nullptr;
    }
    const auto& mod = scanner::GetMainModule();
    log::Info("SlotLock: %-28s = +0x%llx (via call)", name, static_cast<unsigned long long>(target - mod.imageBase));
    return target;
}

} // namespace

bool ResolveGameFunctions(GameFunctions& out) {
    out = {};

    out.doItemSlot                = RequireUnique("doItemSlot",                kPatDoItemSlot);
    out.doItemSlotMainContent     = RequireUnique("doItemSlotMainContent",     kPatDoItemSlotMainContent);
    out.getUiCursorPos            = RequireUnique("getUiCursorPos",            kPatGetUiCursorPos);
    out.sortInventory             = RequireUnique("sortInventory",             kPatSortInventory);
    out.depositOrRefill           = RequireUnique("depositOrRefill",           kPatDepositOrRefill);
    out.transferAll               = RequireUnique("transferAll",               kPatTransferAll);
    out.addItemToInventory        = RequireUnique("addItemToInventory",        kPatAddItemToInventory);
    out.quickMoveActionbarStorage = RequireUnique("quickMoveActionbarStorage", kPatQuickMoveActionbarStorage);
    out.getComponent              = RequireUnique("getComponent",              kPatGetComponent);

    out.collectChunks         = reinterpret_cast<CollectChunksFn>(RequireUnique("collectChunks", kPatCollectChunks));
    out.collectSortedChunks   = reinterpret_cast<CollectSortedChunksFn>(RequireUnique("collectSortedChunks", kPatCollectSortedChunks));
    out.transferSlotToSlot    = reinterpret_cast<TransferSlotToSlotFn>(RequireUnique("transferSlotToSlot", kPatTransferSlotToSlot));
    out.putItemInSlot         = reinterpret_cast<PutItemInSlotFn>(RequireUnique("putItemInSlot", kPatPutItemInSlot));
    out.getSlotPtr            = reinterpret_cast<GetSlotPtrFn>(RequireUnique("getSlotPtr", kPatGetSlotPtr));
    out.getSlotPtrConst       = reinterpret_cast<GetSlotPtrFn>(RequireUnique("getSlotPtrConst", kPatGetSlotPtrConst));
    out.getItemInfo           = reinterpret_cast<GetItemInfoFn>(RequireUnique("getItemInfo", kPatGetItemInfo));
    out.isSlotEmpty           = reinterpret_cast<IsSlotEmptyFn>(RequireUnique("isSlotEmpty", kPatIsSlotEmpty));
    out.isPlayerEquip         = reinterpret_cast<IsPlayerEquipFn>(RequireUnique("isPlayerEquip", kPatIsPlayerEquip));
    out.txAddDeposited        = reinterpret_cast<TxAddDepositedFn>(RequireUnique("txAddDeposited", kPatTxAddDeposited));
    out.resolveItemCategory   = reinterpret_cast<ResolveItemCategoryFn>(RequireUnique("resolveItemCategory", kPatResolveItemCategory));
    out.takeItemStack         = reinterpret_cast<TakeItemStackFn>(RequireUnique("takeItemStack", kPatTakeItemStack));
    out.takeItemAmount        = reinterpret_cast<TakeItemAmountFn>(RequireUnique("takeItemAmount", kPatTakeItemAmount));

    if (!out.doItemSlot || !out.doItemSlotMainContent || !out.getUiCursorPos || !out.sortInventory ||
        !out.depositOrRefill || !out.transferAll || !out.addItemToInventory ||
        !out.quickMoveActionbarStorage || !out.getComponent ||
        !out.collectChunks || !out.collectSortedChunks || !out.transferSlotToSlot ||
        !out.putItemInSlot || !out.getSlotPtr || !out.getSlotPtrConst ||
        !out.getItemInfo || !out.isSlotEmpty || !out.isPlayerEquip ||
        !out.txAddDeposited || !out.resolveItemCategory || !out.takeItemStack || !out.takeItemAmount) {
        return false;
    }

    // Extract sortInventory's internal call sites and verify their targets.
    uint8_t* sortTakeMatch = scanner::FindUnique(out.sortInventory, out.sortInventory + 0xB00, kPatSortTakeCall);
    uint8_t* sortPutKeyMatch = scanner::FindUnique(out.sortInventory, out.sortInventory + 0xB00, kPatSortPutSlotKeyCall);
    uint8_t* sortRollbackMatch = scanner::FindUnique(out.sortInventory, out.sortInventory + 0xB00, kPatCallSortRollback);
    if (!sortTakeMatch || !sortPutKeyMatch || !sortRollbackMatch) {
        log::Error("SlotLock: failed to locate sortInventory internal call sites");
        return false;
    }
    out.sortTakeCallSite = sortTakeMatch + kSortTakeCallOffset;
    out.sortPutSlotKeyCallSite = sortPutKeyMatch + kSortPutSlotKeyCallOffset;
    out.sortRollbackCallSite = sortRollbackMatch + kCallSortRollbackOffset;

    if (scanner::ResolveCallTarget(out.sortTakeCallSite) != reinterpret_cast<uint8_t*>(out.takeItemStack)) {
        log::Error("SlotLock: sortInventory take call target mismatch");
        return false;
    }
    out.makeSlotKey = reinterpret_cast<MakeSlotKeyFn>(scanner::ResolveCallTarget(out.sortPutSlotKeyCallSite));
    if (!out.makeSlotKey) {
        log::Error("SlotLock: sortInventory makeSlotKey target invalid");
        return false;
    }
    out.txCommit = reinterpret_cast<TxFinishFn>(
        ExtractCallInRange("txCommit", out.sortInventory, 0xB00, kPatCallSortCommit, kCallSortCommitOffset)
    );
    if (!out.txCommit) {
        return false;
    }

    // Extract unambiguous helper targets from inside our uniquely-matched functions.
    out.getPlayerEquip = reinterpret_cast<GetPlayerEquipFn>(
        ExtractCallInRange("getPlayerEquip", out.depositOrRefill, 0x200, kPatCallGetPlayerEquipInDeposit, kCallGetPlayerEquipOffset)
    );
    out.isSlotProtectedDeposit = reinterpret_cast<IsSlotProtectedFn>(
        ExtractCallInRange("isSlotProtectedDeposit", out.depositOrRefill, 0x500, kPatCallIsSlotProtDeposit, kCallIsSlotProtDepositOffset)
    );
    out.txInsertOverflow = reinterpret_cast<TxInsertOverflowFn>(
        ExtractCallInRange("txInsertOverflow", out.depositOrRefill, 0x780, kPatCallTxInsertOverflow, kCallTxInsertOverflowOffset)
    );
    out.isSlotProtectedTransferAll = reinterpret_cast<IsSlotProtectedFn>(
        ExtractCallInRange("isSlotProtectedTransferAll", out.transferAll, 0x380, kPatCallIsSlotProtTransferAll, kCallIsSlotProtTransferAllOffset)
    );
    out.getSlotTransferAmount = reinterpret_cast<GetSlotTransferAmountFn>(
        ExtractCallInRange("getSlotTransferAmount", out.transferAll, 0x550, kPatCallGetTransferAmount, kCallGetTransferAmountOffset)
    );
    out.transferStackToInventory = reinterpret_cast<TransferStackToInventoryFn>(
        ExtractCallInRange("transferStackToInventory", out.transferAll, 0x550, kPatCallTransferStackToInv, kCallTransferStackToInvOffset)
    );
    out.findSpecialSlot = reinterpret_cast<FindSpecialSlotFn>(
        ExtractCallInRange("findSpecialSlot", out.addItemToInventory, 0x350, kPatCallFindSpecialSlot, kCallFindSpecialSlotOffset)
    );

    if (!out.getPlayerEquip || !out.isSlotProtectedDeposit || !out.txInsertOverflow ||
        !out.isSlotProtectedTransferAll || !out.getSlotTransferAmount ||
        !out.transferStackToInventory || !out.findSpecialSlot) {
        return false;
    }

    // Optional (graceful fallback): resolve global ItemRegistry & NpcRegistry for default Summoning Staff ghost icon.
    if (uint8_t* uiRegMatch = scanner::FindUnique(out.doItemSlotMainContent, out.doItemSlotMainContent + 0x600, kPatCallUiItemRegistryRef)) {
        int32_t ripDisp = 0;
        uint32_t regOff = 0;
        std::memcpy(&ripDisp, uiRegMatch + kUiGlobalCtxDispAt, sizeof(ripDisp));
        std::memcpy(&regOff, uiRegMatch + kUiItemRegOffDispAt, sizeof(regOff));
        out.globalGameCtxPtr = reinterpret_cast<uint8_t**>(uiRegMatch + kUiGlobalCtxDispAt + 4 + ripDisp);
        out.worldItemRegistryOffset = regOff;
        const auto& mod = scanner::GetMainModule();
        log::Info(
            "SlotLock: uiItemRegistry               = ctx+0x%llx off=0x%x",
            static_cast<unsigned long long>(reinterpret_cast<uint8_t*>(out.globalGameCtxPtr) - mod.imageBase),
            out.worldItemRegistryOffset
        );
    }
    if (uint8_t* npcFn = scanner::FindUniqueInText(kPatIsItemAssignedNpc)) {
        uint32_t npcRegOff = 0;
        std::memcpy(&npcRegOff, npcFn + kNpcRegOffDispAt, sizeof(npcRegOff));
        uint8_t* spanFn = scanner::ResolveCallTarget(npcFn + kGetNpcSpanCallAt);
        if (spanFn && npcRegOff != 0) {
            out.worldNpcRegistryOffset = npcRegOff;
            out.getNpcSpan = reinterpret_cast<GetNpcSpanFn>(spanFn);
            const auto& mod = scanner::GetMainModule();
            log::Info(
                "SlotLock: getNpcSpan                   = +0x%llx npcRegOff=0x%x",
                static_cast<unsigned long long>(spanFn - mod.imageBase),
                out.worldNpcRegistryOffset
            );
        }
    }

    return true;
}

} // namespace eqol::slot_lock
