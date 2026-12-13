#include "EmailDialog.h"
#include <wx/statline.h>

enum { ID_SEL_ALL = wxID_HIGHEST + 200, ID_SEL_NONE };

wxBEGIN_EVENT_TABLE(EmailDialog, wxDialog)
    EVT_BUTTON(ID_SEL_ALL,  EmailDialog::OnSelectAll)
    EVT_BUTTON(ID_SEL_NONE, EmailDialog::OnSelectNone)
wxEND_EVENT_TABLE()

EmailDialog::EmailDialog(wxWindow *parent, const std::vector<std::string> &memberEmails)
    : wxDialog(parent, wxID_ANY, "Select Email Recipients",
               wxDefaultPosition, wxSize(420, 500),
               wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER)
    , emails_(memberEmails)
{
    wxBoxSizer *vbox = new wxBoxSizer(wxVERTICAL);

    vbox->Add(new wxStaticText(this, wxID_ANY,
        "Select members to receive the attendance email:"),
        0, wxALL, 10);

    wxArrayString items;
    for (auto &e : emails_) items.Add(e);
    listBox_ = new wxCheckListBox(this, wxID_ANY,
                                  wxDefaultPosition, wxDefaultSize, items);
    // Check all by default
    for (unsigned i = 0; i < listBox_->GetCount(); ++i)
        listBox_->Check(i, true);
    vbox->Add(listBox_, 1, wxEXPAND | wxLEFT | wxRIGHT, 10);

    wxBoxSizer *selRow = new wxBoxSizer(wxHORIZONTAL);
    selRow->Add(new wxButton(this, ID_SEL_ALL,  "Select All"),  0, wxRIGHT, 6);
    selRow->Add(new wxButton(this, ID_SEL_NONE, "Select None"), 0);
    vbox->Add(selRow, 0, wxALL, 10);

    vbox->Add(new wxStaticLine(this), 0, wxEXPAND | wxLEFT | wxRIGHT, 8);
    vbox->Add(CreateButtonSizer(wxOK | wxCANCEL), 0, wxALL | wxALIGN_RIGHT, 8);
    SetSizer(vbox);
}

std::vector<std::string> EmailDialog::GetSelectedEmails() const
{
    std::vector<std::string> out;
    for (unsigned i = 0; i < listBox_->GetCount(); ++i)
        if (listBox_->IsChecked(i)) out.push_back(emails_[i]);
    return out;
}

void EmailDialog::OnSelectAll(wxCommandEvent &)
{
    for (unsigned i = 0; i < listBox_->GetCount(); ++i)
        listBox_->Check(i, true);
}

void EmailDialog::OnSelectNone(wxCommandEvent &)
{
    for (unsigned i = 0; i < listBox_->GetCount(); ++i)
        listBox_->Check(i, false);
}
