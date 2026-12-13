#pragma once

#include <wx/wx.h>
#include <wx/notebook.h>

class SetupTab;
class DemographicsTab;
class SessionsTab;

/*
 * MainWindow — top-level wxFrame containing the 3-tab wxNotebook.
 *
 * On close:
 *  - Saves window geometry to AppConfig
 *  - Generates Excel files for modified years
 *  - Creates a backup if data was modified
 */
class MainWindow : public wxFrame
{
public:
    MainWindow();

private:
    wxNotebook     *notebook_         = nullptr;
    SetupTab       *setupTab_         = nullptr;
    DemographicsTab *demoTab_         = nullptr;
    SessionsTab    *sessionsTab_      = nullptr;

    void OnClose(wxCloseEvent &evt);
    void OnTabChanged(wxBookCtrlEvent &evt);

    // Open or create the database from AppConfig.primaryStorageFolder.
    void InitDatabase();

    wxDECLARE_EVENT_TABLE();
};
