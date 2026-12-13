#include "PdfReport.h"
#include "Database.h"
#include "UISupport.h"

#include <podofo/podofo.h>

#include <ctime>
#include <sstream>
#include <iomanip>
#include <algorithm>
#include <fstream>

using namespace PoDoFo;

// ─────────────────────────────────────────────────────────────────────────────
//  Helpers
// ─────────────────────────────────────────────────────────────────────────────

static std::string MonthName(int month) // 1-based
{
    static const char *names[] = {
        "January","February","March","April","May","June",
        "July","August","September","October","November","December"
    };
    if (month < 1 || month > 12) return "";
    return names[month - 1];
}

// Returns {year, month} pairs for the last N months (including current).
static std::vector<std::pair<int,int>> RecentMonths(int count)
{
    std::time_t now = std::time(nullptr);
    std::tm *tm     = std::localtime(&now);
    int year  = tm->tm_year + 1900;
    int month = tm->tm_mon  + 1;

    std::vector<std::pair<int,int>> out;
    for (int i = 0; i < count; ++i) {
        out.push_back({year, month});
        if (--month < 1) { month = 12; --year; }
    }
    std::reverse(out.begin(), out.end());
    return out;
}

// Is a session date (MM/DD/YYYY) in the given year/month?
static bool InMonth(const std::string &date, int year, int month)
{
    std::tm t{};
    if (!UISupport::ParseDate(date, t)) return false;
    return (t.tm_year + 1900 == year) && (t.tm_mon + 1 == month);
}

// ─────────────────────────────────────────────────────────────────────────────
//  Internal document builder
// ─────────────────────────────────────────────────────────────────────────────

static void BuildDocument(PdfMemDocument &doc, const PdfReportOptions &opts)
{
    auto &db = Database::Get();

    auto months  = RecentMonths(opts.monthsBack);
    auto members = db.GetAllMembers();
    auto sessions = db.GetAllSessions();

    // Filter sessions to those in our date window
    std::string oldest;
    if (!months.empty()) {
        auto [y, m] = months.front();
        char buf[16];
        std::snprintf(buf, sizeof(buf), "01/%02d/%04d", m, y);
        oldest = buf;
    }

    // Sort members: status first, then name
    std::sort(members.begin(), members.end(), [](const Member &a, const Member &b) {
        int sa = UISupport::StatusSortKey(a.memberStatus);
        int sb = UISupport::StatusSortKey(b.memberStatus);
        if (sa != sb) return sa < sb;
        if (a.lastName != b.lastName) return a.lastName < b.lastName;
        return a.firstName < b.firstName;
    });

    // Page setup (letter: 612 x 792 pts)
    const double kW = 612, kH = 792;
    const double kMarginL = 36, kMarginR = 36, kMarginT = 72, kMarginB = 36;
    const double kBodyW = kW - kMarginL - kMarginR;

    // Fonts
    PdfFont &font  = doc.GetFonts().GetStandard14Font(PdfStandard14FontType::Helvetica);
    PdfFont &fontB = doc.GetFonts().GetStandard14Font(PdfStandard14FontType::HelveticaBold);

    // Group sessions by month
    for (auto &[year, month] : months) {
        std::vector<Session> monthSessions;
        for (auto &s : sessions)
            if (InMonth(s.date, year, month)) monthSessions.push_back(s);

        if (monthSessions.empty() && months.size() > 1) continue;

        // Sort sessions by date ascending within month
        std::sort(monthSessions.begin(), monthSessions.end(),
            [](const Session &a, const Session &b) { return a.date < b.date; });

        // ── Page ──────────────────────────────────────────────────────────────
        auto &page = doc.GetPages().CreatePage(PdfPage::CreateStandardPageSize(PdfPageSize::Letter));
        PdfPainter painter;
        painter.SetCanvas(page);

        double y = kH - kMarginT;

        // Title
        painter.TextState.SetFont(fontB, 16);
        painter.DrawText(opts.title, kMarginL, y);
        y -= 20;

        // Month / Year subtitle
        painter.TextState.SetFont(fontB, 12);
        std::string subtitle = MonthName(month) + " " + std::to_string(year);
        painter.DrawText(subtitle, kMarginL, y);
        y -= 18;

        // Column layout
        // Name col + one col per session + Mission Eligible col
        int   nSessions  = static_cast<int>(monthSessions.size());
        double nameW     = 150;
        double missionW  = 60;
        double sessColW  = nSessions > 0
                          ? (kBodyW - nameW - missionW) / nSessions
                          : 40;
        if (sessColW < 30) sessColW = 30;

        // Header row
        painter.TextState.SetFont(fontB, 9);
        double x = kMarginL;
        painter.DrawText("Name", x, y);
        x += nameW;
        for (auto &s : monthSessions) {
            // Short date: MM/DD
            std::string shortDate = s.date.substr(0, 5);
            painter.DrawText(shortDate, x, y);
            x += sessColW;
        }
        painter.DrawText("Mission\nEligible", x, y);
        y -= 14;

        // Separator line
        painter.GraphicsState.SetStrokingColor(PdfColor(0.0));
        painter.DrawLine(kMarginL, y, kW - kMarginR, y);
        y -= 4;

        // Member rows
        painter.TextState.SetFont(font, 8);
        bool altRow = false;
        for (auto &m : members) {
            if (y < kMarginB + 20) {
                // New page
                painter.FinishDrawing();
                auto &page2 = doc.GetPages().CreatePage(PdfPage::CreateStandardPageSize(PdfPageSize::Letter));
                painter.SetCanvas(page2);
                y = kH - kMarginT;
            }

            if (altRow) {
                painter.GraphicsState.SetNonStrokingColor(PdfColor(0.93, 0.93, 0.93));
                painter.DrawRectangle(kMarginL, y - 2, kBodyW, 12, PdfPathDrawMode::Fill);
                painter.GraphicsState.SetNonStrokingColor(PdfColor(0.0));
            }
            altRow = !altRow;

            x = kMarginL;
            std::string name = m.lastName + ", " + m.firstName;
            painter.DrawText(name, x, y);
            x += nameW;

            for (auto &s : monthSessions) {
                bool attended = db.GetAttendanceStatus(s.id, m.id);
                painter.DrawText(attended ? "Y" : "", x + sessColW/2 - 3, y);
                x += sessColW;
            }

            painter.DrawText(m.missionEligible ? "Yes" : "No", x, y);
            y -= 12;
        }

        painter.FinishDrawing();
    }
}

// ─────────────────────────────────────────────────────────────────────────────
//  Public API
// ─────────────────────────────────────────────────────────────────────────────

std::string PdfReport::Generate(const PdfReportOptions &opts)
{
    try {
        PdfMemDocument doc;
        BuildDocument(doc, opts);
        doc.Save(opts.outputPath);
        return {};
    } catch (const PdfError &e) {
        return std::string("PDF error: ") + e.what();
    } catch (const std::exception &e) {
        return std::string("Error: ") + e.what();
    }
}

std::vector<char> PdfReport::GenerateToMemory(const PdfReportOptions &opts)
{
    try {
        PdfMemDocument doc;
        BuildDocument(doc, opts);

        std::vector<char> buf;
        VectorStreamDevice device(buf);
        doc.Save(device);
        return buf;
    } catch (...) {
        return {};
    }
}
