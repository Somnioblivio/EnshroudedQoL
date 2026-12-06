#include "core/hooks.h"
#include "core/log.h"
#include "core/scanner.h"

#include <windows.h>
#include <MinHook.h>
#include <cstring>
#include <vector>

namespace eqol::hooks {

namespace {

struct CallPatchRecord {
    uint8_t* callSite = nullptr;
    int32_t originalDisp = 0;
};

bool g_initialized = false;
uint8_t* g_stubPage = nullptr;
size_t g_stubOffset = 0;
constexpr size_t kStubPageSize = 4096;
constexpr size_t kJumpStubSize = 16; // FF 25 00 00 00 00 <8-byte addr> + 2 pad
std::vector<CallPatchRecord> g_callPatches;

bool EnsureStubPage() {
    if (g_stubPage) return true;

    const auto& mod = scanner::GetMainModule();
    if (!mod.imageBase || mod.imageSize == 0) return false;

    SYSTEM_INFO si{};
    GetSystemInfo(&si);
    const uintptr_t gran = si.dwAllocationGranularity;
    const uintptr_t base = reinterpret_cast<uintptr_t>(mod.imageBase);

    // Search forward within +1.75GB of image base so rel32 always reaches.
    uintptr_t start = (base + mod.imageSize + gran) & ~(gran - 1);
    for (uintptr_t addr = start; addr < base + 0x70000000ULL; addr += gran) {
        void* p = VirtualAlloc(reinterpret_cast<void*>(addr), kStubPageSize, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE);
        if (p) {
            g_stubPage = static_cast<uint8_t*>(p);
            g_stubOffset = 0;
            return true;
        }
    }

    // Fallback: search backward within -1.75GB.
    if (base > 0x70000000ULL) {
        uintptr_t lo = base - 0x70000000ULL;
        for (uintptr_t addr = (base - gran) & ~(gran - 1); addr >= lo; addr -= gran) {
            void* p = VirtualAlloc(reinterpret_cast<void*>(addr), kStubPageSize, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE);
            if (p) {
                g_stubPage = static_cast<uint8_t*>(p);
                g_stubOffset = 0;
                return true;
            }
        }
    }

    return false;
}

} // namespace

bool Init() {
    if (g_initialized) return true;
    MH_STATUS st = MH_Initialize();
    if (st != MH_OK && st != MH_ERROR_ALREADY_INITIALIZED) {
        log::Error("MinHook init failed (status=%d)", static_cast<int>(st));
        return false;
    }
    g_initialized = true;
    return true;
}

void Shutdown() {
    // Restore call-site patches first.
    for (const auto& rec : g_callPatches) {
        DWORD oldProt = 0;
        if (VirtualProtect(rec.callSite, 5, PAGE_EXECUTE_READWRITE, &oldProt)) {
            std::memcpy(rec.callSite + 1, &rec.originalDisp, sizeof(rec.originalDisp));
            VirtualProtect(rec.callSite, 5, oldProt, &oldProt);
            FlushInstructionCache(GetCurrentProcess(), rec.callSite, 5);
        }
    }
    g_callPatches.clear();

    if (g_initialized) {
        MH_DisableHook(MH_ALL_HOOKS);
        MH_Uninitialize();
        g_initialized = false;
    }

    if (g_stubPage) {
        VirtualFree(g_stubPage, 0, MEM_RELEASE);
        g_stubPage = nullptr;
        g_stubOffset = 0;
    }
}

bool CreateDetour(void* target, void* detour, void** originalOut) {
    if (!g_initialized || !target || !detour) return false;
    MH_STATUS st = MH_CreateHook(target, detour, originalOut);
    if (st != MH_OK) {
        log::Error("MH_CreateHook failed for %p (status=%d)", target, static_cast<int>(st));
        return false;
    }
    return true;
}

bool EnableAllDetours() {
    if (!g_initialized) return false;
    MH_STATUS st = MH_EnableHook(MH_ALL_HOOKS);
    if (st != MH_OK) {
        log::Error("MH_EnableHook(MH_ALL_HOOKS) failed (status=%d)", static_cast<int>(st));
        return false;
    }
    return true;
}

bool RedirectCallSite(uint8_t* callSite, void* newTarget, void** originalTargetOut) {
    if (!callSite || !newTarget || callSite[0] != 0xE8) {
        log::Error("RedirectCallSite: invalid call site %p", callSite);
        return false;
    }

    if (!EnsureStubPage() || g_stubOffset + kJumpStubSize > kStubPageSize) {
        log::Error("RedirectCallSite: stub page unavailable/full");
        return false;
    }

    int32_t oldDisp = 0;
    std::memcpy(&oldDisp, callSite + 1, sizeof(oldDisp));
    if (originalTargetOut) {
        *originalTargetOut = callSite + 5 + oldDisp;
    }

    uint8_t* stub = g_stubPage + g_stubOffset;
    g_stubOffset += kJumpStubSize;

    // FF 25 00 00 00 00 <64-bit target>
    stub[0] = 0xFF;
    stub[1] = 0x25;
    uint32_t zero = 0;
    std::memcpy(stub + 2, &zero, sizeof(zero));
    std::memcpy(stub + 6, &newTarget, sizeof(newTarget));
    stub[14] = 0xCC;
    stub[15] = 0xCC;
    FlushInstructionCache(GetCurrentProcess(), stub, kJumpStubSize);

    int64_t rel = reinterpret_cast<intptr_t>(stub) - reinterpret_cast<intptr_t>(callSite + 5);
    if (rel < INT32_MIN || rel > INT32_MAX) {
        log::Error("RedirectCallSite: stub out of rel32 range");
        return false;
    }

    DWORD oldProt = 0;
    if (!VirtualProtect(callSite, 5, PAGE_EXECUTE_READWRITE, &oldProt)) {
        log::Error("RedirectCallSite: VirtualProtect failed at %p", callSite);
        return false;
    }
    int32_t newDisp = static_cast<int32_t>(rel);
    std::memcpy(callSite + 1, &newDisp, sizeof(newDisp));
    VirtualProtect(callSite, 5, oldProt, &oldProt);
    FlushInstructionCache(GetCurrentProcess(), callSite, 5);

    g_callPatches.push_back({callSite, oldDisp});
    return true;
}

} // namespace eqol::hooks
