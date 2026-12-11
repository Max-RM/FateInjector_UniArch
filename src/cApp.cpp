#include "pch.h"
#include "cApp.h"
#include "InjectLog.h"
#include "config.h"
#include "inject.h"
#include "FixFilePerms.h"

#include <stdio.h>
#include <wx/filename.h>

static void PrintCliUsage() {
    const std::wstring exe = wxFileName(wxString(wxTheApp->argv[0])).GetFullName().ToStdWstring();
    InjLog(L"usage:");
    InjLog(L"  %ls --inject <process.exe> <dll>", exe.c_str());
    InjLog(L"  %ls --inject --pid <pid> <dll>", exe.c_str());
    InjLog(L"no args: open the window");
    fwprintf(stdout, L"usage: %ls --inject <process.exe> <dll>\n", exe.c_str());
    fwprintf(stdout, L"       %ls --inject --pid <pid> <dll>\n", exe.c_str());
    fflush(stdout);
}

static int RunCliInject(int injectIndex) {
    std::wstring proc;
    std::wstring dll;
    DWORD pid = 0;
    for (int i = injectIndex + 1; i < wxTheApp->argc; i++) {
        wxString a(wxTheApp->argv[i]);
        if (a.CmpNoCase(L"--pid") == 0 && i + 1 < wxTheApp->argc) {
            pid = (DWORD)wcstoul(wxTheApp->argv[++i], nullptr, 10);
        } else if (pid == 0 && proc.empty()) {
            proc = a.ToStdWstring();
        } else if (dll.empty()) {
            dll = a.ToStdWstring();
        }
    }
    if (dll.empty() || (proc.empty() && pid == 0)) {
        PrintCliUsage();
        return 2;
    }

    wchar_t full[MAX_PATH];
    DWORD n = GetFullPathNameW(dll.c_str(), MAX_PATH, full, nullptr);
    if (n > 0 && n < MAX_PATH)
        dll = full;
    if (GetFileAttributesW(dll.c_str()) == INVALID_FILE_ATTRIBUTES) {
        InjLog(L"[cli] DLL not found: %s", dll.c_str());
        fwprintf(stdout, L"RESULT fail step=dll-missing pid=0 err=%u\n", GetLastError());
        fflush(stdout);
        return 1;
    }
    if (pid == 0) {
        char name[260];
        WideCharToMultiByte(CP_ACP, 0, proc.c_str(), -1, name, 260, nullptr, nullptr);
        pid = GetProcId(name);
    }
    if (pid == 0) {
        InjLog(L"[cli] process not found: %s", proc.c_str());
        fwprintf(stdout, L"RESULT fail step=process-not-found\n");
        fflush(stdout);
        return 1;
    }

    InjLog(L"[cli] pid=%u dll=\"%s\"", pid, dll.c_str());
    GrantAppContainerAccess(dll, L"S-1-15-2-1");
    InjectResult res = performInjectionEx(pid, dll.c_str());
    fwprintf(stdout, L"RESULT %s pid=%u step=%s module=%p err=%u\n", res.ok ? L"ok" : L"fail", pid,
             res.step.c_str(), res.remoteModule, res.winErr);
    fwprintf(stdout, L"DETAIL %s\n", res.detail.c_str());
    fflush(stdout);
    return res.ok ? 0 : 1;
}


cMain* ref; // I am to dumb for all this,
            // Don't do this but yeah...


wxIMPLEMENT_APP(cApp);

cApp::cApp() {

}

cApp::~cApp() {

}
bool cApp::OnInit() {

    InjLogInit();  // консоль родителя или своё окно + fateInjector_<arch>.log
    for (int i = 1; i < argc; i++) {
        wxString a(argv[i]);
        if (a.CmpNoCase(L"--help") == 0 || a.CmpNoCase(L"/?") == 0) {
            PrintCliUsage();
            ExitProcess(0);
        }
        if (a.CmpNoCase(L"--inject") == 0 || a.CmpNoCase(L"/inject") == 0) {
            ExitProcess(RunCliInject(i));
        }
    }
    char* shut_up_VS = _getcwd(working_dir, FILENAME_MAX);
    config cfg;
    if (cfg.loadConfig()) { //if error
        std::cout << "can't find file\n";
        cfg.saveConfig();
    }

	m_frame1 = new cMain();
	ref = m_frame1;
	m_frame1->Show();
	return true;
}

