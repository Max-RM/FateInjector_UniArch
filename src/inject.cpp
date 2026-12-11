#include "pch.h"
#include "inject.h"
#include "InjectLog.h"

#include <TlHelp32.h>

DWORD GetProcId(const char *procName)

{
    DWORD procId = 0;
    HANDLE hSnap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);

    if (hSnap != INVALID_HANDLE_VALUE)
    {
        PROCESSENTRY32 procEntry;
        procEntry.dwSize = sizeof(procEntry);

        if (Process32First(hSnap, &procEntry))
        {
            do
            {
                char output[256] = "error"; // convert wchar* to char*
                sprintf(output, "%ws", procEntry.szExeFile);
                if (!_stricmp(output, procName))
                {
                    procId = procEntry.th32ProcessID;
                    break;
                }
            } while (Process32Next(hSnap, &procEntry));
        }
    }
    CloseHandle(hSnap);
    return procId;
}

bool EnableDebugPrivilege() {
    HANDLE hTok = NULL;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY, &hTok)) {
        InjLog(L"[priv] OpenProcessToken failed: %s", WinErrText(GetLastError()).c_str());
        return false;
    }
    LUID luid;
    if (!LookupPrivilegeValueW(NULL, SE_DEBUG_NAME, &luid)) {
        InjLog(L"[priv] LookupPrivilegeValue failed: %s", WinErrText(GetLastError()).c_str());
        CloseHandle(hTok);
        return false;
    }
    TOKEN_PRIVILEGES tp;
    tp.PrivilegeCount = 1;
    tp.Privileges[0].Luid = luid;
    tp.Privileges[0].Attributes = SE_PRIVILEGE_ENABLED;
    BOOL ok = AdjustTokenPrivileges(hTok, FALSE, &tp, 0, NULL, NULL);
    DWORD e = GetLastError();
    CloseHandle(hTok);
    if (!ok || e == ERROR_NOT_ALL_ASSIGNED) {
        InjLog(L"[priv] SeDebugPrivilege NOT granted: %s", WinErrText(e).c_str());
        return false;
    }
    InjLog(L"[priv] SeDebugPrivilege enabled");
    return true;
}

unsigned short InjectorMachine() {
#if defined(_M_IX86) || defined(__i386__)
    return IMAGE_FILE_MACHINE_I386;
#elif defined(_M_ARM) || defined(__arm__)
    return IMAGE_FILE_MACHINE_ARMNT;
#elif defined(_M_X64) || defined(__x86_64__)
    return IMAGE_FILE_MACHINE_AMD64;
#elif defined(_M_ARM64) || defined(__aarch64__)
    return IMAGE_FILE_MACHINE_ARM64;
#else
    return 0;
#endif
}

const wchar_t* InjectorArchName() {
    switch (InjectorMachine()) {
    case IMAGE_FILE_MACHINE_I386:  return L"x86";
    case IMAGE_FILE_MACHINE_ARMNT: return L"ARM32";
    case IMAGE_FILE_MACHINE_AMD64: return L"x64";
    case IMAGE_FILE_MACHINE_ARM64: return L"ARM64";
    default:                       return L"unknown";
    }
}

static bool ReadPeMachine(const wchar_t* path, USHORT& mach) {
    HANDLE f = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                           NULL, OPEN_EXISTING, 0, NULL);
    if (f == INVALID_HANDLE_VALUE)
        return false;
    BYTE hdr[0x200] = {0};
    DWORD rd = 0;
    bool ok = false;
    if (ReadFile(f, hdr, sizeof(hdr), &rd, NULL) && rd >= 0x40 && hdr[0] == 'M' && hdr[1] == 'Z') {
        DWORD e = *(DWORD*)(hdr + 0x3C);
        if (e + 6 <= sizeof(hdr) && hdr[e] == 'P' && hdr[e + 1] == 'E') {
            mach = *(USHORT*)(hdr + e + 4);
            ok = true;
        }
    }
    CloseHandle(f);
    return ok;
}

bool CheckDllArch(const wchar_t* dllPath, std::wstring& out) {
    USHORT mach = 0;
    if (!ReadPeMachine(dllPath, mach)) {
        out = L"DLL machine unreadable, continuing";
        return true;
    }
    wchar_t b[160];
    _snwprintf_s(b, 160, _TRUNCATE, L"DLL machine=0x%X injector=%s/0x%X", mach, InjectorArchName(),
                 InjectorMachine());
    out = b;
    if (mach != InjectorMachine()) {
        out += L"  <-- MISMATCH";
        return false;
    }
    return true;
}

bool CheckTargetArch(HANDLE hProc, DWORD procId, std::wstring& out) {
    const unsigned short expect = InjectorMachine();
    // 1) IsWow64Process2 есть на свежих Win10+; грузим динамически.
    //    На Win10 15035 (Surface RT) её может не быть — тогда идём по файлу.
    typedef BOOL(WINAPI * IsWow64Process2Fn)(HANDLE, USHORT*, USHORT*);
    HMODULE k32 = GetModuleHandleW(L"kernel32.dll");
    IsWow64Process2Fn fn = k32 ? (IsWow64Process2Fn)GetProcAddress(k32, "IsWow64Process2") : nullptr;
    if (fn) {
        USHORT procMach = 0, nativeMach = 0;
        if (fn(hProc, &procMach, &nativeMach)) {
            wchar_t b[192];
            _snwprintf_s(b, 192, _TRUNCATE,
                         L"target machine=0x%X native=0x%X injector=%s/0x%X", procMach, nativeMach,
                         InjectorArchName(), expect);
            out = b;
            if (procMach != 0 && procMach != expect) {
                out += L"  <-- MISMATCH";
                return false;
            }
            return true;
        }
    }
    // 2) Fallback: путь образа цели -> читаем Machine из PE-заголовка файла.
    HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, procId);
    if (h) {
        wchar_t img[MAX_PATH] = {0};
        DWORD n = MAX_PATH;
        if (QueryFullProcessImageNameW(h, 0, img, &n)) {
            USHORT mach = 0;
            if (ReadPeMachine(img, mach)) {
                wchar_t b[320];
                _snwprintf_s(b, 320, _TRUNCATE,
                             L"target image \"%s\" machine=0x%X injector=%s/0x%X (file check)", img,
                             mach, InjectorArchName(), expect);
                out = b;
                CloseHandle(h);
                if (mach != expect) {
                    out += L"  <-- MISMATCH";
                    return false;
                }
                return true;
            }
        }
        CloseHandle(h);
    }
    out = L"arch check unavailable, continuing";
    return true;
}

InjectResult performInjectionEx(DWORD procId, const wchar_t *dllPath) {
    InjectResult r;
    InjLog(L"[inject] pid=%u dll=\"%s\" injector=%s", procId, dllPath, InjectorArchName());

    std::wstring dllArch;
    if (!CheckDllArch(dllPath, dllArch)) {
        r.step = L"dll-arch";
        r.detail = dllArch;
        InjLog(L"[inject] FAIL %s", r.detail.c_str());
        return r;
    }
    InjLog(L"[inject] %s", dllArch.c_str());

    EnableDebugPrivilege();  // best-effort, итог уже в логе

    // ВАЖНО: НЕ PROCESS_ALL_ACCESS — для UWP/AppContainer его режут и
    // OpenProcess падает с ACCESS_DENIED, хотя минимальных прав хватило бы.
    const DWORD kRights = PROCESS_CREATE_THREAD | PROCESS_QUERY_INFORMATION |
                          PROCESS_VM_OPERATION | PROCESS_VM_WRITE | PROCESS_VM_READ;
    HANDLE hProc = OpenProcess(kRights, FALSE, procId);
    if (!hProc || hProc == INVALID_HANDLE_VALUE) {
        r.winErr = GetLastError();
        r.step = L"OpenProcess";
        r.detail = L"OpenProcess failed: " + WinErrText(r.winErr) +
                   L" (UWP targets often need min rights + SeDebug; try admin)";
        InjLog(L"[inject] FAIL OpenProcess: %s", r.detail.c_str());
        return r;
    }
    InjLog(L"[inject] OpenProcess ok");

    std::wstring archInfo;
    if (!CheckTargetArch(hProc, procId, archInfo)) {
        r.step = L"target-arch";
        r.detail = archInfo;
        InjLog(L"[inject] FAIL %s", r.detail.c_str());
        CloseHandle(hProc);
        return r;
    }
    InjLog(L"[inject] %s", archInfo.c_str());

    const size_t bytes = (wcslen(dllPath) + 1) * sizeof(wchar_t);
    void *loc = VirtualAllocEx(hProc, NULL, bytes, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    if (!loc) {
        r.winErr = GetLastError();
        r.step = L"VirtualAllocEx";
        r.detail = L"VirtualAllocEx failed: " + WinErrText(r.winErr);
        InjLog(L"[inject] FAIL %s", r.detail.c_str());
        CloseHandle(hProc);
        return r;
    }
    InjLog(L"[inject] VirtualAllocEx ok: remote=%p bytes=%u", loc, (unsigned)bytes);

    SIZE_T written = 0;
    if (!WriteProcessMemory(hProc, loc, dllPath, bytes, &written) || written != bytes) {
        r.winErr = GetLastError();
        r.step = L"WriteProcessMemory";
        wchar_t b[128];
        _snwprintf_s(b, 128, _TRUNCATE, L"WriteProcessMemory failed (wrote %u of %u): %s",
                     (unsigned)written, (unsigned)bytes, WinErrText(r.winErr).c_str());
        r.detail = b;
        InjLog(L"[inject] FAIL %s", r.detail.c_str());
        VirtualFreeEx(hProc, loc, 0, MEM_RELEASE);
        CloseHandle(hProc);
        return r;
    }
    InjLog(L"[inject] WriteProcessMemory ok (%u bytes)", (unsigned)written);

    HMODULE k32local = GetModuleHandleW(L"kernel32.dll");
    FARPROC loadLib = k32local ? GetProcAddress(k32local, "LoadLibraryW") : nullptr;
    if (!loadLib) {
        r.winErr = GetLastError();
        r.step = L"GetProcAddress(LoadLibraryW)";
        r.detail = L"LoadLibraryW not found: " + WinErrText(r.winErr);
        InjLog(L"[inject] FAIL %s", r.detail.c_str());
        VirtualFreeEx(hProc, loc, 0, MEM_RELEASE);
        CloseHandle(hProc);
        return r;
    }
    InjLog(L"[inject] LoadLibraryW local=%p (same-arch: valid for target too)", loadLib);

    HANDLE hThread = CreateRemoteThread(hProc, NULL, 0,
                                        (LPTHREAD_START_ROUTINE)loadLib, loc, 0, NULL);
    if (!hThread) {
        r.winErr = GetLastError();
        r.step = L"CreateRemoteThread";
        r.detail = L"CreateRemoteThread failed: " + WinErrText(r.winErr) +
                   L" (protected/UWP target? needs SeDebug/admin)";
        InjLog(L"[inject] FAIL %s", r.detail.c_str());
        VirtualFreeEx(hProc, loc, 0, MEM_RELEASE);
        CloseHandle(hProc);
        return r;
    }
    InjLog(L"[inject] CreateRemoteThread ok, waiting 30s...");

    DWORD wait = WaitForSingleObject(hThread, 30000);
    if (wait != WAIT_OBJECT_0) {
        r.winErr = GetLastError();
        r.step = L"WaitForSingleObject";
        wchar_t b[128];
        _snwprintf_s(b, 128, _TRUNCATE, L"remote thread wait=%u: %s", wait,
                     WinErrText(r.winErr).c_str());
        r.detail = b;
        InjLog(L"[inject] FAIL %s", r.detail.c_str());
        CloseHandle(hThread);
        VirtualFreeEx(hProc, loc, 0, MEM_RELEASE);
        CloseHandle(hProc);
        return r;
    }

    DWORD exitCode = 0;
    if (!GetExitCodeThread(hThread, &exitCode)) {
        r.winErr = GetLastError();
        r.step = L"GetExitCodeThread";
        r.detail = L"GetExitCodeThread failed: " + WinErrText(r.winErr);
        InjLog(L"[inject] FAIL %s", r.detail.c_str());
    } else {
        r.remoteModule = (HMODULE)(uintptr_t)exitCode;
        if (r.remoteModule) {
            r.ok = true;
            r.step = L"done";
            wchar_t b[160];
            _snwprintf_s(b, 160, _TRUNCATE,
                         L"SUCCESS: DLL loaded into process, remote HMODULE=%p", r.remoteModule);
            r.detail = b;
            InjLog(L"[inject] %s", r.detail.c_str());
        } else {
            r.step = L"LoadLibraryW(remote)";
            r.detail = L"FAIL: remote LoadLibraryW returned NULL - DLL not loaded. "
                       L"Common causes: missing ACE S-1-15-2-1 on DLL file/dir for UWP, "
                       L"wrong DLL arch, DLL path invisible to target.";
            InjLog(L"[inject] %s", r.detail.c_str());
        }
    }

    CloseHandle(hThread);
    VirtualFreeEx(hProc, loc, 0, MEM_RELEASE);  // best-effort чистка
    CloseHandle(hProc);
    return r;
}

int performInjection(DWORD procId, const wchar_t *dllPath) {
    InjectResult r = performInjectionEx(procId, dllPath);
    return r.ok ? 0 : 1;
}
