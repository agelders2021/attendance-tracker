#include "UISupport.h"

#include <wx/stdpaths.h>
#include <wx/filename.h>

#include <fstream>
#include <sstream>
#include <iomanip>
#include <regex>
#include <ctime>
#include <cctype>
#include <algorithm>

namespace UISupport
{

// ─────────────────────────────────────────────────────────────────────────────
//  Certifications
// ─────────────────────────────────────────────────────────────────────────────

static const std::vector<std::string> kDefaultCerts = {
    "Pack Check",
    "On-line Base Medical",
    "Crime Scene Preservation",
    "WFA",
    "WFR",
    "License",
    "NM SAR Field Certification",
    "Fitness Hike 1",
    "Fitness Hike 2",
    "Fitness Hike 3",
};

std::vector<std::string> LoadCertificationNames()
{
    // Look for certifications.json beside the executable
    wxFileName f(wxStandardPaths::Get().GetExecutablePath());
    f.SetFullName("certifications.json");
    std::string path = f.GetFullPath().ToStdString();

    std::ifstream in(path);
    if (!in.is_open()) return kDefaultCerts;

    std::ostringstream ss;
    ss << in.rdbuf();
    std::string src = ss.str();

    // Find the "certifications" array and extract quoted strings
    size_t arrStart = src.find('[');
    size_t arrEnd   = src.rfind(']');
    if (arrStart == std::string::npos || arrEnd == std::string::npos)
        return kDefaultCerts;

    std::vector<std::string> names;
    std::string arr = src.substr(arrStart + 1, arrEnd - arrStart - 1);
    size_t pos = 0;
    while (pos < arr.size()) {
        size_t q1 = arr.find('"', pos);
        if (q1 == std::string::npos) break;
        size_t q2 = arr.find('"', q1 + 1);
        if (q2 == std::string::npos) break;
        names.push_back(arr.substr(q1 + 1, q2 - q1 - 1));
        pos = q2 + 1;
    }
    return names.empty() ? kDefaultCerts : names;
}

// ─────────────────────────────────────────────────────────────────────────────
//  Static lists
// ─────────────────────────────────────────────────────────────────────────────

const std::vector<std::string> &MemberStatuses()
{
    static const std::vector<std::string> v = {
        "Member", "Candidate", "Affiliate", "Pre-Candidate"
    };
    return v;
}

const std::vector<std::string> &MemberRoles()
{
    static const std::vector<std::string> v = {
        "Canine Handler", "Field Support", "Base Support",
        "Provisional Field Support", "None"
    };
    return v;
}

const std::vector<std::string> &SessionTypes()
{
    static const std::vector<std::string> v = {
        "Weekend Training", "Weeknight Training", "Mission", "Team Meeting", "Other"
    };
    return v;
}

// dayOfWeek: 0=Sun,1=Mon,...,6=Sat  (std::tm tm_wday)
std::string SuggestSessionType(int dayOfWeek)
{
    return (dayOfWeek == 0 || dayOfWeek == 6) ? "Weekend Training" : "Weeknight Training";
}

// ─────────────────────────────────────────────────────────────────────────────
//  Date helpers
// ─────────────────────────────────────────────────────────────────────────────

bool ParseDate(const std::string &dateStr, std::tm &out)
{
    if (dateStr.size() < 8) return false;
    std::istringstream ss(dateStr);
    ss >> std::get_time(&out, "%m/%d/%Y");
    return !ss.fail();
}

std::string FormatDate(const std::tm &t)
{
    char buf[16];
    std::strftime(buf, sizeof(buf), "%m/%d/%Y", &t);
    return buf;
}

std::tuple<bool, std::string> ValidateDate(const std::string &dateStr)
{
    if (dateStr.empty()) return {true, ""};

    std::tm t{};
    if (!ParseDate(dateStr, t)) return {false, "Invalid date format. Use MM/DD/YYYY"};

    // Check range: not before 2000, not more than 1 year in future
    std::time_t now = std::time(nullptr);
    std::tm *nowTm = std::localtime(&now);

    if (t.tm_year + 1900 < 2000) return {false, "Date cannot be before year 2000"};

    std::tm future = *nowTm;
    future.tm_year += 1;
    if (std::mktime(&t) > std::mktime(&future))
        return {false, "Date cannot be more than 1 year in the future"};

    return {true, FormatDate(t)};
}

int YearFromDate(const std::string &dateStr)
{
    std::tm t{};
    if (!ParseDate(dateStr, t)) return -1;
    return t.tm_year + 1900;
}

// ─────────────────────────────────────────────────────────────────────────────
//  Phone helpers
// ─────────────────────────────────────────────────────────────────────────────

std::string NormalisePhone(const std::string &raw)
{
    std::string digits;
    for (char c : raw)
        if (std::isdigit(static_cast<unsigned char>(c))) digits += c;

    if (digits.size() == 11 && digits[0] == '1') digits = digits.substr(1);
    if (digits.size() != 10) return raw;

    return "(" + digits.substr(0, 3) + ") " + digits.substr(3, 3) + "-" + digits.substr(6);
}

// ─────────────────────────────────────────────────────────────────────────────
//  Email validation
// ─────────────────────────────────────────────────────────────────────────────

bool IsValidEmail(const std::string &email)
{
    if (email.empty()) return true; // empty is allowed
    static const std::regex pattern(
        R"([a-zA-Z0-9._%+\-]+@[a-zA-Z0-9.\-]+\.[a-zA-Z]{2,})");
    return std::regex_match(email, pattern);
}

// ─────────────────────────────────────────────────────────────────────────────
//  Sorting
// ─────────────────────────────────────────────────────────────────────────────

int StatusSortKey(const std::string &status)
{
    if (status == "Member")        return 0;
    if (status == "Candidate")     return 1;
    if (status == "Affiliate")     return 2;
    if (status == "Pre-Candidate") return 3;
    return 4;
}

// ─────────────────────────────────────────────────────────────────────────────
//  Colour constants
// ─────────────────────────────────────────────────────────────────────────────

SessionColours GetSessionColours(const std::string &sessionType)
{
    if (sessionType == "Weekend Training")   return {"4F81BD", "DCE6F1"};
    if (sessionType == "Weeknight Training") return {"9BBB59", "EBF1DE"};
    if (sessionType == "Mission")            return {"C0504D", "F2DCDB"};
    if (sessionType == "Team Meeting")       return {"F79646", "FDEADA"};
    return {"7F7F7F", "D9D9D9"}; // Other
}

} // namespace UISupport
