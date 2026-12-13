#include "DemographicsTab.h"
#include "Database.h"
#include "UISupport.h"
#include "CertDateDialog.h"

#include <wx/combobox.h>
#include <wx/statline.h>
#include <algorithm>

enum {
    ID_MEMBER_LIST   = wxID_HIGHEST + 500,
    ID_LAST_NAME_CB,
    ID_NEW_MEMBER,
    ID_SAVE_MEMBER,
    ID_DELETE_MEMBER,
    ID_CLEAR_MEMBER,
    ID_CERT_PDF,
    ID_CERT_LIST,
};

wxBEGIN_EVENT_TABLE(DemographicsTab, wxPanel)
    EVT_LIST_ITEM_SELECTED(ID_MEMBER_LIST,  DemographicsTab::OnMemberSelected)
    EVT_COMBOBOX(ID_LAST_NAME_CB,           DemographicsTab::OnLastNameSelected)
    EVT_BUTTON(ID_NEW_MEMBER,               DemographicsTab::OnNewMember)
    EVT_BUTTON(ID_SAVE_MEMBER,              DemographicsTab::OnSaveMember)
    EVT_BUTTON(ID_DELETE_MEMBER,            DemographicsTab::OnDeleteMember)
    EVT_BUTTON(ID_CLEAR_MEMBER,             DemographicsTab::OnClearMember)
    EVT_BUTTON(ID_CERT_PDF,                 DemographicsTab::OnCertMatrixPdf)
    EVT_LIST_ITEM_ACTIVATED(ID_CERT_LIST,   DemographicsTab::OnCertActivated)
wxEND_EVENT_TABLE()

// ─────────────────────────────────────────────────────────────────────────────
//  Construction
// ─────────────────────────────────────────────────────────────────────────────

DemographicsTab::DemographicsTab(wxWindow *parent)
    : wxPanel(parent, wxID_ANY)
{
    // Outer: left main content | right button column
    wxBoxSizer *outer = new wxBoxSizer(wxHORIZONTAL);

    // ── Left: stacked sections ────────────────────────────────────────────────
    wxBoxSizer *leftCol = new wxBoxSizer(wxVERTICAL);

    // ── Member Information box ────────────────────────────────────────────────
    {
        wxStaticBoxSizer *infoBox = new wxStaticBoxSizer(wxVERTICAL, this, "Member Information");

        // Row 1: Last Name [combobox]  First Name [text]  Ham Callsign [text]
        wxBoxSizer *r1 = new wxBoxSizer(wxHORIZONTAL);
        r1->Add(new wxStaticText(this, wxID_ANY, "Last Name:"),
                0, wxALIGN_CENTRE_VERTICAL | wxRIGHT, 4);
        lastNameCombo_ = new wxComboBox(this, ID_LAST_NAME_CB, "",
            wxDefaultPosition, wxSize(160,-1), 0, nullptr, wxCB_DROPDOWN);
        r1->Add(lastNameCombo_, 0, wxALIGN_CENTRE_VERTICAL | wxRIGHT, 12);
        r1->Add(new wxStaticText(this, wxID_ANY, "First Name:"),
                0, wxALIGN_CENTRE_VERTICAL | wxRIGHT, 4);
        firstNameCtrl_ = new wxTextCtrl(this, wxID_ANY, "", wxDefaultPosition, wxSize(160,-1));
        r1->Add(firstNameCtrl_, 0, wxALIGN_CENTRE_VERTICAL | wxRIGHT, 12);
        r1->Add(new wxStaticText(this, wxID_ANY, "Ham Callsign:"),
                0, wxALIGN_CENTRE_VERTICAL | wxRIGHT, 4);
        callsignCtrl_ = new wxTextCtrl(this, wxID_ANY, "", wxDefaultPosition, wxSize(100,-1));
        r1->Add(callsignCtrl_, 0, wxALIGN_CENTRE_VERTICAL);
        infoBox->Add(r1, 0, wxALL, 4);

        // Row 2: Address
        wxBoxSizer *r2 = new wxBoxSizer(wxHORIZONTAL);
        r2->Add(new wxStaticText(this, wxID_ANY, "Address:"),
                0, wxALIGN_CENTRE_VERTICAL | wxRIGHT, 4);
        addressCtrl_ = new wxTextCtrl(this, wxID_ANY, "", wxDefaultPosition, wxSize(440,-1));
        r2->Add(addressCtrl_, 0, wxALIGN_CENTRE_VERTICAL);
        infoBox->Add(r2, 0, wxALL, 4);

        // Row 3: Status radio buttons + Mission Eligible checkbox
        wxBoxSizer *r3 = new wxBoxSizer(wxHORIZONTAL);
        r3->Add(new wxStaticText(this, wxID_ANY, "Status:"),
                0, wxALIGN_CENTRE_VERTICAL | wxRIGHT, 6);
        static const char *kStatLabels[kNumStatuses] = {
            "Member", "Candidate", "Affiliate", "Pre-Candidate"
        };
        for (int i = 0; i < kNumStatuses; ++i) {
            long style = (i == 0) ? wxRB_GROUP : 0;
            statusRadio_[i] = new wxRadioButton(this, wxID_ANY, kStatLabels[i],
                wxDefaultPosition, wxDefaultSize, style);
            r3->Add(statusRadio_[i], 0, wxALIGN_CENTRE_VERTICAL | wxRIGHT, 10);
        }
        missionEligCtrl_ = new wxCheckBox(this, wxID_ANY, "Mission Eligible");
        r3->Add(missionEligCtrl_, 0, wxALIGN_CENTRE_VERTICAL | wxLEFT, 12);
        infoBox->Add(r3, 0, wxALL, 4);

        // Row 4: Role radio buttons
        wxBoxSizer *r4 = new wxBoxSizer(wxHORIZONTAL);
        r4->Add(new wxStaticText(this, wxID_ANY, "Role:"),
                0, wxALIGN_CENTRE_VERTICAL | wxRIGHT, 6);
        static const char *kRoleLabels[kNumRoles] = {
            "Canine Handler", "Field Support", "Base Support",
            "Provisional Field Support", "None"
        };
        for (int i = 0; i < kNumRoles; ++i) {
            long style = (i == 0) ? wxRB_GROUP : 0;
            roleRadio_[i] = new wxRadioButton(this, wxID_ANY, kRoleLabels[i],
                wxDefaultPosition, wxDefaultSize, style);
            r4->Add(roleRadio_[i], 0, wxALIGN_CENTRE_VERTICAL | wxRIGHT, 10);
        }
        infoBox->Add(r4, 0, wxALL, 4);

        // Contact Information sub-box
        {
            wxStaticBoxSizer *cBox = new wxStaticBoxSizer(wxVERTICAL, this, "Contact Information");

            wxBoxSizer *c1 = new wxBoxSizer(wxHORIZONTAL);
            c1->Add(new wxStaticText(this, wxID_ANY, "Cell Phone:"),
                    0, wxALIGN_CENTRE_VERTICAL | wxRIGHT, 4);
            cellPhoneCtrl_ = new wxTextCtrl(this, wxID_ANY, "", wxDefaultPosition, wxSize(150,-1));
            c1->Add(cellPhoneCtrl_, 0, wxALIGN_CENTRE_VERTICAL | wxRIGHT, 16);
            c1->Add(new wxStaticText(this, wxID_ANY, "Email:"),
                    0, wxALIGN_CENTRE_VERTICAL | wxRIGHT, 4);
            emailCtrl_ = new wxTextCtrl(this, wxID_ANY, "", wxDefaultPosition, wxSize(230,-1));
            c1->Add(emailCtrl_, 0, wxALIGN_CENTRE_VERTICAL);
            cBox->Add(c1, 0, wxALL, 4);

            wxBoxSizer *c2 = new wxBoxSizer(wxHORIZONTAL);
            c2->Add(new wxStaticText(this, wxID_ANY, "Home Phone:"),
                    0, wxALIGN_CENTRE_VERTICAL | wxRIGHT, 4);
            homePhoneCtrl_ = new wxTextCtrl(this, wxID_ANY, "", wxDefaultPosition, wxSize(150,-1));
            c2->Add(homePhoneCtrl_, 0, wxALIGN_CENTRE_VERTICAL | wxRIGHT, 16);
            c2->Add(new wxStaticText(this, wxID_ANY, "Alternate Email:"),
                    0, wxALIGN_CENTRE_VERTICAL | wxRIGHT, 4);
            altEmailCtrl_ = new wxTextCtrl(this, wxID_ANY, "", wxDefaultPosition, wxSize(230,-1));
            c2->Add(altEmailCtrl_, 0, wxALIGN_CENTRE_VERTICAL);
            cBox->Add(c2, 0, wxALL, 4);

            infoBox->Add(cBox, 0, wxEXPAND | wxALL, 4);
        }

        // Emergency Contact sub-box
        {
            wxStaticBoxSizer *eBox = new wxStaticBoxSizer(wxHORIZONTAL, this, "Emergency Contact");
            eBox->Add(new wxStaticText(this, wxID_ANY, "Contact Name:"),
                      0, wxALIGN_CENTRE_VERTICAL | wxRIGHT, 4);
            ecNameCtrl_ = new wxTextCtrl(this, wxID_ANY, "", wxDefaultPosition, wxSize(200,-1));
            eBox->Add(ecNameCtrl_, 0, wxALIGN_CENTRE_VERTICAL | wxRIGHT, 16);
            eBox->Add(new wxStaticText(this, wxID_ANY, "Phone:"),
                      0, wxALIGN_CENTRE_VERTICAL | wxRIGHT, 4);
            ecPhoneCtrl_ = new wxTextCtrl(this, wxID_ANY, "", wxDefaultPosition, wxSize(130,-1));
            eBox->Add(ecPhoneCtrl_, 0, wxALIGN_CENTRE_VERTICAL);
            infoBox->Add(eBox, 0, wxEXPAND | wxALL, 4);
        }

        leftCol->Add(infoBox, 0, wxEXPAND | wxALL, 4);
    }

    // ── Members List box ──────────────────────────────────────────────────────
    {
        wxStaticBoxSizer *mlBox = new wxStaticBoxSizer(wxVERTICAL, this, "Members List");
        memberList_ = new wxListCtrl(this, ID_MEMBER_LIST,
            wxDefaultPosition, wxSize(-1, 160),
            wxLC_REPORT | wxLC_SINGLE_SEL | wxBORDER_SUNKEN);
        memberList_->InsertColumn(0, "Name",             wxLIST_FORMAT_LEFT, 200);
        memberList_->InsertColumn(1, "Callsign",         wxLIST_FORMAT_LEFT,  90);
        memberList_->InsertColumn(2, "Mission Eligible", wxLIST_FORMAT_LEFT, 110);
        memberList_->InsertColumn(3, "Cell Phone",       wxLIST_FORMAT_LEFT, 130);
        mlBox->Add(memberList_, 1, wxEXPAND | wxALL, 4);
        leftCol->Add(mlBox, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 4);
    }

    // ── Certifications box ────────────────────────────────────────────────────
    {
        wxStaticBoxSizer *clBox = new wxStaticBoxSizer(wxVERTICAL, this,
            "Certifications (double-click to edit)");
        certList_ = new wxListCtrl(this, ID_CERT_LIST,
            wxDefaultPosition, wxSize(-1, 160),
            wxLC_REPORT | wxLC_SINGLE_SEL | wxBORDER_SUNKEN);
        certList_->InsertColumn(0, "Certification", wxLIST_FORMAT_LEFT, 300);
        certList_->InsertColumn(1, "Date Completed", wxLIST_FORMAT_LEFT, 130);
        clBox->Add(certList_, 1, wxEXPAND | wxALL, 4);
        leftCol->Add(clBox, 1, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 4);
    }

    outer->Add(leftCol, 1, wxEXPAND);

    // ── Right: action button column ───────────────────────────────────────────
    wxBoxSizer *rightCol = new wxBoxSizer(wxVERTICAL);
    rightCol->AddSpacer(8);
    rightCol->Add(new wxButton(this, ID_NEW_MEMBER,    "New Member"),    0, wxALL, 4);
    rightCol->Add(new wxButton(this, ID_SAVE_MEMBER,   "Save Member"),   0, wxALL, 4);
    rightCol->Add(new wxButton(this, ID_DELETE_MEMBER, "Delete Member"), 0, wxALL, 4);
    rightCol->Add(new wxButton(this, ID_CLEAR_MEMBER,  "Clear Form"),    0, wxALL, 4);
    rightCol->Add(new wxButton(this, ID_CERT_PDF,      "Cert Matrix PDF"), 0, wxALL, 4);
    rightCol->AddStretchSpacer();
    outer->Add(rightCol, 0, wxEXPAND | wxALL, 4);

    SetSizer(outer);
    ClearForm();
    RefreshMemberList();
}

// ─────────────────────────────────────────────────────────────────────────────
//  Member list
// ─────────────────────────────────────────────────────────────────────────────

void DemographicsTab::RefreshMemberList()
{
    memberList_->DeleteAllItems();

    auto members = Database::Get().GetAllMembers();

    std::sort(members.begin(), members.end(), [](const Member &a, const Member &b) {
        int sa = UISupport::StatusSortKey(a.memberStatus);
        int sb = UISupport::StatusSortKey(b.memberStatus);
        if (sa != sb) return sa < sb;
        if (a.lastName != b.lastName) return a.lastName < b.lastName;
        return a.firstName < b.firstName;
    });

    long row = 0;
    for (auto &m : members) {
        long idx = memberList_->InsertItem(row, m.lastName + ", " + m.firstName);
        memberList_->SetItem(idx, 1, m.hamCallsign);
        memberList_->SetItem(idx, 2, m.missionEligible ? "Yes" : "No");
        memberList_->SetItem(idx, 3, m.cellPhone);
        memberList_->SetItemData(idx, m.id);
        ++row;
    }

    RefreshLastNameDropdown();
}

void DemographicsTab::RefreshLastNameDropdown()
{
    wxString currentVal = lastNameCombo_->GetValue();
    lastNameCombo_->Clear();
    for (auto &m : Database::Get().GetAllMembers())
        lastNameCombo_->Append(m.lastName);
    if (!currentVal.IsEmpty())
        lastNameCombo_->SetValue(currentVal);
}

// ─────────────────────────────────────────────────────────────────────────────
//  Form helpers
// ─────────────────────────────────────────────────────────────────────────────

void DemographicsTab::ClearForm()
{
    currentMemberId_ = -1;
    lastNameCombo_ ->SetValue("");
    firstNameCtrl_ ->Clear();
    callsignCtrl_  ->Clear();
    addressCtrl_   ->Clear();
    cellPhoneCtrl_ ->Clear();
    homePhoneCtrl_ ->Clear();
    emailCtrl_     ->Clear();
    altEmailCtrl_  ->Clear();
    ecNameCtrl_    ->Clear();
    ecPhoneCtrl_   ->Clear();
    missionEligCtrl_->SetValue(false);
    statusRadio_[0]->SetValue(true);   // Member
    roleRadio_[kNumRoles - 1]->SetValue(true); // None
    certList_->DeleteAllItems();
}

void DemographicsTab::LoadMemberIntoForm(int memberId)
{
    auto opt = Database::Get().GetMember(memberId);
    if (!opt) return;
    auto &m = *opt;

    currentMemberId_ = memberId;
    lastNameCombo_ ->SetValue(m.lastName);
    firstNameCtrl_ ->SetValue(m.firstName);
    callsignCtrl_  ->SetValue(m.hamCallsign);
    addressCtrl_   ->SetValue(m.address);
    cellPhoneCtrl_ ->SetValue(m.cellPhone);
    homePhoneCtrl_ ->SetValue(m.homePhone);
    emailCtrl_     ->SetValue(m.email);
    altEmailCtrl_  ->SetValue(m.alternateEmail);
    ecNameCtrl_    ->SetValue(m.emergencyContactName);
    ecPhoneCtrl_   ->SetValue(m.emergencyContactPhone);
    missionEligCtrl_->SetValue(m.missionEligible);

    // Status radio
    auto &statuses = UISupport::MemberStatuses();
    for (int i = 0; i < kNumStatuses && i < (int)statuses.size(); ++i)
        statusRadio_[i]->SetValue(statuses[i] == m.memberStatus);

    // Role radio
    auto &roles = UISupport::MemberRoles();
    bool roleSet = false;
    for (int i = 0; i < kNumRoles && i < (int)roles.size(); ++i) {
        if (roles[i] == m.memberRole) {
            roleRadio_[i]->SetValue(true);
            roleSet = true;
            break;
        }
    }
    if (!roleSet) roleRadio_[kNumRoles - 1]->SetValue(true); // None

    RefreshCertList();
}

void DemographicsTab::RefreshCertList()
{
    certList_->DeleteAllItems();
    if (currentMemberId_ < 0) return;

    auto opt = Database::Get().GetMember(currentMemberId_);
    if (!opt) return;

    auto certTypes = Database::Get().GetCertificationTypes();
    long row = 0;
    for (auto &ct : certTypes) {
        long idx = certList_->InsertItem(row, ct);
        auto it = opt->certifications.find(ct);
        certList_->SetItem(idx, 1, it != opt->certifications.end() ? it->second : "");
        ++row;
    }
}

bool DemographicsTab::SaveCurrentMember()
{
    Member m;
    m.id                    = currentMemberId_;
    m.lastName              = lastNameCombo_ ->GetValue().ToStdString();
    m.firstName             = firstNameCtrl_ ->GetValue().ToStdString();
    m.hamCallsign           = callsignCtrl_  ->GetValue().ToStdString();
    m.address               = addressCtrl_   ->GetValue().ToStdString();
    m.cellPhone             = UISupport::NormalisePhone(cellPhoneCtrl_->GetValue().ToStdString());
    m.homePhone             = UISupport::NormalisePhone(homePhoneCtrl_->GetValue().ToStdString());
    m.email                 = emailCtrl_     ->GetValue().ToStdString();
    m.alternateEmail        = altEmailCtrl_  ->GetValue().ToStdString();
    m.emergencyContactName  = ecNameCtrl_    ->GetValue().ToStdString();
    m.emergencyContactPhone = UISupport::NormalisePhone(ecPhoneCtrl_->GetValue().ToStdString());
    m.missionEligible       = missionEligCtrl_->IsChecked();

    auto &statuses = UISupport::MemberStatuses();
    m.memberStatus = statuses[0];
    for (int i = 0; i < kNumStatuses && i < (int)statuses.size(); ++i) {
        if (statusRadio_[i]->GetValue()) { m.memberStatus = statuses[i]; break; }
    }

    auto &roles = UISupport::MemberRoles();
    m.memberRole = roles.back();
    for (int i = 0; i < kNumRoles && i < (int)roles.size(); ++i) {
        if (roleRadio_[i]->GetValue()) { m.memberRole = roles[i]; break; }
    }

    for (long i = 0; i < certList_->GetItemCount(); ++i) {
        std::string name = certList_->GetItemText(i, 0).ToStdString();
        std::string date = certList_->GetItemText(i, 1).ToStdString();
        if (!name.empty()) m.certifications[name] = date;
    }

    if (!UISupport::IsValidEmail(m.email)) {
        wxMessageBox("Invalid email address.", "Validation Error",
                     wxOK | wxICON_WARNING, this);
        return false;
    }

    auto [ok, newId, msg] = Database::Get().SaveMember(m);
    if (!ok) {
        wxMessageBox(msg, "Save Error", wxOK | wxICON_ERROR, this);
        return false;
    }
    currentMemberId_ = newId;
    return true;
}

// ─────────────────────────────────────────────────────────────────────────────
//  Event handlers
// ─────────────────────────────────────────────────────────────────────────────

void DemographicsTab::OnMemberSelected(wxListEvent &evt)
{
    int memberId = static_cast<int>(memberList_->GetItemData(evt.GetIndex()));
    LoadMemberIntoForm(memberId);
}

void DemographicsTab::OnLastNameSelected(wxCommandEvent &)
{
    // When user picks an existing last name from the dropdown, load that member
    wxString ln = lastNameCombo_->GetValue();
    auto members = Database::Get().GetAllMembers();
    for (auto &m : members) {
        if (m.lastName == ln.ToStdString()) {
            LoadMemberIntoForm(m.id);
            return;
        }
    }
}

void DemographicsTab::OnNewMember(wxCommandEvent &)
{
    ClearForm();
    lastNameCombo_->SetFocus();
}

void DemographicsTab::OnSaveMember(wxCommandEvent &)
{
    if (SaveCurrentMember()) {
        RefreshMemberList();
        wxMessageBox("Member saved.", "Saved", wxOK | wxICON_INFORMATION, this);
    }
}

void DemographicsTab::OnDeleteMember(wxCommandEvent &)
{
    if (currentMemberId_ < 0) return;
    int answer = wxMessageBox("Delete this member and all their attendance records?",
                              "Confirm Delete", wxYES_NO | wxICON_WARNING, this);
    if (answer != wxYES) return;

    auto [ok, msg] = Database::Get().DeleteMember(currentMemberId_);
    if (!ok) {
        wxMessageBox(msg, "Error", wxOK | wxICON_ERROR, this);
        return;
    }
    ClearForm();
    RefreshMemberList();
}

void DemographicsTab::OnClearMember(wxCommandEvent &)
{
    ClearForm();
}

void DemographicsTab::OnCertMatrixPdf(wxCommandEvent &)
{
    wxMessageBox("Certification Matrix PDF is not yet implemented.",
                 "Coming Soon", wxOK | wxICON_INFORMATION, this);
}

void DemographicsTab::OnCertActivated(wxListEvent &evt)
{
    long row = evt.GetIndex();
    wxString certName = certList_->GetItemText(row, 0);
    wxString current  = certList_->GetItemText(row, 1);

    CertDateDialog dlg(this, certName, current);
    if (dlg.ShowModal() == wxID_OK) {
        certList_->SetItem(row, 1, dlg.GetDate());
        if (currentMemberId_ > 0)
            SaveCurrentMember();
    }
}
