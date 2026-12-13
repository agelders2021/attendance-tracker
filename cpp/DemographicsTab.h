#pragma once

#include <wx/wx.h>
#include <wx/listctrl.h>
#include <wx/combobox.h>

/*
 * DemographicsTab — member form (top) + member list (middle) + cert list (bottom).
 * Action buttons run in a column on the right edge.
 *
 * Matches the Python/Tkinter layout:
 *  - Member Information box  (Last Name combobox, First Name, Ham Callsign,
 *    Address, Status radio buttons + Mission Eligible checkbox, Role radio buttons,
 *    Contact Info sub-box, Emergency Contact sub-box)
 *  - Members List box        (Name | Callsign | Mission Eligible | Cell Phone)
 *  - Certifications box      (double-click to edit date)
 *  - Right column: New Member, Save Member, Delete Member, Clear Form, Cert Matrix PDF
 */
class DemographicsTab : public wxPanel
{
public:
    explicit DemographicsTab(wxWindow *parent);

    void RefreshMemberList();

private:
    // ── Member form ───────────────────────────────────────────────────────────
    wxComboBox    *lastNameCombo_     = nullptr;   // editable + dropdown of existing names
    wxTextCtrl    *firstNameCtrl_     = nullptr;
    wxTextCtrl    *callsignCtrl_      = nullptr;
    wxTextCtrl    *addressCtrl_       = nullptr;

    static constexpr int kNumStatuses = 4;
    static constexpr int kNumRoles    = 5;
    wxRadioButton *statusRadio_[kNumStatuses] = {};
    wxCheckBox    *missionEligCtrl_   = nullptr;
    wxRadioButton *roleRadio_[kNumRoles]      = {};

    wxTextCtrl    *cellPhoneCtrl_     = nullptr;
    wxTextCtrl    *emailCtrl_         = nullptr;
    wxTextCtrl    *homePhoneCtrl_     = nullptr;
    wxTextCtrl    *altEmailCtrl_      = nullptr;
    wxTextCtrl    *ecNameCtrl_        = nullptr;
    wxTextCtrl    *ecPhoneCtrl_       = nullptr;

    // ── Lists ─────────────────────────────────────────────────────────────────
    wxListCtrl    *memberList_        = nullptr;
    wxListCtrl    *certList_          = nullptr;

    int currentMemberId_ = -1;

    // Helpers
    void LoadMemberIntoForm(int memberId);
    void ClearForm();
    bool SaveCurrentMember();
    void RefreshCertList();
    void RefreshLastNameDropdown();

    // Event handlers
    void OnMemberSelected(wxListEvent &);
    void OnLastNameSelected(wxCommandEvent &);
    void OnNewMember(wxCommandEvent &);
    void OnSaveMember(wxCommandEvent &);
    void OnDeleteMember(wxCommandEvent &);
    void OnClearMember(wxCommandEvent &);
    void OnCertMatrixPdf(wxCommandEvent &);
    void OnCertActivated(wxListEvent &);

    wxDECLARE_EVENT_TABLE();
};
