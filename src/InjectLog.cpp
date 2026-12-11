#include "pch.h"
#include "InjectLog.h"
#include "inject.h"

#include <cstdio>
#include <cstdarg>

namespace {
CRITICAL_SECTION g_cs;
bool g_csInit = false;
FILE* g_logFile = nullptr;
bool g_console = false;

void EnsureInit() {
    if (!g_csInit) {
        InitializeCriticalSection(&g_cs);
        g_csInit = true;
    }
}

const wchar_t* LogPath() {
    static wchar_t path[MAX_PATH] = {0};
    if (path[0] == 0) {
        wchar_t exe[MAX_PATH] = {0};
        GetModuleFileNameW(NULL, exe, MAX_PATH);
        wchar_t* slash = wcsrchr(exe, L'\\');
        size_t dirLen = slash ? (size_t)(slash - exe + 1) : 0;
        wcsncpy(path, exe, dirLen);
        path[dirLen] = 0;
        switch (InjectorMachine()) {
        case IMAGE_FILE_MACHINE_I386:  wcscat(path, L"fateInjector_x86.log"); break;
        case IMAGE_FILE_MACHINE_ARMNT: wcscat(path, L"fateInjector_ARM32.log"); break;
        default:                       wcscat(path, L"fateInjector.log"); break;
        }
    }
    return path;
}
}  // namespace

void InjLogInit() {
    EnsureInit();
    EnterCriticalSection(&g_cs);
    // "CMD на заднем плане": отдельная консоль с логами попыток.
    if (!g_console) {
        HANDLE hout = GetStdHandle(STD_OUTPUT_HANDLE);
        DWORD kind = (hout && hout != INVALID_HANDLE_VALUE) ? GetFileType(hout) : FILE_TYPE_UNKNOWN;
        if (kind == FILE_TYPE_PIPE || kind == FILE_TYPE_DISK) {
            // stdout уже труба родителя (CLI из cmd). Не подменяем её на CONOUT$.
            g_console = true;
        } else if (AttachConsole(ATTACH_PARENT_PROCESS) || GetConsoleWindow() != NULL || AllocConsole()) {
            g_console = true;
            FILE* f = nullptr;
            freopen_s(&f, "CONOUT$", "w", stdout);
            freopen_s(&f, "CONOUT$", "w", stderr);
        }
    }
    if (!g_logFile) {
        // UTF-8 без BOM старые вьюверы показывают как ???? — пишем BOM при создании.
        DWORD attrs = GetFileAttributesW(LogPath());
        bool isNew = (attrs == INVALID_FILE_ATTRIBUTES);
        _wfopen_s(&g_logFile, LogPath(), L"a, ccs=UTF-8");
        if (g_logFile && isNew) {
            // ccs=UTF-8 уже ставит BOM при записи wchar, но для пустого файла
            // дописываем явно чтобы старые блокноты сразу детектили UTF-8.
            static const unsigned char bom[3] = {0xEF, 0xBB, 0xBF};
            fwrite(bom, 1, 3, g_logFile);
            fflush(g_logFile);
        }
    }
    LeaveCriticalSection(&g_cs);
    InjLog(L"===== fateInjector %s log started =====", InjectorArchName());
}

void InjLog(const wchar_t* fmt, ...) {
    EnsureInit();
    wchar_t buf[1024];
    va_list ap;
    va_start(ap, fmt);
    _vsnwprintf_s(buf, sizeof(buf) / sizeof(buf[0]), _TRUNCATE, fmt, ap);
    va_end(ap);

    SYSTEMTIME st;
    GetLocalTime(&st);
    wchar_t line[1152];
    _snwprintf_s(line, sizeof(line) / sizeof(line[0]), _TRUNCATE,
                 L"[%02u:%02u:%02u.%03u] %s\n", st.wHour, st.wMinute, st.wSecond,
                 st.wMilliseconds, buf);

    EnterCriticalSection(&g_cs);
    if (g_console) {
        DWORD written = 0;
        HANDLE h = GetStdHandle(STD_OUTPUT_HANDLE);
        if (!(h && h != INVALID_HANDLE_VALUE &&
              WriteConsoleW(h, line, (DWORD)wcslen(line), &written, NULL))) {
            fputws(line, stdout);
            fflush(stdout);
        }
    }
    if (g_logFile) {
        fputws(line, g_logFile);
        fflush(g_logFile);
    }
    LeaveCriticalSection(&g_cs);
}

std::wstring WinErrText(DWORD err) {
    wchar_t* msg = nullptr;
    DWORD n = FormatMessageW(FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM |
                                 FORMAT_MESSAGE_IGNORE_INSERTS,
                             NULL, err, 0, (LPWSTR)&msg, 0, NULL);
    std::wstring out;
    if (n && msg) {
        out.assign(msg, n);
        while (!out.empty() && (out.back() == L'\r' || out.back() == L'\n' || out.back() == L' '))
            out.pop_back();
    } else {
        wchar_t tmp[64];
        _snwprintf_s(tmp, 64, _TRUNCATE, L"error %u", err);
        out = tmp;
    }
    if (msg)
        LocalFree(msg);
    return out;
}
