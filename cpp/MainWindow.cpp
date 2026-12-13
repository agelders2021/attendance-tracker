#include "MainWindow.h"
#include "AppConfig.h"
#include "Database.h"
#include "ExcelExport.h"
#include "SetupTab.h"
#include "DemographicsTab.h"
#include "SessionsTab.h"

#include <wx/filename.h>
#include <wx/stdpaths.h>
#include <wx/dir.h>

#include <ctime>
#include <fstream>
#include <sstream>
#include <iomanip>

wxBEGIN_EVENT_TABLE(MainWindow, wxFrame)
    EVT_CLOSE(MainWindow::OnClose)
    EVT_NOTEBOOK_PAGE_CHANGED(wxID_ANY, MainWindow::OnTabChanged)
wxEND_EVENT_TABLE()

MainWindow::MainWindow()
    : wxFrame(nullptr, wxID_ANY, "Training Attendance Tracker",
              wxDefaultPosition, wxSize(1024, 768))
{
    // Restore saved geometry
    auto &cfg = AppConfig::Get();
    if (!cfg.windowGeometry.empty()) {
        int w = 1024, h = 768, x = -1, y = -1;
        std::sscanf(cfg.windowGeometry.c_str(), "%dx%d+%d+%d", &w, &h, &x, &y);
        SetSize(w, h);
        if (x >= 0 && y >= 0) SetPosition(wxPoint(x, y));
    }

    // Notebook
    notebook_ = new wxNotebook(this, wxID_ANY);

    setupTab_    = new SetupTab(notebook_);
    demoTab_     = new DemographicsTab(notebook_);
    sessionsTab_ = new SessionsTab(notebook_);

    notebook_->AddPage(setupTab_,    "Setup");
    notebook_->AddPage(demoTab_,     "Demographics");
    notebook_->AddPage(sessionsTab_, "Training Sessions");

    notebook_->SetSelection(cfg.lastTab);

    // Open DB if path is already configured
    InitDatabase();

    Centre();
    Show();
}

void MainWindow::InitDatabase()
{
    auto &cfg = AppConfig::Get();
    if (cfg.primaryStorageFolder.empty()) return;

    std::string dbPath = cfg.primaryStorageFolder + "\\training_tracker.db";
    bool isNew = !wxFileExists(dbPath);

    if (Database::Get().Open(dbPath)) {
        if (isNew) Database::Get().Initialize();
        // Refresh tabs that depend on the database
        demoTab_->RefreshMemberList();
        sessionsTab_->RefreshSessionList();
    }
}

void MainWindow::OnTabChanged(wxBookCtrlEvent &evt)
{
    AppConfig::Get().lastTab = evt.GetSelection();

    // Refresh data-dependent tabs when switching to them
    if (evt.GetSelection() == 1) {
        demoTab_->RefreshMemberList();
    }
    if (evt.GetSelection() == 2) {
        sessionsTab_->RefreshSessionList();
    }
    evt.Skip();
}

void MainWindow::OnClose(wxCloseEvent &evt)
{
    // Save window geometry
    auto &cfg = AppConfig::Get();
    wxRect r = GetRect();
    char buf[64];
    std::snprintf(buf, sizeof(buf), "%dx%d+%d+%d",
                  r.GetWidth(), r.GetHeight(), r.GetLeft(), r.GetTop());
    cfg.windowGeometry = buf;

    // Save tab values
    setupTab_->SaveToConfig();
    sessionsTab_->SaveToConfig();

    // Generate Excel for modified years
    auto &modYears = sessionsTab_->ModifiedYears();
    if (!modYears.empty() && !cfg.excelParticipationFolder.empty()) {
        ExcelExport::GenerateModifiedYears(modYears, cfg.excelParticipationFolder);
    }

    // Create backup if data was modified
    if (!modYears.empty() && !cfg.secondaryBackupFolder.empty()) {
        std::time_t now = std::time(nullptr);
        std::tm *tm = std::localtime(&now);
        char tsBuf[32];
        std::strftime(tsBuf, sizeof(tsBuf), "%Y%m%d_%H%M%S", tm);
        std::string backupPath = cfg.secondaryBackupFolder +
                                 "\\attendance-backup-" + tsBuf + ".json";
        std::string json = Database::Get().ExportAllDataJson();
        std::ofstream f(backupPath);
        if (f.is_open()) {
            char iso[32];
            std::strftime(iso, sizeof(iso), "%Y-%m-%dT%H:%M:%S", tm);
            f << "{\n  \"backup_timestamp\": \"" << iso << "\",\n"
              << "  \"data\": " << json << "\n}\n";
        }
    }

    // Prune old backups (older than 6 months) — once per month
    bool shouldClean = true;
    if (!cfg.lastBackupCleanupDate.empty()) {
        std::tm lastClean{};
        std::istringstream ss(cfg.lastBackupCleanupDate);
        ss >> std::get_time(&lastClean, "%Y-%m-%d");
        if (!ss.fail()) {
            std::time_t nowT = std::time(nullptr);
            std::time_t lastT = std::mktime(&lastClean);
            double daysDiff = std::difftime(nowT, lastT) / 86400.0;
            shouldClean = (daysDiff >= 30.0);
        }
    }
    if (shouldClean && !cfg.secondaryBackupFolder.empty()) {
        // Record cleanup date
        std::time_t now = std::time(nullptr);
        std::tm *tm = std::localtime(&now);
        char dateBuf[16];
        std::strftime(dateBuf, sizeof(dateBuf), "%Y-%m-%d", tm);
        cfg.lastBackupCleanupDate = dateBuf;

        // cutoff: 6 months ago
        std::time_t cutoff = now - (6LL * 30 * 86400);

        wxDir dir(cfg.secondaryBackupFolder);
        if (dir.IsOpened()) {
            wxString fname;
            bool more = dir.GetFirst(&fname, "attendance-backup-*.json");
            while (more) {
                // Parse timestamp from filename: attendance-backup-YYYYMMDD_HHMMSS.json
                wxString ts = fname.Mid(18, fname.Len() - 18 - 5);
                std::tm ft{};
                std::istringstream iss(ts.ToStdString());
                iss >> std::get_time(&ft, "%Y%m%d_%H%M%S");
                if (!iss.fail()) {
                    std::time_t fileT = std::mktime(&ft);
                    if (fileT < cutoff) {
                        wxRemoveFile(cfg.secondaryBackupFolder + "\\" + fname);
                    }
                }
                more = dir.GetNext(&fname);
            }
        }
    }

    cfg.Save();
    Database::Get().Close();
    evt.Skip(); // allow default close
}
