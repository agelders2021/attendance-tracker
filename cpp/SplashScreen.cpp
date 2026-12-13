#include "SplashScreen.h"

enum {
    ID_SPLASH_TIMER = wxID_HIGHEST + 100,
    ID_STOP_COUNTDOWN,
    ID_CLOSE_SPLASH,
};

wxBEGIN_EVENT_TABLE(SplashScreen, wxFrame)
    EVT_TIMER(ID_SPLASH_TIMER, SplashScreen::OnTimer)
    EVT_BUTTON(ID_STOP_COUNTDOWN, SplashScreen::OnStopCountdown)
    EVT_BUTTON(ID_CLOSE_SPLASH,   SplashScreen::OnClose)
wxEND_EVENT_TABLE()

SplashScreen::SplashScreen(const wxString &version,
                            const wxString &appTitle,
                            const wxString &github)
    : wxFrame(nullptr, wxID_ANY, "Loading...",
              wxDefaultPosition, wxSize(500, 500),
              wxBORDER_RAISED | wxSTAY_ON_TOP)
    , timer_(this, ID_SPLASH_TIMER)
{
    // Centre on screen
    CentreOnScreen();

    // White background panel
    wxPanel *panel = new wxPanel(this, wxID_ANY);
    panel->SetBackgroundColour(*wxWHITE);

    wxBoxSizer *vbox = new wxBoxSizer(wxVERTICAL);
    vbox->AddSpacer(40);

    // App title
    wxStaticText *titleLbl = new wxStaticText(panel, wxID_ANY, appTitle,
        wxDefaultPosition, wxDefaultSize, wxALIGN_CENTRE_HORIZONTAL);
    titleLbl->SetFont(wxFont(20, wxFONTFAMILY_SWISS, wxFONTSTYLE_NORMAL,
                             wxFONTWEIGHT_BOLD));
    titleLbl->SetForegroundColour(wxColour(44, 62, 80));
    vbox->Add(titleLbl, 0, wxALIGN_CENTRE_HORIZONTAL | wxBOTTOM, 10);

    // Version
    wxStaticText *verLbl = new wxStaticText(panel, wxID_ANY,
        "Version " + version,
        wxDefaultPosition, wxDefaultSize, wxALIGN_CENTRE_HORIZONTAL);
    verLbl->SetFont(wxFont(10, wxFONTFAMILY_SWISS, wxFONTSTYLE_NORMAL,
                           wxFONTWEIGHT_NORMAL));
    verLbl->SetForegroundColour(wxColour(127, 140, 141));
    vbox->Add(verLbl, 0, wxALIGN_CENTRE_HORIZONTAL | wxBOTTOM, 30);

    // Copyright
    wxStaticText *copyrightLbl = new wxStaticText(panel, wxID_ANY,
        "\u00A9 2026 Al Gelders",
        wxDefaultPosition, wxDefaultSize, wxALIGN_CENTRE_HORIZONTAL);
    copyrightLbl->SetFont(wxFont(11, wxFONTFAMILY_SWISS, wxFONTSTYLE_NORMAL,
                                 wxFONTWEIGHT_NORMAL));
    copyrightLbl->SetForegroundColour(wxColour(52, 73, 94));
    vbox->Add(copyrightLbl, 0, wxALIGN_CENTRE_HORIZONTAL | wxBOTTOM, 5);

    // License
    wxStaticText *licLbl = new wxStaticText(panel, wxID_ANY,
        "This program is free software licensed under\n"
        "the GNU General Public License v3.0\n\n"
        "You are free to use, modify, and distribute this software.",
        wxDefaultPosition, wxDefaultSize, wxALIGN_CENTRE_HORIZONTAL);
    licLbl->SetFont(wxFont(9, wxFONTFAMILY_SWISS, wxFONTSTYLE_NORMAL,
                           wxFONTWEIGHT_NORMAL));
    licLbl->SetForegroundColour(wxColour(127, 140, 141));
    vbox->Add(licLbl, 0, wxALIGN_CENTRE_HORIZONTAL | wxBOTTOM, 5);

    // GitHub URL
    wxStaticText *ghLbl = new wxStaticText(panel, wxID_ANY, github,
        wxDefaultPosition, wxDefaultSize, wxALIGN_CENTRE_HORIZONTAL);
    ghLbl->SetFont(wxFont(8, wxFONTFAMILY_SWISS, wxFONTSTYLE_NORMAL,
                          wxFONTWEIGHT_NORMAL));
    ghLbl->SetForegroundColour(wxColour(149, 165, 166));
    vbox->Add(ghLbl, 0, wxALIGN_CENTRE_HORIZONTAL | wxBOTTOM, 30);

    // Loading message
    wxStaticText *loadingLbl = new wxStaticText(panel, wxID_ANY,
        "Loading application...",
        wxDefaultPosition, wxDefaultSize, wxALIGN_CENTRE_HORIZONTAL);
    loadingLbl->SetFont(wxFont(9, wxFONTFAMILY_SWISS, wxFONTSTYLE_ITALIC,
                               wxFONTWEIGHT_NORMAL));
    loadingLbl->SetForegroundColour(wxColour(149, 165, 166));
    vbox->Add(loadingLbl, 0, wxALIGN_CENTRE_HORIZONTAL | wxBOTTOM, 5);

    // Countdown label
    countdownText_ = new wxStaticText(panel, wxID_ANY,
        "Auto-closing in 5 seconds...",
        wxDefaultPosition, wxDefaultSize, wxALIGN_CENTRE_HORIZONTAL);
    countdownText_->SetFont(wxFont(9, wxFONTFAMILY_SWISS, wxFONTSTYLE_NORMAL,
                                   wxFONTWEIGHT_NORMAL));
    countdownText_->SetForegroundColour(wxColour(127, 140, 141));
    vbox->Add(countdownText_, 0, wxALIGN_CENTRE_HORIZONTAL | wxBOTTOM, 5);

    // Progress gauge (counts down)
    gauge_ = new wxGauge(panel, wxID_ANY, 50,
                         wxDefaultPosition, wxSize(300, 16));
    gauge_->SetValue(50);
    vbox->Add(gauge_, 0, wxALIGN_CENTRE_HORIZONTAL | wxBOTTOM, 15);

    // Buttons
    wxBoxSizer *btnRow = new wxBoxSizer(wxHORIZONTAL);
    btnRow->Add(new wxButton(panel, ID_STOP_COUNTDOWN, "Stop Countdown",
                             wxDefaultPosition, wxSize(130, -1)), 0, wxRIGHT, 8);
    btnRow->Add(new wxButton(panel, ID_CLOSE_SPLASH, "Close This Screen",
                             wxDefaultPosition, wxSize(130, -1)));
    vbox->Add(btnRow, 0, wxALIGN_CENTRE_HORIZONTAL | wxBOTTOM, 10);

    panel->SetSizer(vbox);

    wxBoxSizer *root = new wxBoxSizer(wxVERTICAL);
    root->Add(panel, 1, wxALL | wxEXPAND, 10);
    SetSizer(root);

    Show();
    timer_.Start(100); // 100 ms ticks
}

void SplashScreen::OnTimer(wxTimerEvent &)
{
    if (remainingTenths_ <= 0) {
        timer_.Stop();
        Close(true);
        return;
    }

    gauge_->SetValue(remainingTenths_);

    if (remainingTenths_ % 10 == 0) {
        int seconds = remainingTenths_ / 10;
        if (seconds > 0)
            countdownText_->SetLabel(
                wxString::Format("Auto-closing in %d seconds...", seconds));
        else
            countdownText_->SetLabel("Auto-closing now...");
    }
    --remainingTenths_;
}

void SplashScreen::OnStopCountdown(wxCommandEvent &)
{
    timer_.Stop();
    countdownText_->SetLabel("Countdown stopped");
}

void SplashScreen::OnClose(wxCommandEvent &)
{
    timer_.Stop();
    Close(true);
}
