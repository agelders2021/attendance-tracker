#pragma once

#include <wx/wx.h>
#include <wx/timer.h>

/*
 * SplashScreen — startup splash shown while the app initialises.
 *
 * Mirrors Python splash_screen.py:
 *  - 500x500 borderless window, centred on screen
 *  - 5-second countdown with progress gauge
 *  - "Stop Countdown" and "Close This Screen" buttons
 *  - Auto-closes when countdown reaches 0
 */

class SplashScreen : public wxFrame
{
public:
    SplashScreen(const wxString &version  = "1.0.9-alpha",
                 const wxString &appTitle = "Training Attendance Tracker",
                 const wxString &github   = "github.com/agelders2021/attendance-tracker");

private:
    wxGauge  *gauge_      = nullptr;
    wxStaticText *countdownText_ = nullptr;
    wxTimer   timer_;
    int       remainingTenths_ = 50; // 5 seconds × 10

    void OnTimer(wxTimerEvent &);
    void OnStopCountdown(wxCommandEvent &);
    void OnClose(wxCommandEvent &);

    wxDECLARE_EVENT_TABLE();
};
