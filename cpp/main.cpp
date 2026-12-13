/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Copyright (C) 2026 Al Gelders
 *
 * Training Attendance Tracker — C++ / wxWidgets port
 */

#include "AppConfig.h"
#include "Database.h"
#include "MainWindow.h"
#include "SplashScreen.h"

#include <wx/wx.h>

class AttendanceApp : public wxApp
{
public:
    bool OnInit() override
    {
        // Load configuration from ~/.attendance.json
        AppConfig::Get().Load();

        // Show splash (it self-destructs after 5-second countdown)
        SplashScreen *splash = new SplashScreen("1.0.9-alpha",
                                                 "Training Attendance Tracker",
                                                 "github.com/agelders2021/attendance-tracker");

        // Process events so the splash actually renders while we init
        wxYield();

        // Create main window (hidden until splash closes or the user dismisses it)
        MainWindow *mainWin = new MainWindow();

        // The splash stays visible until its countdown expires or user closes it.
        // MainWindow is now shown from its own constructor (Show() is called there).

        return true;
    }
};

wxIMPLEMENT_APP(AttendanceApp);
