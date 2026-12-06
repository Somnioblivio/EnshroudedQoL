#include "core/config.h"

#include <shlobj.h>
#include <cstdlib>

namespace eqol::config {

namespace {

std::wstring g_dllDir;
std::wstring g_dataDir;
std::wstring g_configPath;

constexpr const char* kDefaultIni =
    "; ============================================================================\r\n"
    "; EnshroudedQoL - Modular Quality-of-Life Suite for Enshrouded 1.0.2.x\r\n"
    "; Auto-generated outside the game folder to stay 100% Vortex & update safe.\r\n"
    "; Restart the game after editing settings.\r\n"
    "; ============================================================================\r\n"
    "\r\n"
    "[modules]\r\n"
    "; Toggle individual feature modules (1 = enabled, 0 = disabled).\r\n"
    "slot_lock=1\r\n"
    "\r\n"
    "[slot_lock]\r\n"
    "; Hotkey pressed while hovering any inventory slot to lock/unlock it.\r\n"
    "; Examples: MBUTTON (middle mouse), XBUTTON1, XBUTTON2, K, L, ALT+L, CTRL+K\r\n"
    "hotkey=MBUTTON\r\n"
    "\r\n"
    "; Opacity of the faded ghost item icon shown when a reserved slot hits 0.\r\n"
    "; Range: 0.10 to 0.90 (0.0 disables the ghost icon).\r\n"
    "ghost_opacity=0.35\r\n"
    "\r\n"
    "; Protect locked backpack/hotbar slots from Deposit Stacks (R), Deposit All,\r\n"
    "; and Quick Stack Stations (1 = protected, 0 = allow depositing out).\r\n"
    "protect_player_slots=1\r\n"
    "\r\n"
    "; Deposit Stacks (R) & Quick Stack Stations refill empty reserved chest slots.\r\n"
    "deposit_empty_reserved=1\r\n"
    "\r\n"
    "; Refill (F) pulls matching items into empty reserved backpack/hotbar slots.\r\n"
    "refill_empty_reserved=1\r\n"
    "\r\n"
    "; Block automated transfers (Sort, Deposit, Refill, Quick Move, Pickup) from\r\n"
    "; placing mismatched items into reserved slots. Manual drag-and-drop still works.\r\n"
    "block_mismatched_auto=1\r\n";

bool DirectoryExists(const std::wstring& path) {
    DWORD attrs = GetFileAttributesW(path.c_str());
    return attrs != INVALID_FILE_ATTRIBUTES && (attrs & FILE_ATTRIBUTE_DIRECTORY) != 0;
}

void EnsureDefaultIni() {
    HANDLE hFile = CreateFileW(
        g_configPath.c_str(),
        GENERIC_WRITE,
        0,
        nullptr,
        CREATE_NEW,
        FILE_ATTRIBUTE_NORMAL,
        nullptr
    );
    if (hFile != INVALID_HANDLE_VALUE) {
        DWORD written = 0;
        WriteFile(hFile, kDefaultIni, static_cast<DWORD>(std::strlen(kDefaultIni)), &written, nullptr);
        CloseHandle(hFile);
    }
}

std::wstring Utf8ToWide(const char* s) {
    if (!s || !*s) return {};
    int len = MultiByteToWideChar(CP_UTF8, 0, s, -1, nullptr, 0);
    if (len <= 1) return {};
    std::wstring out(static_cast<size_t>(len - 1), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s, -1, out.data(), len);
    return out;
}

std::string WideToUtf8(const std::wstring& w) {
    if (w.empty()) return {};
    int len = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), -1, nullptr, 0, nullptr, nullptr);
    if (len <= 1) return {};
    std::string out(static_cast<size_t>(len - 1), '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.c_str(), -1, out.data(), len, nullptr, nullptr);
    return out;
}

} // namespace

bool Init(HMODULE selfModule) {
    wchar_t modPath[MAX_PATH] = {};
    DWORD len = GetModuleFileNameW(selfModule, modPath, MAX_PATH);
    if (len > 0 && len < MAX_PATH) {
        std::wstring full(modPath, len);
        size_t pos = full.find_last_of(L"\\/");
        if (pos != std::wstring::npos) {
            g_dllDir = full.substr(0, pos);
        }
    }

    // Optional portable mode: if user manually created <dll_dir>\EnshroudedQoL, use it.
    if (!g_dllDir.empty()) {
        std::wstring portableDir = g_dllDir + L"\\EnshroudedQoL";
        if (DirectoryExists(portableDir)) {
            g_dataDir = portableDir;
        }
    }

    // Default Vortex-safe location: %LOCALAPPDATA%\EnshroudedQoL
    if (g_dataDir.empty()) {
        PWSTR localAppData = nullptr;
        if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData, KF_FLAG_CREATE, nullptr, &localAppData)) &&
            localAppData) {
            g_dataDir = std::wstring(localAppData) + L"\\EnshroudedQoL";
            CoTaskMemFree(localAppData);
        } else if (!g_dllDir.empty()) {
            g_dataDir = g_dllDir + L"\\EnshroudedQoL";
        }
    }

    if (g_dataDir.empty()) {
        return false;
    }

    CreateDirectoryW(g_dataDir.c_str(), nullptr);
    g_configPath = g_dataDir + L"\\EnshroudedQoL.ini";
    EnsureDefaultIni();
    return true;
}

const std::wstring& GetDataDir() { return g_dataDir; }
const std::wstring& GetConfigPath() { return g_configPath; }
const std::wstring& GetDllDir() { return g_dllDir; }

std::string GetString(const char* section, const char* key, const char* defaultValue) {
    if (g_configPath.empty()) return defaultValue ? defaultValue : "";
    wchar_t buf[256] = {};
    std::wstring wSec = Utf8ToWide(section);
    std::wstring wKey = Utf8ToWide(key);
    std::wstring wDef = Utf8ToWide(defaultValue ? defaultValue : "");
    GetPrivateProfileStringW(wSec.c_str(), wKey.c_str(), wDef.c_str(), buf, 256, g_configPath.c_str());
    return WideToUtf8(buf);
}

int GetInt(const char* section, const char* key, int defaultValue) {
    if (g_configPath.empty()) return defaultValue;
    std::wstring wSec = Utf8ToWide(section);
    std::wstring wKey = Utf8ToWide(key);
    return static_cast<int>(GetPrivateProfileIntW(wSec.c_str(), wKey.c_str(), defaultValue, g_configPath.c_str()));
}

bool GetBool(const char* section, const char* key, bool defaultValue) {
    return GetInt(section, key, defaultValue ? 1 : 0) != 0;
}

float GetFloat(const char* section, const char* key, float defaultValue) {
    std::string val = GetString(section, key, "");
    if (val.empty()) return defaultValue;
    char* end = nullptr;
    float parsed = std::strtof(val.c_str(), &end);
    return (end && end != val.c_str()) ? parsed : defaultValue;
}

} // namespace eqol::config
