#pragma once
#include <string>

// Результат инжекта с пошаговой диагностикой (вместо вечного return 0).
struct InjectResult {
    bool ok = false;
    DWORD winErr = 0;                  // GetLastError упавшего шага (0 = ок/неприменимо)
    HMODULE remoteModule = nullptr;    // exit-код remote thread = HMODULE из LoadLibraryW
    std::wstring step;                 // имя шага
    std::wstring detail;               // итог человекочитаемо
};

DWORD GetProcId(const char* procName);
InjectResult performInjectionEx(DWORD procId, const wchar_t* dllPath);
int performInjection(DWORD procId, const wchar_t* dllPath);  // legacy-обёртка
bool EnableDebugPrivilege();                                 // best-effort, с логом
// Машина, под которую собран сам инжектор (x86=0x14C, ARM32=0x1C4, ...).
unsigned short InjectorMachine();
const wchar_t* InjectorArchName();
// true, если процесс той же машины, что и инжектор. Итог в out.
bool CheckTargetArch(HANDLE hProc, DWORD procId, std::wstring& out);
// true, если PE DLL той же машины. Файл должен открываться на чтение.
bool CheckDllArch(const wchar_t* dllPath, std::wstring& out);
