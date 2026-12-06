#include <windows.h>
#include <cstdint>
#include <string>

#include "core/config.h"
#include "core/ecs.h"
#include "core/hooks.h"
#include "core/log.h"
#include "core/module.h"
#include "core/scanner.h"
#include "modules/slot_lock/slot_lock_module.h"

#include "core/proxy/powrprof_names.inc"

extern "C" {
FARPROC g_powrprofProcs[kPowrprofExportCount] = {};
}

namespace {

INIT_ONCE g_powrprofInitOnce = INIT_ONCE_STATIC_INIT;
HMODULE g_realPowrprof = nullptr;
bool g_suiteBooted = false;

LONG WINAPI FallbackProcStub() {
    return ERROR_CALL_NOT_IMPLEMENTED;
}

BOOL CALLBACK InitSystemPowrprofOnce(PINIT_ONCE, PVOID, PVOID*) {
    wchar_t sysDir[MAX_PATH] = {};
    UINT len = GetSystemDirectoryW(sysDir, MAX_PATH);
    if (len > 0 && len + 16 < MAX_PATH) {
        std::wstring realPath(sysDir, len);
        realPath += L"\\powrprof.dll";
        g_realPowrprof = LoadLibraryW(realPath.c_str());
    }

    for (size_t i = 0; i < kPowrprofExportCount; ++i) {
        FARPROC p = g_realPowrprof ? GetProcAddress(g_realPowrprof, kPowrprofExportNames[i]) : nullptr;
        g_powrprofProcs[i] = p ? p : reinterpret_cast<FARPROC>(&FallbackProcStub);
    }
    return TRUE;
}

void EnsureSystemPowrprofLoaded() {
    InitOnceExecuteOnce(&g_powrprofInitOnce, InitSystemPowrprofOnce, nullptr, nullptr);
}

bool IsTargetGameProcess() {
    wchar_t exePath[MAX_PATH] = {};
    DWORD len = GetModuleFileNameW(nullptr, exePath, MAX_PATH);
    if (len == 0 || len >= MAX_PATH) return false;

    std::wstring path(exePath, len);
    size_t slash = path.find_last_of(L"\\/");
    std::wstring name = (slash != std::wstring::npos) ? path.substr(slash + 1) : path;
    for (wchar_t& c : name) {
        if (c >= L'A' && c <= L'Z') c = static_cast<wchar_t>(c - L'A' + L'a');
    }
    return name == L"enshrouded.exe";
}

void BootSuite(HMODULE selfModule) {
    if (!IsTargetGameProcess()) {
        return;
    }

    if (!eqol::config::Init(selfModule)) {
        return;
    }

    eqol::log::Init(eqol::config::GetDataDir() + L"\\EnshroudedQoL.log");
    eqol::log::Info("=== EnshroudedQoL v0.1.11 starting (proxy: powrprof.dll) ===");

    if (!eqol::scanner::Init()) {
        eqol::log::Error("Failed to locate main executable .text section; suite inactive");
        return;
    }

    const auto& mod = eqol::scanner::GetMainModule();
    eqol::log::Info(
        "Game image: base=%p size=0x%zx timestamp=0x%08X",
        mod.imageBase, mod.imageSize, mod.timestamp
    );

    if (!eqol::hooks::Init()) {
        eqol::log::Error("Hook subsystem failed to initialize; suite inactive");
        return;
    }

    if (!eqol::ecs::Init()) {
        eqol::log::Warn("ECS subsystem did not match this build; dependent modules will skip safely");
    }

    // Register modular QoL features here (Leatrix-style kitchen sink registry).
    auto& reg = eqol::ModuleRegistry::Instance();
    reg.Register(std::make_unique<eqol::slot_lock::SlotLockModule>());
    reg.InitAllEnabled();

    if (!eqol::hooks::EnableAllDetours()) {
        eqol::log::Error("EnableAllDetours failed");
    }

    g_suiteBooted = true;
    eqol::log::Info("=== EnshroudedQoL initialization complete ===");
}

void ShutdownSuite() {
    if (!g_suiteBooted) return;
    g_suiteBooted = false;
    eqol::ModuleRegistry::Instance().ShutdownAll();
    eqol::hooks::Shutdown();
    eqol::log::Info("=== EnshroudedQoL shut down cleanly ===");
    eqol::log::Shutdown();
}

DWORD WINAPI InitThreadProc(LPVOID param) {
    HMODULE selfModule = static_cast<HMODULE>(param);
    EnsureSystemPowrprofLoaded();
    BootSuite(selfModule);
    return 0;
}

} // namespace

extern "C" FARPROC EqolResolvePowrprofProc(uint32_t index) {
    EnsureSystemPowrprofLoaded();
    if (index < kPowrprofExportCount && g_powrprofProcs[index]) {
        return g_powrprofProcs[index];
    }
    return reinterpret_cast<FARPROC>(&FallbackProcStub);
}

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, LPVOID reserved) {
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(instance);
        // Never hold the Windows Loader Lock while loading system DLLs, shell folders, or MinHook.
        HANDLE hThread = CreateThread(nullptr, 0, InitThreadProc, instance, 0, nullptr);
        if (hThread) {
            CloseHandle(hThread);
        }
    } else if (reason == DLL_PROCESS_DETACH) {
        if (!reserved) {
            ShutdownSuite();
            if (g_realPowrprof) {
                FreeLibrary(g_realPowrprof);
                g_realPowrprof = nullptr;
            }
        }
    }
    return TRUE;
}
