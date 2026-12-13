#pragma once

/*
 * PdfReport — attendance PDF report generator using PoDoFo.
 *
 * Generates a letter-size report covering a configurable number of months,
 * listing each member's attendance at each session in that period.
 */

#include <string>
#include <vector>

struct PdfReportOptions {
    std::string title         = "Training Attendance Report";
    int         monthsBack    = 1;   // how many months to include
    std::string outputPath;          // full path to write .pdf
};

class PdfReport
{
public:
    // Generate the PDF and write it to options.outputPath.
    // Returns empty string on success, error message on failure.
    static std::string Generate(const PdfReportOptions &options);

    // Generate PDF into an in-memory buffer (for email attachment).
    // Returns empty vector on failure.
    static std::vector<char> GenerateToMemory(const PdfReportOptions &options);
};
