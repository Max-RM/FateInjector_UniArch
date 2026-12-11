#pragma once
#include <string>

// Логгер инжектора: консоль ("CMD на заднем плане", AllocConsole) +
// файл fateInjector_ARM32.log рядом с exe. Потокобезопасно.
void InjLogInit();
void InjLog(const wchar_t* fmt, ...);
std::wstring WinErrText(DWORD err);
