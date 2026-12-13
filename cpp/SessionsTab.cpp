#include "SessionsTab.h"
#include "Database.h"
#include "AppConfig.h"
#include "UISupport.h"
#include "PdfReport.h"
#include "SmtpClient.h"
#include "EmailDialog.h"

#include <wx/statline.h>
#include <wx/filedlg.h>
#include <wx/filename.h>
#include <wx/spinctrl.h>
#include <wx/combobox.h>
#include <wx/calctrl.h>

// wxCAL_USE_GENERIC_CALENDAR forces the cross-platform generic calendar on
// Windows so that SetAttr() day-colouring works.  The constant is defined in
// <wx/msw/calctrl.h> which vcpkg does not expose directly; its value has been
// 0x0100 in every wxWidgets 3.x release.
#ifndef wxCAL_USE_GENERIC_CALENDAR
#  define wxCAL_USE_GENERIC_CALENDAR 0x0100
#endif

#include <ctime>
#include <algorithm>
#include <fstream>

enum {
    ID_CALENDAR        = wxID_HIGHEST + 600,
    ID_ATTENDANCE_LIST,
    ID_NEW_SESSION,
    ID_DELETE_SESSION,
    ID_CLEAR_SESSION,
    ID_MODIFY_SESSION,
    ID_REVIEW_PDF,
    ID_SEND_EMAIL,
    ID_SORT_LAST,
    ID_SORT_FIRST,
};

wxBEGIN_EVENT_TABLE(SessionsTab, wxPanel)
    EVT_CALENDAR_SEL_CHANGED(ID_CALENDAR,       SessionsTab::OnCalendarChanged)
    EVT_CALENDAR_PAGE_CHANGED(ID_CALENDAR,      SessionsTab::OnCalendarPageChanged)
    EVT_LIST_ITEM_ACTIVATED(ID_ATTENDANCE_LIST, SessionsTab::OnAttendanceToggled)
    EVT_BUTTON(ID_NEW_SESSION,                  SessionsTab::OnNewSession)
    EVT_BUTTON(ID_DELETE_SESSION,               SessionsTab::OnDeleteSession)
    EVT_BUTTON(ID_CLEAR_SESSION,                SessionsTab::OnClearSession)
    EVT_BUTTON(ID_MODIFY_SESSION,               SessionsTab::OnModifySession)
    EVT_BUTTON(ID_REVIEW_PDF,                   SessionsTab::OnReviewPdf)
    EVT_BUTTON(ID_SEND_EMAIL,                   SessionsTab::OnSendEmail)
    EVT_RADIOBUTTON(ID_SORT_LAST,               SessionsTab::OnSortChanged)
    EVT_RADIOBUTTON(ID_SORT_FIRST,              SessionsTab::OnSortChanged)
wxEND_EVENT_TABLE()

// ─────────────────────────────────────────────────────────────────────────────
//  Construction
// ─────────────────────────────────────────────────────────────────────────────

SessionsTab::SessionsTab(wxWindow *parent)
    : wxPanel(parent, wxID_ANY)
{
    wxBoxSizer *vbox = new wxBoxSizer(wxVERTICAL);

    // ── Session Details box ───────────────────────────────────────────────────
    {
        wxStaticBoxSizer *detBox = new wxStaticBoxSizer(wxHORIZONTAL, this, "Session Details");

        // Left: calendar — days with existing sessions are shaded light blue
        calCtrl_ = new wxCalendarCtrl(this, ID_CALENDAR, wxDateTime::Now(),
            wxDefaultPosition, wxDefaultSize,
            wxCAL_USE_GENERIC_CALENDAR | wxCAL_SHOW_HOLIDAYS | wxCAL_MONDAY_FIRST);
        detBox->Add(calCtrl_, 0, wxALL, 6);

        // Right column: location + session type stacked vertically
        wxBoxSizer *rightCol = new wxBoxSizer(wxVERTICAL);

        // Location row
        {
            wxBoxSizer *locRow = new wxBoxSizer(wxHORIZONTAL);
            locRow->Add(new wxStaticText(this, wxID_ANY, "Location:"),
                        0, wxALIGN_CENTRE_VERTICAL | wxRIGHT, 4);
            locationCtrl_ = new wxComboBox(this, wxID_ANY, "",
                wxDefaultPosition, wxSize(200,-1), 0, nullptr, wxCB_READONLY);
            locRow->Add(locationCtrl_, 0, wxALIGN_CENTRE_VERTICAL);
            rightCol->Add(locRow, 0, wxBOTTOM, 12);
        }

        // Session Type radios (vertical stack)
        rightCol->Add(new wxStaticText(this, wxID_ANY, "Session Type:"),
                      0, wxBOTTOM, 4);
        static const char *kTypeLabels[kNumTypes] = {
            "Weekend Training", "Weeknight Training", "Mission", "Team Meeting", "Other"
        };
        for (int i = 0; i < kNumTypes; ++i) {
            long style = (i == 0) ? wxRB_GROUP : 0;
            typeRadio_[i] = new wxRadioButton(this, wxID_ANY, kTypeLabels[i],
                wxDefaultPosition, wxDefaultSize, style);
            rightCol->Add(typeRadio_[i], 0, wxBOTTOM, 2);
        }

        detBox->Add(rightCol, 1, wxEXPAND | wxALL, 8);

        vbox->Add(detBox, 0, wxEXPAND | wxALL, 6);
    }

    // ── Button row ────────────────────────────────────────────────────────────
    {
        wxBoxSizer *btnRow = new wxBoxSizer(wxHORIZONTAL);
        btnRow->Add(new wxButton(this, ID_NEW_SESSION,    "New Session"),    0, wxRIGHT, 4);
        btnRow->Add(new wxButton(this, ID_DELETE_SESSION, "Delete Session"), 0, wxRIGHT, 4);
        btnRow->Add(new wxButton(this, ID_CLEAR_SESSION,  "Clear Form"),     0, wxRIGHT, 4);
        btnRow->Add(new wxButton(this, ID_MODIFY_SESSION,
                                 "Modify Date and/or Location"),             0, wxRIGHT, 0);
        btnRow->AddStretchSpacer();
        btnRow->Add(new wxButton(this, ID_REVIEW_PDF, "Review Attendance"),  0, wxRIGHT, 10);
        btnRow->Add(new wxStaticText(this, wxID_ANY, "Months to Review in email PDF:"),
                    0, wxALIGN_CENTRE_VERTICAL | wxRIGHT, 4);
        pdfMonthsCtrl_ = new wxSpinCtrl(this, wxID_ANY, "1",
            wxDefaultPosition, wxSize(55,-1), wxSP_ARROW_KEYS, 1, 24,
            AppConfig::Get().pdfMonthsToReview);
        btnRow->Add(pdfMonthsCtrl_, 0, wxALIGN_CENTRE_VERTICAL | wxRIGHT, 10);
        btnRow->Add(new wxButton(this, ID_SEND_EMAIL, "Send Monthly Email"), 0, 0);
        vbox->Add(btnRow, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 6);
    }

    // ── Member Attendance box ─────────────────────────────────────────────────
    {
        wxStaticBoxSizer *attBox = new wxStaticBoxSizer(wxVERTICAL, this, "Member Attendance");

        // Header: placeholder label on left, sort radios on right
        wxBoxSizer *hdr = new wxBoxSizer(wxHORIZONTAL);
        attendanceLabel_ = new wxStaticText(this, wxID_ANY,
            "Select a date to enable attendance tracking");
        hdr->Add(attendanceLabel_, 1, wxALIGN_CENTRE_VERTICAL);
        hdr->Add(new wxStaticText(this, wxID_ANY, "Sort by:"),
                 0, wxALIGN_CENTRE_VERTICAL | wxRIGHT, 6);
        sortLastRadio_ = new wxRadioButton(this, ID_SORT_LAST, "Last Name",
            wxDefaultPosition, wxDefaultSize, wxRB_GROUP);
        sortFirstRadio_ = new wxRadioButton(this, ID_SORT_FIRST, "First Name");
        sortLastRadio_->SetValue(true);
        hdr->Add(sortLastRadio_,  0, wxALIGN_CENTRE_VERTICAL | wxRIGHT, 8);
        hdr->Add(sortFirstRadio_, 0, wxALIGN_CENTRE_VERTICAL);
        attBox->Add(hdr, 0, wxEXPAND | wxALL, 4);

        attendanceList_ = new wxListCtrl(this, ID_ATTENDANCE_LIST,
            wxDefaultPosition, wxDefaultSize,
            wxLC_REPORT | wxLC_SINGLE_SEL | wxBORDER_SUNKEN);
        attendanceList_->InsertColumn(0, "Name",     wxLIST_FORMAT_LEFT,   220);
        attendanceList_->InsertColumn(1, "Status",   wxLIST_FORMAT_LEFT,   120);
        attendanceList_->InsertColumn(2, "Attended", wxLIST_FORMAT_CENTRE,  80);
        attBox->Add(attendanceList_, 1, wxEXPAND | wxALL, 4);

        vbox->Add(attBox, 1, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 6);
    }

    SetSizer(vbox);

    RefreshLocationChoice();
    RefreshSessionList();   // also calls MarkSessionDates()

    // Suggest session type based on today's weekday
    {
        wxDateTime today = wxDateTime::Now();
        int wday = static_cast<int>(today.GetWeekDay()); // 0=Sun … 6=Sat
        std::string suggested = UISupport::SuggestSessionType(wday);
        auto &types = UISupport::SessionTypes();
        for (int i = 0; i < kNumTypes && i < (int)types.size(); ++i)
            typeRadio_[i]->SetValue(types[i] == suggested);
    }
}

// ─────────────────────────────────────────────────────────────────────────────
//  Helpers
// ─────────────────────────────────────────────────────────────────────────────

void SessionsTab::RefreshLocationChoice()
{
    wxString sel = locationCtrl_->GetValue();
    locationCtrl_->Clear();
    for (auto &loc : Database::Get().GetLocations())
        locationCtrl_->Append(loc);
    if (!sel.IsEmpty())
        locationCtrl_->SetValue(sel);
    if (locationCtrl_->GetCount() > 0 && locationCtrl_->GetValue().IsEmpty())
        locationCtrl_->SetSelection(0);
}

void SessionsTab::RefreshSessionList()
{
    cachedSessions_ = Database::Get().GetAllSessions();
    RefreshLocationChoice();
    MarkSessionDates();
}

void SessionsTab::MarkSessionDates(wxDateTime month)
{
    if (!calCtrl_) return;

    // Use the provided month, or fall back to whatever the calendar shows now
    if (!month.IsValid())
        month = calCtrl_->GetDate();

    // Clear all day attributes for the current month view
    for (int day = 1; day <= 31; ++day)
        calCtrl_->ResetAttr(day);

    // Determine which month/year to shade
    int displayedMonth = static_cast<int>(month.GetMonth()); // 0-based (Jan=0)
    int displayedYear  = month.GetYear();

    // Light-blue background, steel-blue border for session days
    for (auto &s : cachedSessions_) {
        int mo = 0, dy = 0, yr = 0;
        if (std::sscanf(s.date.c_str(), "%d/%d/%d", &mo, &dy, &yr) == 3) {
            if ((mo - 1) == displayedMonth && yr == displayedYear) {
                auto *attr = new wxCalendarDateAttr();
                attr->SetBackgroundColour(wxColour(173, 216, 230)); // light blue
                attr->SetBorderColour(wxColour(70, 130, 180));      // steel blue
                calCtrl_->SetAttr(dy, attr);   // control takes ownership
            }
        }
    }
    calCtrl_->Refresh();
}

void SessionsTab::RefreshAttendanceList()
{
    attendanceList_->DeleteAllItems();
    if (currentSessionId_ < 0) return;

    auto rows = Database::Get().GetMemberAttendanceSummary(currentSessionId_);

    bool sortFirst = sortFirstRadio_->GetValue();
    std::sort(rows.begin(), rows.end(),
        [sortFirst](const AttendanceSummaryRow &a, const AttendanceSummaryRow &b) {
            int sa = UISupport::StatusSortKey(a.memberStatus);
            int sb = UISupport::StatusSortKey(b.memberStatus);
            if (sa != sb) return sa < sb;
            if (sortFirst) {
                if (a.firstName != b.firstName) return a.firstName < b.firstName;
                return a.lastName < b.lastName;
            }
            if (a.lastName != b.lastName) return a.lastName < b.lastName;
            return a.firstName < b.firstName;
        });

    long row = 0;
    for (auto &r : rows) {
        std::string name = sortFirst
            ? r.firstName + " " + r.lastName
            : r.lastName + ", " + r.firstName;

        long idx = attendanceList_->InsertItem(row, name);
        attendanceList_->SetItem(idx, 1, r.memberStatus);
        attendanceList_->SetItem(idx, 2, r.attended ? "Y" : "No");
        attendanceList_->SetItemData(idx, r.memberId);

        wxColour bg = (row % 2 == 0) ? *wxWHITE : wxColour(242, 242, 242);
        attendanceList_->SetItemBackgroundColour(idx, bg);
        ++row;
    }
}

std::string SessionsTab::GetSelectedSessionType() const
{
    auto &types = UISupport::SessionTypes();
    for (int i = 0; i < kNumTypes && i < (int)types.size(); ++i)
        if (typeRadio_[i]->GetValue()) return types[i];
    return types[0];
}

void SessionsTab::SaveToConfig()
{
    AppConfig::Get().pdfMonthsToReview = pdfMonthsCtrl_->GetValue();
}

// ─────────────────────────────────────────────────────────────────────────────
//  Event handlers
// ─────────────────────────────────────────────────────────────────────────────

void SessionsTab::OnCalendarChanged(wxCalendarEvent &evt)
{
    wxDateTime dt = evt.GetDate();
    std::string dateStr = dt.Format("%m/%d/%Y").ToStdString();

    // If an existing session falls on this date, load it
    for (auto &s : cachedSessions_) {
        if (s.date == dateStr) {
            currentSessionId_ = s.id;
            for (unsigned i = 0; i < locationCtrl_->GetCount(); ++i) {
                if (locationCtrl_->GetString(i).ToStdString() == s.location) {
                    locationCtrl_->SetSelection(i);
                    break;
                }
            }
            auto &types = UISupport::SessionTypes();
            for (int i = 0; i < kNumTypes && i < (int)types.size(); ++i)
                typeRadio_[i]->SetValue(types[i] == s.type);
            RefreshAttendanceList();
            attendanceLabel_->SetLabel("Attendance for " + dateStr);
            return;
        }
    }

    // No existing session — suggest type by weekday, clear attendance
    currentSessionId_ = -1;
    int wday = static_cast<int>(dt.GetWeekDay()); // 0=Sun … 6=Sat
    std::string suggested = UISupport::SuggestSessionType(wday);
    auto &types = UISupport::SessionTypes();
    for (int i = 0; i < kNumTypes && i < (int)types.size(); ++i)
        typeRadio_[i]->SetValue(types[i] == suggested);
    attendanceList_->DeleteAllItems();
    attendanceLabel_->SetLabel("Select a date to enable attendance tracking");
}

void SessionsTab::OnCalendarPageChanged(wxCalendarEvent &evt)
{
    // Pass the new month from the event — calCtrl_->GetDate() may not yet reflect it
    MarkSessionDates(evt.GetDate());
}

void SessionsTab::OnNewSession(wxCommandEvent &)
{
    std::string dateStr = calCtrl_->GetDate().Format("%m/%d/%Y").ToStdString();
    auto [valid, normDate] = UISupport::ValidateDate(dateStr);
    if (!valid) {
        wxMessageBox(normDate, "Invalid Date", wxOK | wxICON_WARNING, this);
        return;
    }
    if (locationCtrl_->GetCount() == 0) {
        wxMessageBox("Add at least one location in the Setup tab first.",
                     "No Locations", wxOK | wxICON_WARNING, this);
        return;
    }

    Session s;
    s.id       = -1;
    s.date     = normDate;
    s.location = locationCtrl_->GetValue().ToStdString();
    s.type     = GetSelectedSessionType();

    auto [ok, newId, msg] = Database::Get().SaveSession(s);
    if (!ok) {
        wxMessageBox(msg, "Error", wxOK | wxICON_ERROR, this);
        return;
    }
    currentSessionId_ = newId;
    modifiedYears_.insert(UISupport::YearFromDate(s.date));
    RefreshSessionList();   // also re-marks session dates on calendar
    RefreshAttendanceList();
    attendanceLabel_->SetLabel("Attendance for " + normDate);
}

void SessionsTab::OnDeleteSession(wxCommandEvent &)
{
    if (currentSessionId_ < 0) return;
    int answer = wxMessageBox("Delete this session and all attendance records?",
                              "Confirm", wxYES_NO | wxICON_WARNING, this);
    if (answer != wxYES) return;

    auto opt = Database::Get().GetSession(currentSessionId_);
    if (opt) modifiedYears_.insert(UISupport::YearFromDate(opt->date));

    Database::Get().DeleteSession(currentSessionId_);
    currentSessionId_ = -1;
    RefreshSessionList();
    attendanceList_->DeleteAllItems();
    attendanceLabel_->SetLabel("Select a date to enable attendance tracking");
}

void SessionsTab::OnClearSession(wxCommandEvent &)
{
    currentSessionId_ = -1;

    wxDateTime today = wxDateTime::Now();
    calCtrl_->SetDate(today);

    if (locationCtrl_->GetCount() > 0)
        locationCtrl_->SetSelection(0);

    int wday = static_cast<int>(today.GetWeekDay());
    std::string suggested = UISupport::SuggestSessionType(wday);
    auto &types = UISupport::SessionTypes();
    for (int i = 0; i < kNumTypes && i < (int)types.size(); ++i)
        typeRadio_[i]->SetValue(types[i] == suggested);

    attendanceList_->DeleteAllItems();
    attendanceLabel_->SetLabel("Select a date to enable attendance tracking");
}

void SessionsTab::OnModifySession(wxCommandEvent &)
{
    if (currentSessionId_ < 0) {
        wxMessageBox("No session selected. Use 'New Session' to create one.",
                     "No Session Selected", wxOK | wxICON_WARNING, this);
        return;
    }

    std::string dateStr = calCtrl_->GetDate().Format("%m/%d/%Y").ToStdString();
    auto [valid, normDate] = UISupport::ValidateDate(dateStr);
    if (!valid) {
        wxMessageBox(normDate, "Invalid Date", wxOK | wxICON_WARNING, this);
        return;
    }

    Session s;
    s.id       = currentSessionId_;
    s.date     = normDate;
    s.location = locationCtrl_->GetValue().ToStdString();
    s.type     = GetSelectedSessionType();

    auto [ok, newId, msg] = Database::Get().SaveSession(s);
    if (!ok) {
        wxMessageBox(msg, "Error", wxOK | wxICON_ERROR, this);
        return;
    }
    modifiedYears_.insert(UISupport::YearFromDate(s.date));
    RefreshSessionList();   // also re-marks session dates on calendar
}

void SessionsTab::OnAttendanceToggled(wxListEvent &evt)
{
    if (currentSessionId_ < 0) return;
    long row = evt.GetIndex();
    int memberId = static_cast<int>(attendanceList_->GetItemData(row));
    bool current = (attendanceList_->GetItemText(row, 2) == "Y");
    bool newVal  = !current;

    Database::Get().UpdateAttendance(currentSessionId_, memberId, newVal);
    attendanceList_->SetItem(row, 2, newVal ? "Y" : "No");

    auto opt = Database::Get().GetSession(currentSessionId_);
    if (opt) modifiedYears_.insert(UISupport::YearFromDate(opt->date));
}

void SessionsTab::OnSortChanged(wxCommandEvent &)
{
    RefreshAttendanceList();
}

void SessionsTab::OnReviewPdf(wxCommandEvent &)
{
    wxFileDialog dlg(this, "Save PDF Report", "", "attendance_report.pdf",
                     "PDF files (*.pdf)|*.pdf",
                     wxFD_SAVE | wxFD_OVERWRITE_PROMPT);
    if (dlg.ShowModal() != wxID_OK) return;

    PdfReportOptions opts;
    opts.outputPath = dlg.GetPath().ToStdString();
    opts.monthsBack = pdfMonthsCtrl_->GetValue();
    opts.title      = "Training Attendance Report";

    std::string err = PdfReport::Generate(opts);
    if (!err.empty())
        wxMessageBox(err, "PDF Error", wxOK | wxICON_ERROR, this);
    else
        wxMessageBox("PDF saved to:\n" + opts.outputPath,
                     "Report Generated", wxOK | wxICON_INFORMATION, this);
}

void SessionsTab::OnSendEmail(wxCommandEvent &)
{
    auto members = Database::Get().GetAllMembers();
    std::vector<std::string> emails;
    for (auto &m : members)
        if (!m.email.empty()) emails.push_back(m.email);

    if (emails.empty()) {
        wxMessageBox("No member email addresses found.",
                     "No Recipients", wxOK | wxICON_WARNING, this);
        return;
    }

    EmailDialog dlg(this, emails);
    if (dlg.ShowModal() != wxID_OK) return;
    auto selected = dlg.GetSelectedEmails();
    if (selected.empty()) return;

    PdfReportOptions pdfOpts;
    pdfOpts.monthsBack = pdfMonthsCtrl_->GetValue();
    auto pdfData = PdfReport::GenerateToMemory(pdfOpts);

    std::vector<EmailAttachment> attachments;
    if (!pdfData.empty()) {
        EmailAttachment att;
        att.filename    = "attendance_report.pdf";
        att.contentType = "application/pdf";
        att.data        = pdfData;
        attachments.push_back(att);
    }

    auto &cfg = AppConfig::Get();
    SmtpClient smtp;
    smtp.SetServer(cfg.smtpServer, cfg.smtpPort);
    smtp.SetCredentials(cfg.smtpUsername, cfg.GetSenderPassword());
    smtp.SetEncryption(cfg.smtpEncryption);

    std::time_t now = std::time(nullptr);
    std::tm *tm = std::localtime(&now);
    char month[32];
    std::strftime(month, sizeof(month), "%B %Y", tm);

    std::string subject = std::string("Training Attendance Report — ") + month;
    std::string body    = "Please find the attached training attendance report for " +
                          std::string(month) + ".\n\nThis email was sent automatically.";

    std::string err = smtp.Send(cfg.senderEmail, selected, subject, body, attachments);
    if (!err.empty())
        wxMessageBox("Failed to send email:\n" + err, "Email Error",
                     wxOK | wxICON_ERROR, this);
    else {
        char ym[8];
        std::strftime(ym, sizeof(ym), "%Y-%m", tm);
        cfg.lastEmailMonth = ym;
        cfg.Save();
        wxMessageBox("Email sent successfully.", "Email Sent",
                     wxOK | wxICON_INFORMATION, this);
    }
}
