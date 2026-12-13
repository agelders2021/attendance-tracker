#pragma once

#include <wx/wx.h>
#include <wx/listctrl.h>
#include <wx/combobox.h>
#include <wx/calctrl.h>
#include <wx/spinctrl.h>
#include <set>
#include <vector>

#include "Database.h"

/*
 * SessionsTab — create sessions, record attendance, generate reports & email.
 *
 * Layout:
 *  - Session Details box  (wxCalendarCtrl on left | Location combobox + Session Type radios on right)
 *  - Button row           (New Session | Delete Session | Clear Form | Modify Date and/or Location
 *                          [space] | Review Attendance | Months to Review spinctrl | Send Monthly Email)
 *  - Member Attendance    (header label + Sort by radios, full-width attendance list)
 *
 * Calendar days that have existing sessions are shaded light blue via MarkSessionDates().
 */
class SessionsTab : public wxPanel
{
public:
    explicit SessionsTab(wxWindow *parent);

    std::set<int> &ModifiedYears() { return modifiedYears_; }

    // Repopulate session cache from the database (also called by MainWindow on tab switch).
    void RefreshSessionList();

    // Save PDF months spinctrl value to AppConfig (called by MainWindow on close).
    void SaveToConfig();

private:
    // Session Details form
    wxCalendarCtrl *calCtrl_          = nullptr;
    wxComboBox     *locationCtrl_     = nullptr;

    static constexpr int kNumTypes = 5;
    wxRadioButton *typeRadio_[kNumTypes] = {};

    // Member Attendance
    wxStaticText  *attendanceLabel_   = nullptr;
    wxListCtrl    *attendanceList_    = nullptr;
    wxRadioButton *sortLastRadio_     = nullptr;
    wxRadioButton *sortFirstRadio_    = nullptr;

    // PDF months (moved here from SetupTab)
    wxSpinCtrl    *pdfMonthsCtrl_     = nullptr;

    int currentSessionId_ = -1;
    std::set<int> modifiedYears_;
    std::vector<Session> cachedSessions_;   // used to look up sessions by date

    // Helpers
    void RefreshLocationChoice();
    void RefreshAttendanceList();
    void MarkSessionDates(wxDateTime month = wxDefaultDateTime); // shade calendar days that have sessions
    std::string GetSelectedSessionType() const;

    // Event handlers
    void OnCalendarChanged(wxCalendarEvent &);      // day selection changed
    void OnCalendarPageChanged(wxCalendarEvent &);  // month/year navigation
    void OnNewSession(wxCommandEvent &);
    void OnDeleteSession(wxCommandEvent &);
    void OnClearSession(wxCommandEvent &);
    void OnModifySession(wxCommandEvent &);
    void OnAttendanceToggled(wxListEvent &);
    void OnSortChanged(wxCommandEvent &);
    void OnReviewPdf(wxCommandEvent &);
    void OnSendEmail(wxCommandEvent &);

    wxDECLARE_EVENT_TABLE();
};
