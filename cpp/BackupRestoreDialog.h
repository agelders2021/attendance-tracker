#pragma once

#include <wx/wx.h>
#include <wx/listctrl.h>
#include <string>
#include <vector>

/*
 * BackupRestoreDialog — lists existing JSON backups and lets the user
 * create a new backup or restore from an existing one.
 */
class BackupRestoreDialog : public wxDialog
{
public:
    explicit BackupRestoreDialog(wxWindow *parent);

private:
    wxListCtrl *list_ = nullptr;

    struct BackupEntry {
        std::string path;
        std::string timestamp;
    };
    std::vector<BackupEntry> backups_;

    void Populate();
    void OnBackupNow(wxCommandEvent &);
    void OnRestore(wxCommandEvent &);
    void OnDelete(wxCommandEvent &);

    wxDECLARE_EVENT_TABLE();
};
