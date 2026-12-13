#include "ExcelExport.h"
#include "Database.h"
#include "UISupport.h"

#include <xlnt/xlnt.hpp>

#include <algorithm>
#include <sstream>
#include <iomanip>
#include <ctime>

// ─────────────────────────────────────────────────────────────────────────────
//  Helpers
// ─────────────────────────────────────────────────────────────────────────────

static const char *kMonthNames[] = {
    "January","February","March","April","May","June",
    "July","August","September","October","November","December"
};

static xlnt::color HexToXlntColor(const std::string &hex)
{
    unsigned r = 0, g = 0, b = 0;
    if (hex.size() == 6) {
        r = std::stoul(hex.substr(0, 2), nullptr, 16);
        g = std::stoul(hex.substr(2, 2), nullptr, 16);
        b = std::stoul(hex.substr(4, 2), nullptr, 16);
    }
    return xlnt::color(xlnt::rgb_color(
        static_cast<uint8_t>(r),
        static_cast<uint8_t>(g),
        static_cast<uint8_t>(b)));
}

static bool InMonth(const std::string &date, int year, int month)
{
    std::tm t{};
    if (!UISupport::ParseDate(date, t)) return false;
    return (t.tm_year + 1900 == year) && (t.tm_mon + 1 == month);
}

static bool InYear(const std::string &date, int year)
{
    return UISupport::YearFromDate(date) == year;
}

// ─────────────────────────────────────────────────────────────────────────────
//  Build a single month sheet
// ─────────────────────────────────────────────────────────────────────────────

static void BuildMonthSheet(xlnt::workbook &wb, int year, int month,
                             const std::vector<Member> &members,
                             const std::vector<Session> &allSessions)
{
    // Filter sessions for this month, sorted by date ascending
    std::vector<Session> monthSessions;
    for (auto &s : allSessions)
        if (InMonth(s.date, year, month)) monthSessions.push_back(s);

    // Sort by date
    std::sort(monthSessions.begin(), monthSessions.end(),
        [](const Session &a, const Session &b) { return a.date < b.date; });

    // Create or get sheet
    xlnt::worksheet ws;
    std::string sheetName = kMonthNames[month - 1];
    try {
        ws = wb.sheet_by_title(sheetName);
    } catch (...) {
        ws = wb.create_sheet();
        ws.title(sheetName);
    }

    auto &db = Database::Get();

    // ── Header row ────────────────────────────────────────────────────────────
    // Col A: "Name"
    xlnt::cell nameHdr = ws.cell("A1");
    nameHdr.value("Name");

    xlnt::font boldFont;
    boldFont.bold(true);
    nameHdr.font(boldFont);

    // Session date columns (B, C, ...)
    int col = 2; // 1-based, column B = 2
    for (auto &s : monthSessions) {
        auto colours = UISupport::GetSessionColours(s.type);
        xlnt::cell hdr = ws.cell(xlnt::cell_reference(col, 1));

        // Short date MM/DD
        std::string label = s.date.substr(0, 5) + "\n" + s.type;
        hdr.value(s.date.substr(0, 5));
        hdr.font(boldFont);

        hdr.fill(xlnt::fill::solid(HexToXlntColor(colours.header)));

        // Narrow column width
        ws.column_properties(xlnt::column_t(col)).width = 10;
        ++col;
    }

    // Mission Eligible column
    int missionCol = col;
    xlnt::cell mHdr = ws.cell(xlnt::cell_reference(missionCol, 1));
    mHdr.value("Mission\nEligible");
    mHdr.font(boldFont);
    ws.column_properties(xlnt::column_t(missionCol)).width = 12;

    // Name column width
    ws.column_properties(xlnt::column_t(1)).width = 25;

    // ── Data rows ─────────────────────────────────────────────────────────────
    // Sort members: status, then last name
    std::vector<Member> sortedMembers = members;
    std::sort(sortedMembers.begin(), sortedMembers.end(),
        [](const Member &a, const Member &b) {
            int sa = UISupport::StatusSortKey(a.memberStatus);
            int sb = UISupport::StatusSortKey(b.memberStatus);
            if (sa != sb) return sa < sb;
            if (a.lastName != b.lastName) return a.lastName < b.lastName;
            return a.firstName < b.firstName;
        });

    int row = 2;
    bool alt = false;
    for (auto &m : sortedMembers) {
        // Name cell
        xlnt::cell nameCell = ws.cell(xlnt::cell_reference(1, row));
        nameCell.value(m.lastName + ", " + m.firstName);

        // Alternating row colour
        if (alt) {
            nameCell.fill(xlnt::fill::solid(HexToXlntColor("F2F2F2")));
        }

        // Session attendance
        int c = 2;
        for (auto &s : monthSessions) {
            bool attended = db.GetAttendanceStatus(s.id, m.id);
            xlnt::cell attCell = ws.cell(xlnt::cell_reference(c, row));
            attCell.value(attended ? "Y" : "");
            if (alt) {
                auto colours = UISupport::GetSessionColours(s.type);
                attCell.fill(xlnt::fill::solid(HexToXlntColor(colours.light)));
            }
            ++c;
        }

        // Mission eligible
        xlnt::cell meCell = ws.cell(xlnt::cell_reference(missionCol, row));
        meCell.value(m.missionEligible ? "Yes" : "No");

        ++row;
        alt = !alt;
    }

    // Freeze top row
    ws.freeze_panes(ws.cell("A2"));
}

// ─────────────────────────────────────────────────────────────────────────────
//  Public API
// ─────────────────────────────────────────────────────────────────────────────

std::string ExcelExport::GenerateYear(int year, const std::string &outputFolder)
{
    try {
        auto &db      = Database::Get();
        auto members  = db.GetAllMembers();
        auto sessions = db.GetAllSessions();

        // Filter to this year
        std::vector<Session> yearSessions;
        for (auto &s : sessions)
            if (InYear(s.date, year)) yearSessions.push_back(s);

        xlnt::workbook wb;
        // Remove the default empty sheet
        wb.remove_sheet(wb.active_sheet());

        for (int month = 1; month <= 12; ++month) {
            // Only create sheet if there are sessions in this month
            bool hasSessions = false;
            for (auto &s : yearSessions)
                if (InMonth(s.date, year, month)) { hasSessions = true; break; }

            // Always create at least a stub sheet for months up to current
            std::time_t now = std::time(nullptr);
            std::tm *tm     = std::localtime(&now);
            int curYear  = tm->tm_year + 1900;
            int curMonth = tm->tm_mon  + 1;
            bool isFuture = (year > curYear) || (year == curYear && month > curMonth);

            if (!hasSessions && isFuture) continue;

            BuildMonthSheet(wb, year, month, members, yearSessions);
        }

        if (wb.sheet_count() == 0) {
            // Nothing to write
            return {};
        }

        // Make first sheet active
        wb.active_sheet(0);

        std::string path = outputFolder + "\\Participation-" + std::to_string(year) + ".xlsx";
        wb.save(path);
        return {};

    } catch (const std::exception &e) {
        return std::string("Excel error: ") + e.what();
    }
}

void ExcelExport::GenerateModifiedYears(const std::set<int> &years,
                                        const std::string &outputFolder)
{
    for (int year : years) {
        GenerateYear(year, outputFolder);
    }
}
