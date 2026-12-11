#include <windows.h>
#include <cstdint>
#include <cstdio>
#include <cstring>

// Minimal DLL that only signals that it was loaded.
// No scanning/patching of arbitrary process memory is performed here.

static constexpr wchar_t kEventName[] = L"Local\\FateInjectorTest_ARM32_PatchEvent";
static constexpr wchar_t kLoadedEventName[] = L"Local\\FateInjectorTest_ARM32_LoadedEvent";

static void WriteLoadedMarkerFile()
{
    wchar_t tempPath[MAX_PATH]{};
    if (GetTempPathW(MAX_PATH, tempPath) == 0) return;

    wchar_t markerPath[MAX_PATH]{};
    if (wcscpy_s(markerPath, tempPath) != 0) return;
    if (wcscat_s(markerPath, L"FateInjectorTestDLL_ARM32_loaded.txt") != 0) return;

    HANDLE hFile = CreateFileW(markerPath, GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hFile == INVALID_HANDLE_VALUE) return;

    const uint32_t pid = GetCurrentProcessId();
    char msg[128]{};
    std::snprintf(msg, sizeof(msg), "DLL loaded. PID=%u\n", pid);

    DWORD written = 0;
    WriteFile(hFile, msg, static_cast<DWORD>(std::strlen(msg)), &written, NULL);
    CloseHandle(hFile);
}

static DWORD WINAPI WorkerThread(void*)
{
    // Signal "loaded" first, so host can debug even if patch event doesn't work.
    HANDLE hLoaded = OpenEventW(EVENT_MODIFY_STATE | SYNCHRONIZE, FALSE, kLoadedEventName);
    if (!hLoaded)
        hLoaded = CreateEventW(NULL, TRUE, FALSE, kLoadedEventName);
    if (hLoaded)
    {
        SetEvent(hLoaded);
        CloseHandle(hLoaded);
    }

    // Signal patch event (the host patches its local buffer when it receives this signal).
    HANDLE hEvent = OpenEventW(EVENT_MODIFY_STATE | SYNCHRONIZE, FALSE, kEventName);
    if (!hEvent)
        hEvent = CreateEventW(NULL, TRUE, FALSE, kEventName);
    if (hEvent)
    {
        SetEvent(hEvent);
        CloseHandle(hEvent);
    }

    WriteLoadedMarkerFile();
    return 0;
}

BOOL APIENTRY DllMain(HMODULE, DWORD reason, LPVOID)
{
    if (reason == DLL_PROCESS_ATTACH)
    {
        DisableThreadLibraryCalls(GetModuleHandleW(NULL));
        CreateThread(NULL, 0, WorkerThread, NULL, 0, NULL);
    }
    return TRUE;
}

