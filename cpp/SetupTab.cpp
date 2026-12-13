#include "SetupTab.h"
#include "AppConfig.h"
#include "Database.h"
#include "BackupRestoreDialog.h"

#include <wx/dirdlg.h>
#include <wx/filename.h>

enum {
    ID_BROWSE_PRIMARY  = wxID_HIGHEST + 400,
    ID_BROWSE_BACKUP,
    ID_BROWSE_EXCEL,
    ID_INIT_DB,
    ID_RESTORE_BACKUP,
    ID_ADD_LOCATION,
    ID_REMOVE_LOCATION,
    ID_ADD_CERT,
    ID_REMOVE_CERT,
};

wxBEGIN_EVENT_TABLE(SetupTab, wxPanel)
    EVT_BUTTON(ID_BROWSE_PRIMARY,  SetupTab::OnBrowsePrimary)
    EVT_BUTTON(ID_BROWSE_BACKUP,   SetupTab::OnBrowseBackup)
    EVT_BUTTON(ID_BROWSE_EXCEL,    SetupTab::OnBrowseExcel)
    EVT_BUTTON(ID_INIT_DB,         SetupTab::OnInitDb)
    EVT_BUTTON(ID_RESTORE_BACKUP,  SetupTab::OnRestoreBackup)
    EVT_BUTTON(ID_ADD_LOCATION,    SetupTab::OnAddLocation)
    EVT_BUTTON(ID_REMOVE_LOCATION, SetupTab::OnRemoveLocation)
    EVT_BUTTON(ID_ADD_CERT,        SetupTab::OnAddCert)
    EVT_BUTTON(ID_REMOVE_CERT,     SetupTab::OnRemoveCert)
wxEND_EVENT_TABLE()

SetupTab::SetupTab(wxWindow *parent)
    : wxPanel(parent, wxID_ANY)
{
    wxBoxSizer *main = new wxBoxSizer(wxVERTICAL);

    // ── Primary Storage Folder ────────────────────────────────────────────────
    {
        wxStaticBoxSizer *box = new wxStaticBoxSizer(wxHORIZONTAL, this, "Primary Storage Folder");
        primaryFolderCtrl_ = new wxTextCtrl(this, wxID_ANY, "", wxDefaultPosition, wxSize(320,-1));
        box->Add(primaryFolderCtrl_, 1, wxALIGN_CENTRE_VERTICAL | wxALL, 4);
        box->Add(new wxButton(this, ID_BROWSE_PRIMARY, "Browse"), 0, wxALIGN_CENTRE_VERTICAL | wxRIGHT, 4);
        box->Add(new wxButton(this, ID_INIT_DB, "Initialize Data Structures"), 0, wxALIGN_CENTRE_VERTICAL | wxRIGHT, 4);
        main->Add(box, 0, wxEXPAND | wxALL, 6);
    }

    // ── Secondary Backup Folder ───────────────────────────────────────────────
    {
        wxStaticBoxSizer *box = new wxStaticBoxSizer(wxHORIZONTAL, this, "Secondary Backup Folder");
        backupFolderCtrl_ = new wxTextCtrl(this, wxID_ANY, "", wxDefaultPosition, wxSize(320,-1));
        box->Add(backupFolderCtrl_, 1, wxALIGN_CENTRE_VERTICAL | wxALL, 4);
        box->Add(new wxButton(this, ID_BROWSE_BACKUP, "Browse"), 0, wxALIGN_CENTRE_VERTICAL | wxRIGHT, 4);
        box->Add(new wxButton(this, ID_RESTORE_BACKUP, "Restore from Secondary Backup"), 0, wxALIGN_CENTRE_VERTICAL | wxRIGHT, 4);
        main->Add(box, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 6);
    }

    // ── Excel Participation Folder ────────────────────────────────────────────
    {
        wxStaticBoxSizer *box = new wxStaticBoxSizer(wxHORIZONTAL, this, "Excel Participation File Location (Folder)");
        excelFolderCtrl_ = new wxTextCtrl(this, wxID_ANY, "", wxDefaultPosition, wxSize(320,-1));
        box->Add(excelFolderCtrl_, 1, wxALIGN_CENTRE_VERTICAL | wxALL, 4);
        box->Add(new wxButton(this, ID_BROWSE_EXCEL, "Browse"), 0, wxALIGN_CENTRE_VERTICAL | wxRIGHT, 4);
        main->Add(box, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 6);
    }

    // ── Email Configuration ───────────────────────────────────────────────────
    {
        wxStaticBoxSizer *box = new wxStaticBoxSizer(wxVERTICAL, this,
            "Email Configuration (for monthly attendance reports)");

        // Row 1: SMTP Server  Port  Encryption
        wxBoxSizer *r1 = new wxBoxSizer(wxHORIZONTAL);
        r1->Add(new wxStaticText(this, wxID_ANY, "SMTP Server:"), 0, wxALIGN_CENTRE_VERTICAL | wxRIGHT, 4);
        smtpServerCtrl_ = new wxTextCtrl(this, wxID_ANY, "", wxDefaultPosition, wxSize(180,-1));
        r1->Add(smtpServerCtrl_, 0, wxALIGN_CENTRE_VERTICAL | wxRIGHT, 12);
        r1->Add(new wxStaticText(this, wxID_ANY, "Port:"), 0, wxALIGN_CENTRE_VERTICAL | wxRIGHT, 4);
        smtpPortCtrl_ = new wxTextCtrl(this, wxID_ANY, "587", wxDefaultPosition, wxSize(50,-1));
        r1->Add(smtpPortCtrl_, 0, wxALIGN_CENTRE_VERTICAL | wxRIGHT, 12);
        r1->Add(new wxStaticText(this, wxID_ANY, "Encryption:"), 0, wxALIGN_CENTRE_VERTICAL | wxRIGHT, 4);
        wxArrayString enc; enc.Add("TLS"); enc.Add("SSL"); enc.Add("None");
        smtpEncryptionCtrl_ = new wxChoice(this, wxID_ANY, wxDefaultPosition, wxSize(80,-1), enc);
        smtpEncryptionCtrl_->SetSelection(0);
        r1->Add(smtpEncryptionCtrl_, 0, wxALIGN_CENTRE_VERTICAL);
        box->Add(r1, 0, wxALL, 4);

        // Row 2: Username  Sender Email
        wxBoxSizer *r2 = new wxBoxSizer(wxHORIZONTAL);
        r2->Add(new wxStaticText(this, wxID_ANY, "Username:"), 0, wxALIGN_CENTRE_VERTICAL | wxRIGHT, 4);
        smtpUserCtrl_ = new wxTextCtrl(this, wxID_ANY, "", wxDefaultPosition, wxSize(180,-1));
        r2->Add(smtpUserCtrl_, 0, wxALIGN_CENTRE_VERTICAL | wxRIGHT, 12);
        r2->Add(new wxStaticText(this, wxID_ANY, "Sender Email:"), 0, wxALIGN_CENTRE_VERTICAL | wxRIGHT, 4);
        senderEmailCtrl_ = new wxTextCtrl(this, wxID_ANY, "", wxDefaultPosition, wxSize(180,-1));
        r2->Add(senderEmailCtrl_, 0, wxALIGN_CENTRE_VERTICAL);
        box->Add(r2, 0, wxALL, 4);

        // Row 3: Password
        wxBoxSizer *r3 = new wxBoxSizer(wxHORIZONTAL);
        r3->Add(new wxStaticText(this, wxID_ANY, "Password:"), 0, wxALIGN_CENTRE_VERTICAL | wxRIGHT, 4);
        senderPasswordCtrl_ = new wxTextCtrl(this, wxID_ANY, "",
            wxDefaultPosition, wxSize(180,-1), wxTE_PASSWORD);
        r3->Add(senderPasswordCtrl_, 0, wxALIGN_CENTRE_VERTICAL);
        box->Add(r3, 0, wxALL, 4);

        main->Add(box, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 6);
    }

    // ── Default Values (Locations + Certifications side-by-side) ─────────────
    main->Add(new wxStaticText(this, wxID_ANY, "Default Values"),
              0, wxLEFT | wxTOP, 8);

    wxBoxSizer *listsRow = new wxBoxSizer(wxHORIZONTAL);

    // Training Locations
    {
        wxStaticBoxSizer *lb = new wxStaticBoxSizer(wxVERTICAL, this, "Training Locations");
        locationList_ = new wxListBox(this, wxID_ANY, wxDefaultPosition, wxSize(210, 160));
        lb->Add(locationList_, 1, wxEXPAND | wxALL, 4);

        wxBoxSizer *entryRow = new wxBoxSizer(wxHORIZONTAL);
        entryRow->Add(new wxStaticText(this, wxID_ANY, "Location:"),
                      0, wxALIGN_CENTRE_VERTICAL | wxRIGHT, 4);
        locationEntry_ = new wxTextCtrl(this, wxID_ANY, "", wxDefaultPosition, wxSize(110,-1));
        entryRow->Add(locationEntry_, 0, wxALIGN_CENTRE_VERTICAL);
        lb->Add(entryRow, 0, wxLEFT | wxRIGHT | wxBOTTOM, 4);

        wxBoxSizer *btnRow = new wxBoxSizer(wxHORIZONTAL);
        btnRow->Add(new wxButton(this, ID_ADD_LOCATION, "Add Location"), 0, wxRIGHT, 4);
        btnRow->Add(new wxButton(this, ID_REMOVE_LOCATION, "Remove Selected"));
        lb->Add(btnRow, 0, wxALL, 4);

        listsRow->Add(lb, 1, wxEXPAND | wxRIGHT, 6);
    }

    // Certifications
    {
        wxStaticBoxSizer *cb = new wxStaticBoxSizer(wxVERTICAL, this, "Certifications");
        certList_ = new wxListBox(this, wxID_ANY, wxDefaultPosition, wxSize(210, 160));
        cb->Add(certList_, 1, wxEXPAND | wxALL, 4);

        wxBoxSizer *entryRow = new wxBoxSizer(wxHORIZONTAL);
        entryRow->Add(new wxStaticText(this, wxID_ANY, "Certification:"),
                      0, wxALIGN_CENTRE_VERTICAL | wxRIGHT, 4);
        certEntry_ = new wxTextCtrl(this, wxID_ANY, "", wxDefaultPosition, wxSize(110,-1));
        entryRow->Add(certEntry_, 0, wxALIGN_CENTRE_VERTICAL);
        cb->Add(entryRow, 0, wxLEFT | wxRIGHT | wxBOTTOM, 4);

        wxBoxSizer *btnRow = new wxBoxSizer(wxHORIZONTAL);
        btnRow->Add(new wxButton(this, ID_ADD_CERT, "Add Certification"), 0, wxRIGHT, 4);
        btnRow->Add(new wxButton(this, ID_REMOVE_CERT, "Remove Selected"));
        cb->Add(btnRow, 0, wxALL, 4);

        listsRow->Add(cb, 1, wxEXPAND);
    }

    main->Add(listsRow, 1, wxEXPAND | wxALL, 6);

    SetSizer(main);
    LoadFromConfig();
    if (Database::Get().IsOpen()) {
        RefreshLocationList();
        RefreshCertList();
    }
}

// ─────────────────────────────────────────────────────────────────────────────
//  Config load / save
// ─────────────────────────────────────────────────────────────────────────────

void SetupTab::LoadFromConfig()
{
    auto &cfg = AppConfig::Get();
    primaryFolderCtrl_ ->SetValue(cfg.primaryStorageFolder);
    backupFolderCtrl_  ->SetValue(cfg.secondaryBackupFolder);
    excelFolderCtrl_   ->SetValue(cfg.excelParticipationFolder);
    smtpServerCtrl_    ->SetValue(cfg.smtpServer);
    smtpPortCtrl_      ->SetValue(std::to_string(cfg.smtpPort));
    smtpUserCtrl_      ->SetValue(cfg.smtpUsername);
    senderEmailCtrl_   ->SetValue(cfg.senderEmail);
    senderPasswordCtrl_->SetValue(cfg.GetSenderPassword());
    int encIdx = 0;
    if (cfg.smtpEncryption == "SSL")  encIdx = 1;
    if (cfg.smtpEncryption == "None") encIdx = 2;
    smtpEncryptionCtrl_->SetSelection(encIdx);
}

void SetupTab::SaveToConfig()
{
    auto &cfg = AppConfig::Get();
    cfg.primaryStorageFolder     = primaryFolderCtrl_ ->GetValue().ToStdString();
    cfg.secondaryBackupFolder    = backupFolderCtrl_  ->GetValue().ToStdString();
    cfg.excelParticipationFolder = excelFolderCtrl_   ->GetValue().ToStdString();
    cfg.smtpServer               = smtpServerCtrl_    ->GetValue().ToStdString();
    try { cfg.smtpPort = std::stoi(smtpPortCtrl_->GetValue().ToStdString()); }
    catch (...) { cfg.smtpPort = 587; }
    cfg.smtpUsername  = smtpUserCtrl_      ->GetValue().ToStdString();
    cfg.senderEmail   = senderEmailCtrl_   ->GetValue().ToStdString();
    cfg.SetSenderPassword(senderPasswordCtrl_->GetValue().ToStdString());
    int sel = smtpEncryptionCtrl_->GetSelection();
    cfg.smtpEncryption = (sel == 1) ? "SSL" : (sel == 2) ? "None" : "TLS";
    cfg.Save();
}

// ─────────────────────────────────────────────────────────────────────────────
//  List refresh
// ─────────────────────────────────────────────────────────────────────────────

void SetupTab::RefreshLocationList()
{
    locationList_->Clear();
    for (auto &loc : Database::Get().GetLocations())
        locationList_->Append(loc);
}

void SetupTab::RefreshCertList()
{
    certList_->Clear();
    for (auto &c : Database::Get().GetCertificationTypes())
        certList_->Append(c);
}

// ─────────────────────────────────────────────────────────────────────────────
//  Event handlers
// ─────────────────────────────────────────────────────────────────────────────

void SetupTab::OnBrowsePrimary(wxCommandEvent &)
{
    wxDirDialog dlg(this, "Select Primary Storage Folder",
                    primaryFolderCtrl_->GetValue());
    if (dlg.ShowModal() == wxID_OK)
        primaryFolderCtrl_->SetValue(dlg.GetPath());
}

void SetupTab::OnBrowseBackup(wxCommandEvent &)
{
    wxDirDialog dlg(this, "Select Secondary Backup Folder",
                    backupFolderCtrl_->GetValue());
    if (dlg.ShowModal() == wxID_OK)
        backupFolderCtrl_->SetValue(dlg.GetPath());
}

void SetupTab::OnBrowseExcel(wxCommandEvent &)
{
    wxDirDialog dlg(this, "Select Excel Output Folder",
                    excelFolderCtrl_->GetValue());
    if (dlg.ShowModal() == wxID_OK)
        excelFolderCtrl_->SetValue(dlg.GetPath());
}

void SetupTab::OnInitDb(wxCommandEvent &)
{
    std::string folder = primaryFolderCtrl_->GetValue().Trim().ToStdString();
    if (folder.empty()) {
        wxMessageBox("Enter a primary storage folder path first.",
                     "No Folder", wxOK | wxICON_WARNING, this);
        return;
    }

    auto &cfg = AppConfig::Get();
    cfg.primaryStorageFolder = folder;
    cfg.Save();

    std::string dbPath = folder + "\\training_tracker.db";
    bool isNew = !wxFileExists(dbPath);

    if (Database::Get().Open(dbPath)) {
        if (isNew) Database::Get().Initialize();
        RefreshLocationList();
        RefreshCertList();
        wxMessageBox(isNew ? "Database created and initialized."
                           : "Database opened successfully.",
                     "Success", wxOK | wxICON_INFORMATION, this);
    } else {
        wxMessageBox("Failed to open database at:\n" + dbPath,
                     "Error", wxOK | wxICON_ERROR, this);
    }
}

void SetupTab::OnRestoreBackup(wxCommandEvent &)
{
    BackupRestoreDialog dlg(this);
    dlg.ShowModal();
}

void SetupTab::OnAddLocation(wxCommandEvent &)
{
    wxString name = locationEntry_->GetValue().Trim();
    if (name.IsEmpty()) return;
    if (Database::Get().AddLocation(name.ToStdString()))
        RefreshLocationList();
    else
        wxMessageBox("Location already exists.", "Error", wxOK | wxICON_WARNING, this);
    locationEntry_->Clear();
}

void SetupTab::OnRemoveLocation(wxCommandEvent &)
{
    int sel = locationList_->GetSelection();
    if (sel == wxNOT_FOUND) return;
    Database::Get().RemoveLocation(locationList_->GetString(sel).ToStdString());
    RefreshLocationList();
}

void SetupTab::OnAddCert(wxCommandEvent &)
{
    wxString name = certEntry_->GetValue().Trim();
    if (name.IsEmpty()) return;
    if (Database::Get().AddCertificationType(name.ToStdString()))
        RefreshCertList();
    else
        wxMessageBox("Certification already exists.", "Error", wxOK | wxICON_WARNING, this);
    certEntry_->Clear();
}

void SetupTab::OnRemoveCert(wxCommandEvent &)
{
    int sel = certList_->GetSelection();
    if (sel == wxNOT_FOUND) return;
    Database::Get().RemoveCertificationType(certList_->GetString(sel).ToStdString());
    RefreshCertList();
}
