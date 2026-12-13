#pragma once

/*
 * Database — SQLite3 singleton for the Training Attendance Tracker.
 *
 * Mirrors Python database.py DatabaseManager.
 * Uses DbRow = map<string,string> for result rows (same pattern as RigExecutive).
 */

#include <string>
#include <vector>
#include <map>
#include <optional>
#include <tuple>

#include <sqlite3.h>

using DbRow = std::map<std::string, std::string>;

// ── Member data ───────────────────────────────────────────────────────────────
struct Member {
    int         id                     = -1;
    std::string firstName;
    std::string lastName;
    std::string address;
    std::string cellPhone;
    std::string homePhone;
    std::string email;
    std::string alternateEmail;
    std::string emergencyContactName;
    std::string emergencyContactPhone;
    std::string hamCallsign;
    bool        missionEligible        = false;
    std::string memberStatus           = "Member";  // Member, Candidate, Affiliate, Pre-Candidate
    std::string memberRole             = "None";    // None, Canine Handler, Field Support, ...
    std::map<std::string, std::string> certifications; // cert_name -> date_completed
};

// ── Session data ──────────────────────────────────────────────────────────────
struct Session {
    int         id          = -1;
    std::string location;
    std::string date;        // MM/DD/YYYY
    std::string type;        // Weekend Training, Weeknight Training, Mission, Team Meeting, Other
    std::string description;
};

// ── Attendance summary row ────────────────────────────────────────────────────
struct AttendanceSummaryRow {
    int         memberId;
    std::string firstName;
    std::string lastName;
    std::string memberStatus;
    bool        attended;
};

class Database
{
public:
    static Database &Get();

    // ── Connection lifecycle ──────────────────────────────────────────────────
    bool Open(const std::string &dbPath);
    void Close();
    bool IsOpen() const { return db_ != nullptr; }
    std::string DbPath() const { return dbPath_; }

    // Create all tables if they don't exist; run schema migrations.
    // Returns true on success.
    bool Initialize();

    // ── Training locations ────────────────────────────────────────────────────
    bool                     AddLocation(const std::string &name);
    bool                     RemoveLocation(const std::string &name);
    std::vector<std::string> GetLocations() const;

    // ── Members ───────────────────────────────────────────────────────────────
    // Returns (success, member_id, message)
    std::tuple<bool, int, std::string> SaveMember(const Member &m);
    std::tuple<bool, std::string>      DeleteMember(int memberId);
    std::optional<Member>              GetMember(int memberId) const;
    std::optional<Member>              GetMemberByName(const std::string &first,
                                                       const std::string &last) const;
    std::vector<Member>                GetAllMembers() const;
    std::vector<std::string>           GetUniqueLastNames() const;

    // ── Sessions ──────────────────────────────────────────────────────────────
    std::tuple<bool, int, std::string> SaveSession(const Session &s);
    std::tuple<bool, std::string>      DeleteSession(int sessionId);
    std::optional<Session>             GetSession(int sessionId) const;
    std::optional<Session>             GetSessionByDateLocation(const std::string &date,
                                                                const std::string &location) const;
    std::vector<Session>               GetAllSessions() const;   // newest first
    std::vector<Session>               GetSessionsByDate(const std::string &date) const;

    // ── Attendance ────────────────────────────────────────────────────────────
    bool UpdateAttendance(int sessionId, int memberId, bool attended);
    std::map<int, bool> GetSessionAttendance(int sessionId) const;
    bool GetAttendanceStatus(int sessionId, int memberId) const;
    std::vector<AttendanceSummaryRow> GetMemberAttendanceSummary(int sessionId) const;

    // ── Certification types ───────────────────────────────────────────────────
    std::vector<std::string> GetCertificationTypes() const;
    bool AddCertificationType(const std::string &name);
    bool RemoveCertificationType(const std::string &name);

    // ── Users ─────────────────────────────────────────────────────────────────
    std::vector<std::string> GetUsers() const;
    bool AddUser(const std::string &username);

    // ── Backup export / import ────────────────────────────────────────────────
    // Returns JSON string of all data.
    std::string ExportAllDataJson() const;
    // Imports from JSON string produced by ExportAllDataJson().
    std::tuple<bool, std::string> ImportAllDataJson(const std::string &json);

private:
    Database()  = default;
    ~Database() { Close(); }
    Database(const Database &) = delete;
    Database &operator=(const Database &) = delete;

    sqlite3    *db_     = nullptr;
    std::string dbPath_;

    // Schema helpers
    void EnsureTablesExist();
    void SyncCertificationsFromJson();

    // Member helpers
    void                     SaveMemberCertifications(int memberId,
                                 const std::map<std::string, std::string> &certs);
    std::map<std::string, std::string> GetMemberCertifications(int memberId) const;
    Member                   RowToMember(sqlite3_stmt *stmt) const;

    // Session helpers
    void InitAttendanceForSession(int sessionId);
    Session RowToSession(sqlite3_stmt *stmt) const;

    // Low-level exec helper — returns SQLITE_OK or error code
    int Exec(const char *sql) const;
};
