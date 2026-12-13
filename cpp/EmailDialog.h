#pragma once

#include <wx/wx.h>
#include <wx/checklst.h>
#include <vector>
#include <string>

/*
 * EmailDialog — lets the user select which members to email and confirms send.
 */
class EmailDialog : public wxDialog
{
public:
    EmailDialog(wxWindow *parent, const std::vector<std::string> &memberEmails);

    // Returns the emails the user selected for sending.
    std::vector<std::string> GetSelectedEmails() const;

private:
    wxCheckListBox *listBox_ = nullptr;
    std::vector<std::string> emails_;

    void OnSelectAll(wxCommandEvent &);
    void OnSelectNone(wxCommandEvent &);
    wxDECLARE_EVENT_TABLE();
};
