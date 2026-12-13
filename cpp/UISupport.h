#pragma once

/*
 * UISupport — validation helpers, definitions, and certification loader.
 *
 * Mirrors Python ui_support.py (non-tkinter parts only).
 */

#include <string>
#include <vector>
#include <tuple>
#include <map>

namespace UISupport
{
    // ── Certifications ────────────────────────────────────────────────────────
    // Loads names from certifications.json beside the exe; returns defaults on failure.
    std::vector<std::string> LoadCertificationNames();

    // ── Member status / role lists ─────────────────────────────────────────────
    const std::vector<std::string> &MemberStatuses();
    const std::vector<std::string> &MemberRoles();

    // ── Session types ─────────────────────────────────────────────────────────
    const std::vector<std::string> &SessionTypes();

    // Suggest session type from a day-of-week: 0=Sun,1=Mon,...,6=Sat
    std::string SuggestSessionType(int dayOfWeek);

    // ── Date helpers ──────────────────────────────────────────────────────────
    // Validate and normalise a MM/DD/YYYY string.
    // Returns {true, normalised} or {false, error_message}.
    std::tuple<bool, std::string> ValidateDate(const std::string &dateStr);

    // Format a std::tm as MM/DD/YYYY.
    std::string FormatDate(const std::tm &t);

    // Parse MM/DD/YYYY into std::tm; returns false on failure.
    bool ParseDate(const std::string &dateStr, std::tm &out);

    // Get year from a MM/DD/YYYY string; returns -1 on failure.
    int YearFromDate(const std::string &dateStr);

    // ── Phone helpers ─────────────────────────────────────────────────────────
    // Normalise to (XXX) XXX-XXXX; returns empty on invalid input.
    std::string NormalisePhone(const std::string &raw);

    // ── Email validation ──────────────────────────────────────────────────────
    bool IsValidEmail(const std::string &email);

    // ── Sorting ───────────────────────────────────────────────────────────────
    // Status sort priority: Member=0, Candidate=1, Affiliate=2, Pre-Candidate=3, other=4
    int StatusSortKey(const std::string &status);

    // ── Colour constants (wxColour hex strings for use in Excel / PDF) ────────
    // Session-type header colours (match Python openpyxl fills)
    struct SessionColours {
        std::string header;  // e.g. "4F81BD"
        std::string light;   // alternating row
    };
    SessionColours GetSessionColours(const std::string &sessionType);
}
