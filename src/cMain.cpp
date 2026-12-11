#include "pch.h"
#include "cMain.h"
#include"FixFilePerms.h"
#include "inject.h"
#include "InjectLog.h"
#include "cApp.h"
#include "config.h"
#include "icon/icon.xpm"

wxBEGIN_EVENT_TABLE(cMain, wxFrame)
    EVT_BUTTON(101, cMain::OnInjectButton)
    EVT_BUTTON(102, cMain::OnHideButton)
    EVT_BUTTON(103, cMain::OnSelectButton)
    EVT_CHECKBOX(201, cMain::OnCustomCheckBox)
    EVT_CHECKBOX(202, cMain::OnAutoCheckBox)
wxEND_EVENT_TABLE();


cMain::cMain() : wxFrame(nullptr, wxID_ANY, "Fate Client Injector", wxDefaultPosition, wxDefaultSize, wxMINIMIZE_BOX | wxSYSTEM_MENU | wxCAPTION | wxCLOSE_BOX | wxCLIP_CHILDREN) {
    wxIcon icon(icon_xpm); // icons are shit to do but the technike is actually quite nice
    this->SetIcon(icon);
    this->SetBackgroundColour(wxColour(255, 255, 255, 255));

    mainPanel = new wxPanel(this, wxID_ANY);
    const int gap = FromDIP(5);
    btn_Inject = new wxButton(mainPanel, 101, "Inject", wxDefaultPosition, FromDIP(wxSize(100, 40)));
    btn_Hide = new wxButton(mainPanel, 102, "Hide Menu");
    btn_Select = new wxButton(mainPanel, 103, "Select");
    txt_Name = new wxTextCtrl(mainPanel, wxID_ANY, "minecraft.windows.exe", wxDefaultPosition, wxSize(FromDIP(185), -1));
    auto* pidLabel = new wxStaticText(mainPanel, wxID_ANY, "PID:");
    txt_Pid = new wxTextCtrl(mainPanel, wxID_ANY, wxEmptyString, wxDefaultPosition, wxDefaultSize, 0, wxTextValidator(wxFILTER_DIGITS));
    txt_Pid->SetHint("Optional (overrides EXE)");
    check_Custom = new wxCheckBox(mainPanel, 201, "Custom Target");
    check_Auto = new wxCheckBox(mainPanel, 202, "Auto Inject");
    check_Auto->SetToolTip("Uses the EXE name. Clear the PID to enable Auto Inject.");
    txt_Delay = new wxTextCtrl(mainPanel, wxID_ANY, "5", wxDefaultPosition, wxSize(FromDIP(35), -1), wxTE_CENTRE, wxTextValidator(wxFILTER_NUMERIC));
    txt_Delay->SetMaxLength(2);
    txt_Path = new wxTextCtrl(mainPanel, wxID_ANY, dllPath, wxDefaultPosition, wxSize(FromDIP(225), -1));
    for (auto* field : {txt_Name, txt_Pid, txt_Delay, txt_Path}) {
        field->Bind(wxEVT_CHAR_HOOK, [field](wxKeyEvent& event) {
            if (event.GetModifiers() == wxMOD_CONTROL && event.GetKeyCode() == 'A') {
                field->SelectAll();
                return;
            }
            event.Skip();
        });
    }

    auto* buttons = new wxBoxSizer(wxVERTICAL);
    buttons->Add(btn_Inject, 0, wxEXPAND | wxBOTTOM, gap);
    buttons->Add(btn_Hide, 0, wxEXPAND);

    auto* pidRow = new wxBoxSizer(wxHORIZONTAL);
    pidRow->Add(pidLabel, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, gap);
    pidRow->Add(txt_Pid, 1, wxEXPAND);
    auto* autoRow = new wxBoxSizer(wxHORIZONTAL);
    autoRow->Add(check_Auto, 1, wxALIGN_CENTER_VERTICAL | wxRIGHT, gap);
    autoRow->Add(txt_Delay, 0, wxALIGN_CENTER_VERTICAL);
    auto* targetFields = new wxBoxSizer(wxVERTICAL);
    targetFields->Add(txt_Name, 0, wxEXPAND | wxBOTTOM, gap);
    targetFields->Add(pidRow, 0, wxEXPAND | wxBOTTOM, gap);
    targetFields->Add(check_Custom, 0, wxBOTTOM, gap);
    targetFields->Add(autoRow, 0, wxEXPAND);

    auto* targetRow = new wxBoxSizer(wxHORIZONTAL);
    targetRow->Add(buttons, 0, wxRIGHT, gap);
    targetRow->Add(targetFields, 1, wxEXPAND);
    auto* dllRow = new wxBoxSizer(wxHORIZONTAL);
    dllRow->Add(btn_Select, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, gap);
    dllRow->Add(txt_Path, 1, wxALIGN_CENTER_VERTICAL);
    auto* panelLayout = new wxBoxSizer(wxVERTICAL);
    panelLayout->Add(targetRow, 0, wxEXPAND | wxALL, gap);
    panelLayout->Add(dllRow, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, gap);
    mainPanel->SetSizer(panelLayout);

    CreateStatusBar(1);
    SetStatusText("Version 1.0 | Made by youtube.com/fligger", 0);
    auto* windowLayout = new wxBoxSizer(wxVERTICAL);
    windowLayout->Add(mainPanel, 1, wxEXPAND);
    SetSizerAndFit(windowLayout);

    txt_Pid->Bind(wxEVT_TEXT, [this](wxCommandEvent& event) {
        check_Auto->Enable(txt_Pid->IsEmpty());
        event.Skip();
    });

    check_Custom->SetValue(customProcName);
    txt_Delay->SetLabel(delaystr);
    if (customProcName) {
        txt_Name->SetLabel(procName);
    }
    else {
        txt_Name->Disable();
    }
    
    taskBarControl.SetIcon(icon, "Double-Click to show Fate Injector");

    notification = new wxNotificationMessage("Fate Client Injector", "Fate Client Injector is now hidden in your system tray", this, 0);
    notification->UseTaskBarIcon(&taskBarControl);
    openDialog = new wxFileDialog(this, "Select the .dll file", working_dir, "Fate.Client.dll" ,"Dynamic link library (*.dll)|*.dll", wxFD_OPEN);
}


cMain::~cMain() {
    openDialog->Destroy();
    notification->Close();
    delete(notification);
}


void cMain::OnInjectButton(wxCommandEvent& evt) {

    cMain::OnInjectButtonExecute(evt, this);
}

void cMain::OnInjectButtonExecute(wxCommandEvent& evt, cMain* ref) {
    std::string debug;

    DWORD procId = 0;
    wxString pidText = ref->txt_Pid->GetValue();
    pidText.Trim().Trim(false);
    if (pidText.empty()) {
        procId = GetProcId(ref->txt_Name->GetValue().mb_str());
    } else {
        unsigned long pid = 0;
        if (pidText.find_first_not_of("0123456789") != wxString::npos || !pidText.ToULong(&pid) || !pid) {
            ref->SetStatusText("Invalid PID: use a positive decimal number.", 0);
            return;
        }
        procId = static_cast<DWORD>(pid);
    }

    if (procId == 0) {

        debug = "Can't find process! | " + std::to_string(procId);
        ref->SetStatusText(debug, 0);
        return;
    }
    wxString wxStrPath = ref->txt_Path->GetValue();
    std::wstring wStrPath = wxStrPath.ToStdWstring(); // converting wxstr to wstr
    std::ifstream test(wStrPath.c_str()); // test if file path is valid
    if (!test) {

        debug = "PID " + std::to_string(procId) + " | invalid file path";
        ref->SetStatusText(debug, 0);
        return;
    }

    GrantAppContainerAccess(wStrPath, L"S-1-15-2-1");  // UWP: файл + папка, итог в логе
    InjectResult res = performInjectionEx(procId, wStrPath.c_str());
    if (res.ok)
        debug = "Process found! | " + std::to_string(procId) + " | valid file path | Injected! HMODULE=" +
                std::to_string((uintptr_t)res.remoteModule);
    else
        debug = "Inject FAILED at [" + std::string(res.step.begin(), res.step.end()) + "] | pid=" +
                std::to_string(procId) + " | see console/log";
    ref->SetStatusText(debug, 0);


    customProcName = ref->check_Custom->GetValue();
    delaystr = ref->txt_Delay->GetValue();
    dllPath = ref->txt_Path->GetValue();
    procName = ref->txt_Name->GetValue();

    config cfg;
    cfg.saveConfig();

	evt.Skip();
}


void cMain::OnHideButton(wxCommandEvent& evt) {

    notification->Show();
    this->Hide();

    // Fate Client Injector is now hidden in system tray
	evt.Skip();
}
void cMain::OnSelectButton(wxCommandEvent& evt) {


    if (openDialog->ShowModal() == wxID_OK) // if the user click "Open" instead of "Cancel"
    {
        txt_Path->SetLabel(openDialog->GetPath());
    }

	evt.Skip();
}

void cMain::OnCustomCheckBox(wxCommandEvent& evt) {


    if (check_Custom->IsChecked()) {
        txt_Name->Enable(true);
    }
    else {
        txt_Name->Enable(false);
        txt_Name->SetLabel("minecraft.windows.exe");
    }
    evt.Skip();
}


bool cheapThreadFix = false;

void cMain::OnAutoCheckBox(wxCommandEvent& evt) {
    if (check_Auto->IsChecked()) {
        txt_Name->Disable();
        txt_Pid->Disable();
        txt_Path->Disable();
        txt_Delay->Disable();
        btn_Select->Disable();
        check_Custom->Disable();
        if (!cheapThreadFix) {
            std::thread loopthread(&cMain::loopInject, this); // for autoinject
            loopthread.detach();
        }
    }
    else {
        disableAutoInject();
    }

    evt.Skip();
}

void cMain::disableAutoInject() {
    check_Custom->Enable();
    if (check_Custom->IsChecked()) {
        txt_Name->Enable();
    }
    txt_Pid->Enable();
    txt_Path->Enable();
    txt_Delay->Enable();
    btn_Select->Enable();
}

bool cMain::loopInject() {
    cheapThreadFix = true;
    std::string debug;

    int delay = atoi(txt_Delay->GetValue().mb_str());

    if (delay <= 1) {
        delay = 1;
        txt_Delay->SetLabel("1");
        debug = "AutoInject: Enabled | trying every second";
    }
    else {
        debug = "AutoInject: Enabled | trying every " + std::to_string(delay) + " seconds";
    }
    SetStatusText(debug, 0);


    DWORD procId = 0;
    DWORD oldProcId = 0;

    delay *= 1000;

    while (check_Auto->IsChecked()) {

        while (procId == oldProcId || procId == 0) {
            Sleep(delay);
            procId = GetProcId(txt_Name->GetValue().mb_str());
            if (procId == 0) {
                debug = "AutoInject: Can't find process! | " + std::to_string(procId);
                SetStatusText(debug, 0);
            }
            else if (procId == oldProcId) {
                debug = "AutoInject: Already Injected! | " + std::to_string(procId);
                SetStatusText(debug, 0);
            }
            if (!check_Auto->IsChecked()) {
                cheapThreadFix = false;
                return false;
            }
        }
        wxString wxStrPath = txt_Path->GetValue();
        std::wstring wStrPath = wxStrPath.ToStdWstring(); // converting wxstr to wstr
        std::ifstream test(wStrPath.c_str()); // test if file path is valid
        if (!test) {

            debug = "AutoInject: Process found! | " + std::to_string(procId) + " | invalid file path";
            SetStatusText(debug, 0);
            check_Auto->SetValue(false); // wxWidgets does that automaticly on click so we only need this here
            disableAutoInject();
            cheapThreadFix = false;
            return true;
        }
        GrantAppContainerAccess(wStrPath, L"S-1-15-2-1");  // UWP: файл + папка, итог в логе
        InjectResult res = performInjectionEx(procId, wStrPath.c_str());
        if (res.ok)
            debug = "Process found! | " + std::to_string(procId) + " | valid file path | Injected! HMODULE=" +
                    std::to_string((uintptr_t)res.remoteModule);
        else
            debug = "AutoInject FAILED at [" + std::string(res.step.begin(), res.step.end()) + "] | pid=" +
                    std::to_string(procId) + " | see console/log";
        SetStatusText(debug, 0);
        oldProcId = procId;

        customProcName = ref->check_Custom->GetValue();
        delaystr = ref->txt_Delay->GetValue();
        dllPath = ref->txt_Path->GetValue();
        procName = ref->txt_Name->GetValue();

        config cfg;
        cfg.saveConfig();
    }
    cheapThreadFix = false;
    return false;
}

