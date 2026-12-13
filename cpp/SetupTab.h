#pragma once

#include <wx/wx.h>
#include <wx/listctrl.h>

/*
 * SetupTab — "Setup" tab panel (first tab in the wxNotebook).
 *
 * Layout matches the Python/Tkinter original:
 *  - Primary Storage Folder  (path + Browse + Initialize Data Structures)
 *  - Secondary Backup Folder (path + Browse + Restore from Secondary Backup)
 *  - Excel Participation Folder (path + Browse)
 *  - Email Configuration    (server/port/enc row, user/email row, password row)
 *  - Training Locations + Certifications side by side
 */
class SetupTab : public wxPanel
{
public:
    explicit SetupTab(wxWindow *parent);

    void LoadFromConfig();
    void SaveToConfig();
    void RefreshLocationList();
    void RefreshCertList();

private:
    // Storage paths
    wxTextCtrl *primaryFolderCtrl_   = nullptr;
    wxTextCtrl *backupFolderCtrl_    = nullptr;
    wxTextCtrl *excelFolderCtrl_     = nullptr;

    // Email
    wxTextCtrl *smtpServerCtrl_      = nullptr;
    wxTextCtrl *smtpPortCtrl_        = nullptr;
    wxTextCtrl *smtpUserCtrl_        = nullptr;
    wxTextCtrl *senderEmailCtrl_     = nullptr;
    wxTextCtrl *senderPasswordCtrl_  = nullptr;
    wxChoice   *smtpEncryptionCtrl_  = nullptr;

    // Locations
    wxListBox  *locationList_        = nullptr;
    wxTextCtrl *locationEntry_       = nullptr;

    // Certifications
    wxListBox  *certList_            = nullptr;
    wxTextCtrl *certEntry_           = nullptr;

    void OnBrowsePrimary(wxCommandEvent &);
    void OnBrowseBackup(wxCommandEvent &);
    void OnBrowseExcel(wxCommandEvent &);
    void OnInitDb(wxCommandEvent &);
    void OnRestoreBackup(wxCommandEvent &);
    void OnAddLocation(wxCommandEvent &);
    void OnRemoveLocation(wxCommandEvent &);
    void OnAddCert(wxCommandEvent &);
    void OnRemoveCert(wxCommandEvent &);

    wxDECLARE_EVENT_TABLE();
};
