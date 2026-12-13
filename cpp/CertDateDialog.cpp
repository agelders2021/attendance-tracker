#include "CertDateDialog.h"
#include "UISupport.h"
#include <wx/statline.h>

wxBEGIN_EVENT_TABLE(CertDateDialog, wxDialog)
    EVT_BUTTON(wxID_OK, CertDateDialog::OnOk)
wxEND_EVENT_TABLE()

CertDateDialog::CertDateDialog(wxWindow *parent,
                               const wxString &certName,
                               const wxString &currentDate)
    : wxDialog(parent, wxID_ANY,
               "Edit Certification Date: " + certName,
               wxDefaultPosition, wxSize(360, 160),
               wxDEFAULT_DIALOG_STYLE)
{
    wxBoxSizer *vbox = new wxBoxSizer(wxVERTICAL);

    wxBoxSizer *row = new wxBoxSizer(wxHORIZONTAL);
    row->Add(new wxStaticText(this, wxID_ANY, "Date (MM/DD/YYYY):"),
             0, wxALIGN_CENTRE_VERTICAL | wxRIGHT, 8);
    dateCtrl_ = new wxTextCtrl(this, wxID_ANY, currentDate,
                               wxDefaultPosition, wxSize(130, -1));
    row->Add(dateCtrl_, 0, wxALIGN_CENTRE_VERTICAL);
    vbox->Add(row, 0, wxALL, 16);

    vbox->Add(new wxStaticLine(this), 0, wxEXPAND | wxLEFT | wxRIGHT, 8);

    wxSizer *btns = CreateButtonSizer(wxOK | wxCANCEL);
    vbox->Add(btns, 0, wxALL | wxALIGN_RIGHT, 8);

    SetSizer(vbox);
    dateCtrl_->SetFocus();
}

void CertDateDialog::OnOk(wxCommandEvent &evt)
{
    auto [valid, result] = UISupport::ValidateDate(dateCtrl_->GetValue().ToStdString());
    if (!valid) {
        wxMessageBox(result, "Invalid Date", wxOK | wxICON_WARNING, this);
        return;
    }
    dateCtrl_->SetValue(result);
    evt.Skip(); // allow wxDialog to handle wxID_OK
}
