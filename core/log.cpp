#include "core/log.h"

#include <windows.h>
#include <cstdarg>
#include <cstdio>

namespace eqol::log {

namespace {
SRWLOCK g_lock = SRWLOCK_INIT;
std::wstring g_logPath;
bool g_fresh = true;

void WriteLine(const char* level, const char* fmt, va_list args) {
    AcquireSRWLockExclusive(&g_lock);
    if (g_logPath.empty()) {
        ReleaseSRWLockExclusive(&g_lock);
        return;
    }

    SYSTEMTIME st{};
    GetLocalTime(&st);

    char msg[1024];
    int n = std::vsnprintf(msg, sizeof(msg), fmt, args);
    if (n < 0) {
        ReleaseSRWLockExclusive(&g_lock);
        return;
    }

    char line[1152];
    int len = std::snprintf(
        line, sizeof(line),
        "%02u:%02u:%02u.%03u [%s] %s\r\n",
        st.wHour, st.wMinute, st.wSecond, st.wMilliseconds,
        level, msg
    );
    if (len <= 0) {
        ReleaseSRWLockExclusive(&g_lock);
        return;
    }

    HANDLE hFile = CreateFileW(
        g_logPath.c_str(),
        g_fresh ? GENERIC_WRITE : FILE_APPEND_DATA,
        FILE_SHARE_READ | FILE_SHARE_WRITE,
        nullptr,
        g_fresh ? CREATE_ALWAYS : OPEN_ALWAYS,
        FILE_ATTRIBUTE_NORMAL,
        nullptr
    );
    if (hFile != INVALID_HANDLE_VALUE) {
        g_fresh = false;
        DWORD written = 0;
        WriteFile(hFile, line, static_cast<DWORD>(len), &written, nullptr);
        CloseHandle(hFile);
    }

    ReleaseSRWLockExclusive(&g_lock);
}
} // namespace

void Init(const std::wstring& logFilePath) {
    AcquireSRWLockExclusive(&g_lock);
    g_logPath = logFilePath;
    g_fresh = true;
    ReleaseSRWLockExclusive(&g_lock);
}

void Shutdown() {
    AcquireSRWLockExclusive(&g_lock);
    g_logPath.clear();
    ReleaseSRWLockExclusive(&g_lock);
}

void Info(const char* fmt, ...) {
    va_list args;
    va_start(args, fmt);
    WriteLine("INFO", fmt, args);
    va_end(args);
}

void Warn(const char* fmt, ...) {
    va_list args;
    va_start(args, fmt);
    WriteLine("WARN", fmt, args);
    va_end(args);
}

void Error(const char* fmt, ...) {
    va_list args;
    va_start(args, fmt);
    WriteLine("ERROR", fmt, args);
    va_end(args);
}

} // namespace eqol::log
