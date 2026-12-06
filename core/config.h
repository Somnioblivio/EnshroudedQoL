#pragma once

#include <windows.h>
#include <string>

namespace eqol::config {

// Resolves Vortex-safe user data directory (%LOCALAPPDATA%\EnshroudedQoL\ by default,
// or <dll_dir>\EnshroudedQoL\ if that folder was manually created for portable mode)
// and auto-generates EnshroudedQoL.ini on first launch.
bool Init(HMODULE selfModule);

const std::wstring& GetDataDir();
const std::wstring& GetConfigPath();
const std::wstring& GetDllDir();

bool GetBool(const char* section, const char* key, bool defaultValue);
int GetInt(const char* section, const char* key, int defaultValue);
float GetFloat(const char* section, const char* key, float defaultValue);
std::string GetString(const char* section, const char* key, const char* defaultValue);

} // namespace eqol::config
