#pragma once

#include <wx/wx.h>
#include <string>

/*
 * CertDateDialog — small modal dialog to enter/edit a certification date.
 * Shows a text field pre-filled with the current date, validates MM/DD/YYYY.
 */
class CertDateDialog : public wxDialog
{
public:
    CertDateDialog(wxWindow *parent,
                   const wxString &certName,
                   const wxString &currentDate = "");

    wxString GetDate() const { return dateCtrl_->GetValue(); }

private:
    wxTextCtrl *dateCtrl_ = nullptr;
    void OnOk(wxCommandEvent &);
    wxDECLARE_EVENT_TABLE();
};
