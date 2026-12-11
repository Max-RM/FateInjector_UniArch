#include "pch.h"
#include "FixFilePerms.h"
#include "InjectLog.h"

//	WARNING: This code is shamelessly stolen from Wunkolo's UWPDdumper project :|
//	https://github.com/Wunkolo/UWPDumper
//	go to code :P 
//	https://github.com/Wunkolo/UWPDumper/blob/9fb0a040e674521c1413276bcea6e4e708f34d19/UWPInjector/source/main.cpp#L226 17.10.2020


// Setting DLL access controls
#include <stdio.h>
#include <string>
#include <Aclapi.h>
#include <Sddl.h>

void SetAccessControl(std::wstring &ExecutableName, const wchar_t* AccessString)
{
	PSECURITY_DESCRIPTOR SecurityDescriptor = nullptr;
	EXPLICIT_ACCESSW ExplicitAccess = { 0 };

	ACL* AccessControlCurrent = nullptr;
	ACL* AccessControlNew = nullptr;

	SECURITY_INFORMATION SecurityInfo = DACL_SECURITY_INFORMATION;
	PSID SecurityIdentifier = nullptr;

	if (
		GetNamedSecurityInfoW(
			ExecutableName.c_str(),
			SE_FILE_OBJECT,
			DACL_SECURITY_INFORMATION,
			nullptr,
			nullptr,
			&AccessControlCurrent,
			nullptr,
			&SecurityDescriptor
		) == ERROR_SUCCESS
		)
	{
		if (!ConvertStringSidToSidW(AccessString, &SecurityIdentifier)) {
			InjLog(L"[acl] ConvertStringSidToSidW(%s) failed: %s", AccessString,
			       WinErrText(GetLastError()).c_str());
		}
		if (SecurityIdentifier != nullptr)
		{
			ExplicitAccess.grfAccessPermissions = GENERIC_READ | GENERIC_EXECUTE;
			ExplicitAccess.grfAccessMode = SET_ACCESS;
			ExplicitAccess.grfInheritance = SUB_CONTAINERS_AND_OBJECTS_INHERIT;
			ExplicitAccess.Trustee.TrusteeForm = TRUSTEE_IS_SID;
			ExplicitAccess.Trustee.TrusteeType = TRUSTEE_IS_WELL_KNOWN_GROUP;
			ExplicitAccess.Trustee.ptstrName = reinterpret_cast<wchar_t*>(SecurityIdentifier);

			if (
				SetEntriesInAclW(
					1,
					&ExplicitAccess,
					AccessControlCurrent,
					&AccessControlNew
				) == ERROR_SUCCESS
				)
			{
				DWORD se = SetNamedSecurityInfoW(
					const_cast<wchar_t*>(ExecutableName.c_str()),
					SE_FILE_OBJECT,
					SecurityInfo,
					nullptr,
					nullptr,
					AccessControlNew,
					nullptr
				);
				if (se != ERROR_SUCCESS) {
					InjLog(L"[acl] SetNamedSecurityInfoW(\"%s\") failed: %s",
					       ExecutableName.c_str(), WinErrText(se).c_str());
				}
			}
			else {
				InjLog(L"[acl] SetEntriesInAclW failed: %s",
				       WinErrText(GetLastError()).c_str());
			}
		}
	}
	else {
		InjLog(L"[acl] GetNamedSecurityInfoW(\"%s\") failed: %s", ExecutableName.c_str(),
		       WinErrText(GetLastError()).c_str());
	}
	if (SecurityDescriptor)
	{
		LocalFree(reinterpret_cast<HLOCAL>(SecurityDescriptor));
	}
	if (AccessControlNew)
	{
		LocalFree(reinterpret_cast<HLOCAL>(AccessControlNew));
	}
}

// Проверяет наличие ACE для SID простым чтением DACL (best-effort).
static bool HasAceForSid(const wchar_t* path, const wchar_t* accessString) {
    PSID want = nullptr;
    if (!ConvertStringSidToSidW(accessString, &want))
        return false;
    bool found = false;
    PSECURITY_DESCRIPTOR sd = nullptr;
    PACL dacl = nullptr;
    if (GetNamedSecurityInfoW(path, SE_FILE_OBJECT, DACL_SECURITY_INFORMATION,
                              nullptr, nullptr, &dacl, nullptr, &sd) == ERROR_SUCCESS &&
        dacl) {
        for (DWORD i = 0; i < dacl->AceCount && !found; i++) {
            void* ace = nullptr;
            if (GetAce(dacl, i, &ace) && ace) {
                // ACCESS_ALLOWED_ACE: SidStart сразу за заголовком+маской.
                PSID sid = (PSID)((BYTE*)ace + sizeof(ACE_HEADER) + sizeof(ACCESS_MASK));
                if (EqualSid(sid, want))
                    found = true;
            }
        }
    }
    if (sd)
        LocalFree(sd);
    if (want)
        LocalFree(want);
    return found;
}

bool GrantAppContainerAccess(const std::wstring& path, const wchar_t* AccessString) {
    bool allOk = true;
    // 1) сам файл
    {
        std::wstring p = path;
        SetAccessControl(p, AccessString);
        bool ok = HasAceForSid(path.c_str(), AccessString);
        InjLog(L"[acl] file \"%s\" ACE %s: %s", path.c_str(), AccessString,
               ok ? L"OK" : L"NOT PRESENT (see [acl] errors above; non-fatal for non-UWP targets)");
        allOk = allOk && ok;
    }
    // 2) родительская папка (traverse для AppContainer)
    {
        size_t pos = path.find_last_of(L"\\/");
        if (pos != std::wstring::npos && pos > 0) {
            std::wstring dir = path.substr(0, pos);
            std::wstring d = dir;
            SetAccessControl(d, AccessString);
            bool ok = HasAceForSid(dir.c_str(), AccessString);
            InjLog(L"[acl] dir \"%s\" ACE %s: %s", dir.c_str(), AccessString,
                   ok ? L"OK" : L"NOT PRESENT");
            allOk = allOk && ok;
        }
    }
    return allOk;
}