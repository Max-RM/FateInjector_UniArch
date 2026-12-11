#pragma once


void SetAccessControl(std::wstring& ExecutableName, const wchar_t* AccessString);
// Возвращает true если ACE встал (с логом). Чинит файл + родительскую папку
// (UWP нужен traverse по родителю, иначе LoadLibrary падает).
bool GrantAppContainerAccess(const std::wstring& path, const wchar_t* AccessString);

