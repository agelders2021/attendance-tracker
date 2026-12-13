#include "BackupRestoreDialog.h"
#include "AppConfig.h"
#include "Database.h"

#include <wx/dir.h>
#include <wx/filename.h>
#include <wx/statline.h>
#include <wx/ffile.h>

#include <fstream>
#include <sstream>
#include <algorithm>
#include <ctime>
#include <iomanip>

enum {
    ID_BACKUP_NOW = wxID_HIGHEST + 300,
    ID_RESTORE,
    ID_DELETE_BACKUP,
};

wxBEGIN_EVENT_TABLE(BackupRestoreDialog, wxDialog)
    EVT_BUTTON(ID_BACKUP_NOW, BackupRestoreDialog::OnBackupNow)
    EVT_BUTTON(ID_RESTORE,    BackupRestoreDialog::OnRestore)
    EVT_BUTTON(ID_DELETE_BACKUP, BackupRestoreDialog::OnDelete)
wxEND_EVENT_TABLE()

BackupRestoreDialog::BackupRestoreDialog(wxWindow *parent)
    : wxDialog(parent, wxID_ANY, "Backup / Restore",
               wxDefaultPosition, wxSize(600, 420),
               wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER)
{
    wxBoxSizer *vbox = new wxBoxSizer(wxVERTICAL);

    vbox->Add(new wxStaticText(this, wxID_ANY,
        "Backup folder: " + AppConfig::Get().secondaryBackupFolder),
        0, wxALL, 8);

    list_ = new wxListCtrl(this, wxID_ANY,
                           wxDefaultPosition, wxDefaultSize,
                           wxLC_REPORT | wxLC_SINGLE_SEL | wxBORDER_SUNKEN);
    list_->InsertColumn(0, "Filename",  wxLIST_FORMAT_LEFT, 280);
    list_->InsertColumn(1, "Timestamp", wxLIST_FORMAT_LEFT, 200);
    vbox->Add(list_, 1, wxEXPAND | wxALL, 8);

    wxBoxSizer *btnRow = new wxBoxSizer(wxHORIZONTAL);
    btnRow->Add(new wxButton(this, ID_BACKUP_NOW,    "Backup Now"),  0, wxRIGHT, 6);
    btnRow->Add(new wxButton(this, ID_RESTORE,       "Restore Selected"), 0, wxRIGHT, 6);
    btnRow->Add(new wxButton(this, ID_DELETE_BACKUP, "Delete Selected"),  0);
    vbox->Add(btnRow, 0, wxALL, 8);

    vbox->Add(new wxStaticLine(this), 0, wxEXPAND | wxLEFT | wxRIGHT, 8);
    vbox->Add(CreateButtonSizer(wxCLOSE), 0, wxALL | wxALIGN_RIGHT, 8);
    SetSizer(vbox);

    Populate();
}

void BackupRestoreDialog::Populate()
{
    list_->DeleteAllItems();
    backups_.clear();

    std::string folder = AppConfig::Get().secondaryBackupFolder;
    if (folder.empty()) return;

    wxDir dir(folder);
    if (!dir.IsOpened()) return;

    wxString filename;
    bool more = dir.GetFirst(&filename, "attendance-backup-*.json");
    while (more) {
        BackupEntry e;
        e.path      = folder + "\\" + filename.ToStdString();
        e.timestamp = filename.Mid(18, filename.Len() - 18 - 5).ToStdString(); // strip prefix/suffix
        backups_.push_back(e);
        more = dir.GetNext(&filename);
    }

    // Sort newest first
    std::sort(backups_.begin(), backups_.end(),
        [](auto &a, auto &b) { return a.timestamp > b.timestamp; });

    for (size_t i = 0; i < backups_.size(); ++i) {
        wxFileName f(backups_[i].path);
        long idx = list_->InsertItem(static_cast<long>(i), f.GetFullName());
        list_->SetItem(idx, 1, backups_[i].timestamp);
    }
}

void BackupRestoreDialog::OnBackupNow(wxCommandEvent &)
{
    std::string folder = AppConfig::Get().secondaryBackupFolder;
    if (folder.empty()) {
        wxMessageBox("No backup folder configured in Setup.", "Error",
                     wxOK | wxICON_ERROR, this);
        return;
    }

    // Get timestamp string
    std::time_t now = std::time(nullptr);
    std::tm *tm = std::localtime(&now);
    char tsBuf[32];
    std::strftime(tsBuf, sizeof(tsBuf), "%Y%m%d_%H%M%S", tm);
    std::string filename = folder + "\\attendance-backup-" + tsBuf + ".json";

    // Export data from DB
    std::string json = Database::Get().ExportAllDataJson();

    std::ofstream f(filename);
    if (!f.is_open()) {
        wxMessageBox("Could not write backup file.", "Error", wxOK | wxICON_ERROR, this);
        return;
    }
    f << "{\n  \"backup_timestamp\": \"";
    // ISO timestamp
    char iso[32];
    std::strftime(iso, sizeof(iso), "%Y-%m-%dT%H:%M:%S", tm);
    f << iso << "\",\n  \"data\": " << json << "\n}\n";
    f.close();

    Populate();
    wxMessageBox("Backup created: " + filename, "Backup Complete",
                 wxOK | wxICON_INFORMATION, this);
}

void BackupRestoreDialog::OnRestore(wxCommandEvent &)
{
    long sel = list_->GetNextItem(-1, wxLIST_NEXT_ALL, wxLIST_STATE_SELECTED);
    if (sel < 0 || sel >= static_cast<long>(backups_.size())) {
        wxMessageBox("Select a backup to restore.", "No Selection",
                     wxOK | wxICON_WARNING, this);
        return;
    }
    int answer = wxMessageBox(
        "Restore from this backup? All current data will be replaced.",
        "Confirm Restore", wxYES_NO | wxICON_WARNING, this);
    if (answer != wxYES) return;

    // Read JSON from backup file
    std::ifstream f(backups_[sel].path);
    if (!f.is_open()) {
        wxMessageBox("Could not open backup file.", "Error", wxOK | wxICON_ERROR, this);
        return;
    }
    std::ostringstream ss;
    ss << f.rdbuf();
    std::string content = ss.str();

    auto [ok, msg] = Database::Get().ImportAllDataJson(content);
    if (!ok)
        wxMessageBox("Restore failed: " + msg, "Error", wxOK | wxICON_ERROR, this);
    else
        wxMessageBox("Data restored successfully.", "Restore Complete",
                     wxOK | wxICON_INFORMATION, this);
}

void BackupRestoreDialog::OnDelete(wxCommandEvent &)
{
    long sel = list_->GetNextItem(-1, wxLIST_NEXT_ALL, wxLIST_STATE_SELECTED);
    if (sel < 0 || sel >= static_cast<long>(backups_.size())) {
        wxMessageBox("Select a backup to delete.", "No Selection",
                     wxOK | wxICON_WARNING, this);
        return;
    }
    int answer = wxMessageBox("Delete this backup file?",
        "Confirm Delete", wxYES_NO | wxICON_WARNING, this);
    if (answer != wxYES) return;

    wxRemoveFile(backups_[sel].path);
    Populate();
}
