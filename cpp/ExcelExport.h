#pragma once

/*
 * ExcelExport — generates Participation-{year}.xlsx files using xlnt.
 *
 * One workbook per year, one sheet per month.
 * Columns: member name (Last, First), one column per session date,
 *          Mission Eligible.
 * Header row is colour-coded by session type.
 * Mirrors the Python openpyxl export in attendance.py.
 */

#include <string>
#include <set>

class ExcelExport
{
public:
    // Generate (or regenerate) Participation-{year}.xlsx in outputFolder.
    // Returns empty string on success, error message on failure.
    static std::string GenerateYear(int year, const std::string &outputFolder);

    // Regenerate all years found in modified set.
    static void GenerateModifiedYears(const std::set<int> &years,
                                      const std::string &outputFolder);
};
