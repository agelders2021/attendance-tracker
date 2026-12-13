#include "AppConfig.h"
#include "PasswordManager.h"

#include <wx/filename.h>
#include <wx/utils.h>

#include <fstream>
#include <sstream>
#include <string>

// ─────────────────────────────────────────────────────────────────────────────
//  Singleton
// ─────────────────────────────────────────────────────────────────────────────

AppConfig &AppConfig::Get()
{
    static AppConfig instance;
    return instance;
}

// ─────────────────────────────────────────────────────────────────────────────
//  File path  — ~/.attendance.json
// ─────────────────────────────────────────────────────────────────────────────

std::string AppConfig::JsonPath()
{
    wxFileName f(wxGetHomeDir(), ".attendance.json");
    return f.GetFullPath().ToStdString();
}

// ─────────────────────────────────────────────────────────────────────────────
//  Minimal JSON helpers (flat single-level object)
// ─────────────────────────────────────────────────────────────────────────────

static std::string FindValue(const std::string &src, const std::string &key)
{
    std::string needle = "\"" + key + "\"";
    size_t kpos = src.find(needle);
    if (kpos == std::string::npos) return {};

    size_t colon = src.find(':', kpos + needle.size());
    if (colon == std::string::npos) return {};

    size_t vs = colon + 1;
    while (vs < src.size() && (src[vs] == ' ' || src[vs] == '\t' ||
                                src[vs] == '\r' || src[vs] == '\n'))
        ++vs;

    size_t ve = vs;
    while (ve < src.size() && src[ve] != ',' && src[ve] != '}' &&
           src[ve] != '\r' && src[ve] != '\n')
        ++ve;

    std::string tok = src.substr(vs, ve - vs);
    while (!tok.empty() && (tok.back() == ' ' || tok.back() == '\t'))
        tok.pop_back();
    return tok;
}

static std::string ParseString(const std::string &tok)
{
    if (tok.empty() || tok == "null") return {};
    if (tok.size() >= 2 && tok.front() == '"' && tok.back() == '"')
        return tok.substr(1, tok.size() - 2);
    return {};
}

static int ParseInt(const std::string &tok, int defaultVal)
{
    if (tok.empty() || tok == "null") return defaultVal;
    try { return std::stoi(tok); } catch (...) { return defaultVal; }
}

static std::string JsonEscape(const std::string &s)
{
    std::string out;
    out.reserve(s.size());
    for (char c : s) {
        if      (c == '\\') out += "\\\\";
        else if (c == '"')  out += "\\\"";
        else                out += c;
    }
    return out;
}

static std::string StrVal(const std::string &s)
{
    return s.empty() ? "null" : "\"" + JsonEscape(s) + "\"";
}

// ─────────────────────────────────────────────────────────────────────────────
//  Load
// ─────────────────────────────────────────────────────────────────────────────

bool AppConfig::Load()
{
    std::ifstream f(JsonPath());
    if (!f.is_open()) return false;

    std::ostringstream ss;
    ss << f.rdbuf();
    std::string src = ss.str();

    primaryStorageFolder      = ParseString(FindValue(src, "primary_storage_folder"));
    secondaryBackupFolder     = ParseString(FindValue(src, "secondary_backup_folder"));
    excelParticipationFolder  = ParseString(FindValue(src, "excel_participation_folder"));
    windowGeometry            = ParseString(FindValue(src, "window_geometry"));
    lastTab                   = ParseInt   (FindValue(src, "last_tab"), 0);
    lastBackupCleanupDate     = ParseString(FindValue(src, "last_backup_cleanup_date"));
    lastEmailMonth            = ParseString(FindValue(src, "last_email_month"));
    smtpServer                = ParseString(FindValue(src, "smtp_server"));
    smtpPort                  = ParseInt   (FindValue(src, "smtp_port"), 587);
    smtpUsername              = ParseString(FindValue(src, "smtp_username"));
    senderEmail               = ParseString(FindValue(src, "sender_email"));
    senderPasswordEncrypted   = ParseString(FindValue(src, "sender_password_encrypted"));
    smtpEncryption            = ParseString(FindValue(src, "smtp_encryption"));
    pdfMonthsToReview         = ParseInt   (FindValue(src, "pdf_months_to_review"), 1);

    // Apply defaults for fields that came back empty
    if (smtpServer.empty())    smtpServer    = "smtp.gmail.com";
    if (smtpEncryption.empty()) smtpEncryption = "TLS";

    return true;
}

// ─────────────────────────────────────────────────────────────────────────────
//  Save
// ─────────────────────────────────────────────────────────────────────────────

bool AppConfig::Save() const
{
    std::ofstream f(JsonPath());
    if (!f.is_open()) return false;

    f << "{\n"
      << "  \"primary_storage_folder\": "      << StrVal(primaryStorageFolder)     << ",\n"
      << "  \"secondary_backup_folder\": "     << StrVal(secondaryBackupFolder)    << ",\n"
      << "  \"excel_participation_folder\": "  << StrVal(excelParticipationFolder) << ",\n"
      << "  \"window_geometry\": "             << StrVal(windowGeometry)           << ",\n"
      << "  \"last_tab\": "                    << lastTab                          << ",\n"
      << "  \"last_backup_cleanup_date\": "    << StrVal(lastBackupCleanupDate)    << ",\n"
      << "  \"last_email_month\": "            << StrVal(lastEmailMonth)           << ",\n"
      << "  \"smtp_server\": "                 << StrVal(smtpServer)               << ",\n"
      << "  \"smtp_port\": "                   << smtpPort                         << ",\n"
      << "  \"smtp_username\": "               << StrVal(smtpUsername)             << ",\n"
      << "  \"sender_email\": "                << StrVal(senderEmail)              << ",\n"
      << "  \"sender_password_encrypted\": "   << StrVal(senderPasswordEncrypted)  << ",\n"
      << "  \"smtp_encryption\": "             << StrVal(smtpEncryption)           << ",\n"
      << "  \"pdf_months_to_review\": "        << pdfMonthsToReview                << "\n"
      << "}\n";

    return f.good();
}

// ─────────────────────────────────────────────────────────────────────────────
//  Password convenience wrappers
// ─────────────────────────────────────────────────────────────────────────────

std::string AppConfig::GetSenderPassword() const
{
    return PasswordManager::Decrypt(senderPasswordEncrypted);
}

void AppConfig::SetSenderPassword(const std::string &plaintext)
{
    senderPasswordEncrypted = PasswordManager::Encrypt(plaintext);
}
