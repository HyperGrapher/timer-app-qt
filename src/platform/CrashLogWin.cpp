#include "platform/CrashLog.h"

#define NOMINMAX
#include <windows.h>

#include <cstdint>
#include <cstdio>
#include <string>

namespace {

std::wstring g_logPath;

LONG WINAPI writeCrashAndContinue(EXCEPTION_POINTERS *info)
{
    const HANDLE file = CreateFileW(g_logPath.c_str(), FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                                    OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file != INVALID_HANDLE_VALUE) {
        char text[240];
        // The offset inside TimerTool.exe lets the crash be matched to a function afterwards.
        const auto base = reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr));
        const auto address = reinterpret_cast<std::uintptr_t>(info->ExceptionRecord->ExceptionAddress);
        const int length = std::snprintf(text, sizeof(text),
                                         "FATAL: unhandled exception 0x%08lX at %p (module base %p, offset 0x%llX)\r\n",
                                         static_cast<unsigned long>(info->ExceptionRecord->ExceptionCode),
                                         info->ExceptionRecord->ExceptionAddress, reinterpret_cast<void *>(base),
                                         static_cast<unsigned long long>(address - base));
        DWORD written = 0;
        WriteFile(file, text, static_cast<DWORD>(length), &written, nullptr);
        CloseHandle(file);
    }
    return EXCEPTION_CONTINUE_SEARCH; // let Windows handle the crash as usual
}

} // namespace

namespace CrashLog {

void install(const QString &logFilePath)
{
    g_logPath = logFilePath.toStdWString();
    SetUnhandledExceptionFilter(writeCrashAndContinue);
}

} // namespace CrashLog
