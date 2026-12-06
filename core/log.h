#pragma once

#include <string>

namespace eqol::log {

// Initializes session log file inside dataDir (fresh file per game start).
void Init(const std::wstring& logFilePath);
void Shutdown();

void Info(const char* fmt, ...);
void Warn(const char* fmt, ...);
void Error(const char* fmt, ...);

} // namespace eqol::log
