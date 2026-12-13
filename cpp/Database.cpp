#include "Database.h"
#include "UISupport.h"

#include <wx/filename.h>

#include <algorithm>
#include <sstream>
#include <stdexcept>
#include <cstring>

// ─────────────────────────────────────────────────────────────────────────────
//  Singleton
// ─────────────────────────────────────────────────────────────────────────────

Database &Database::Get()
{
    static Database instance;
    return instance;
}

// ─────────────────────────────────────────────────────────────────────────────
//  Connection
// ─────────────────────────────────────────────────────────────────────────────

bool Database::Open(const std::string &dbPath)
{
    Close();
    dbPath_ = dbPath;
    if (sqlite3_open(dbPath.c_str(), &db_) != SQLITE_OK) {
        sqlite3_close(db_);
        db_ = nullptr;
        return false;
    }
    sqlite3_exec(db_, "PRAGMA foreign_keys = ON;", nullptr, nullptr, nullptr);
    EnsureTablesExist();
    return true;
}

void Database::Close()
{
    if (db_) {
        sqlite3_close(db_);
        db_ = nullptr;
    }
}

int Database::Exec(const char *sql) const
{
    return sqlite3_exec(db_, sql, nullptr, nullptr, nullptr);
}

// ─────────────────────────────────────────────────────────────────────────────
//  Schema creation & migration
// ─────────────────────────────────────────────────────────────────────────────

bool Database::Initialize()
{
    if (!db_) return false;
    EnsureTablesExist();
    return true;
}

void Database::EnsureTablesExist()
{
    Exec(R"(
        CREATE TABLE IF NOT EXISTS members (
            id                      INTEGER PRIMARY KEY AUTOINCREMENT,
            first_name              TEXT NOT NULL,
            last_name               TEXT NOT NULL,
            address                 TEXT,
            cell_phone              TEXT,
            home_phone              TEXT,
            email                   TEXT,
            alternate_email         TEXT,
            emergency_contact_name  TEXT,
            emergency_contact_phone TEXT,
            ham_callsign            TEXT,
            mission_eligible        INTEGER DEFAULT 0,
            member_status           TEXT DEFAULT 'Member',
            member_role             TEXT DEFAULT 'None',
            created_at              TEXT DEFAULT CURRENT_TIMESTAMP,
            updated_at              TEXT DEFAULT CURRENT_TIMESTAMP,
            UNIQUE(first_name, last_name)
        )
    )");

    Exec(R"(
        CREATE TABLE IF NOT EXISTS certifications (
            id                  INTEGER PRIMARY KEY AUTOINCREMENT,
            member_id           INTEGER NOT NULL,
            certification_name  TEXT NOT NULL,
            date_completed      TEXT,
            FOREIGN KEY (member_id) REFERENCES members(id) ON DELETE CASCADE,
            UNIQUE(member_id, certification_name)
        )
    )");

    Exec(R"(
        CREATE TABLE IF NOT EXISTS training_sessions (
            id           INTEGER PRIMARY KEY AUTOINCREMENT,
            location     TEXT NOT NULL,
            session_date TEXT NOT NULL,
            session_type TEXT NOT NULL,
            description  TEXT,
            created_at   TEXT DEFAULT CURRENT_TIMESTAMP,
            updated_at   TEXT DEFAULT CURRENT_TIMESTAMP,
            UNIQUE(location, session_date)
        )
    )");

    Exec(R"(
        CREATE TABLE IF NOT EXISTS attendance (
            id         INTEGER PRIMARY KEY AUTOINCREMENT,
            session_id INTEGER NOT NULL,
            member_id  INTEGER NOT NULL,
            attended   INTEGER DEFAULT 0,
            updated_at TEXT DEFAULT CURRENT_TIMESTAMP,
            FOREIGN KEY (session_id) REFERENCES training_sessions(id) ON DELETE CASCADE,
            FOREIGN KEY (member_id)  REFERENCES members(id)           ON DELETE CASCADE,
            UNIQUE(session_id, member_id)
        )
    )");

    Exec(R"(
        CREATE TABLE IF NOT EXISTS training_locations (
            id            INTEGER PRIMARY KEY AUTOINCREMENT,
            location_name TEXT NOT NULL UNIQUE
        )
    )");

    Exec(R"(
        CREATE TABLE IF NOT EXISTS users (
            id         INTEGER PRIMARY KEY AUTOINCREMENT,
            username   TEXT NOT NULL UNIQUE,
            created_at TEXT DEFAULT CURRENT_TIMESTAMP
        )
    )");

    Exec(R"(
        CREATE TABLE IF NOT EXISTS certification_types (
            id                 INTEGER PRIMARY KEY AUTOINCREMENT,
            certification_name TEXT NOT NULL UNIQUE,
            sort_order         INTEGER DEFAULT 0
        )
    )");

    // Schema migrations — ADD COLUMN is idempotent-safe via try/ignore
    sqlite3_exec(db_, "ALTER TABLE attendance ADD COLUMN updated_at TEXT",
                 nullptr, nullptr, nullptr);
    sqlite3_exec(db_, "ALTER TABLE members ADD COLUMN member_status TEXT DEFAULT 'Member'",
                 nullptr, nullptr, nullptr);
    sqlite3_exec(db_, "ALTER TABLE members ADD COLUMN member_role TEXT DEFAULT 'None'",
                 nullptr, nullptr, nullptr);

    // Ensure default user
    Exec("INSERT OR IGNORE INTO users (username) VALUES ('default')");

    // Sync certification_types from certifications.json
    SyncCertificationsFromJson();
}

void Database::SyncCertificationsFromJson()
{
    auto certs = UISupport::LoadCertificationNames();
    Exec("DELETE FROM certification_types");
    sqlite3_stmt *stmt = nullptr;
    sqlite3_prepare_v2(db_,
        "INSERT INTO certification_types (certification_name, sort_order) VALUES (?,?)",
        -1, &stmt, nullptr);
    int i = 0;
    for (auto &c : certs) {
        sqlite3_bind_text(stmt, 1, c.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_int (stmt, 2, i++);
        sqlite3_step(stmt);
        sqlite3_reset(stmt);
    }
    sqlite3_finalize(stmt);
}

// ─────────────────────────────────────────────────────────────────────────────
//  Training locations
// ─────────────────────────────────────────────────────────────────────────────

bool Database::AddLocation(const std::string &name)
{
    sqlite3_stmt *s = nullptr;
    sqlite3_prepare_v2(db_,
        "INSERT INTO training_locations (location_name) VALUES (?)",
        -1, &s, nullptr);
    sqlite3_bind_text(s, 1, name.c_str(), -1, SQLITE_TRANSIENT);
    int rc = sqlite3_step(s);
    sqlite3_finalize(s);
    return rc == SQLITE_DONE;
}

bool Database::RemoveLocation(const std::string &name)
{
    sqlite3_stmt *s = nullptr;
    sqlite3_prepare_v2(db_,
        "DELETE FROM training_locations WHERE location_name = ?",
        -1, &s, nullptr);
    sqlite3_bind_text(s, 1, name.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_step(s);
    int rows = sqlite3_changes(db_);
    sqlite3_finalize(s);
    return rows > 0;
}

std::vector<std::string> Database::GetLocations() const
{
    std::vector<std::string> out;
    sqlite3_stmt *s = nullptr;
    sqlite3_prepare_v2(db_,
        "SELECT location_name FROM training_locations ORDER BY location_name",
        -1, &s, nullptr);
    while (sqlite3_step(s) == SQLITE_ROW)
        out.emplace_back(reinterpret_cast<const char *>(sqlite3_column_text(s, 0)));
    sqlite3_finalize(s);
    return out;
}

// ─────────────────────────────────────────────────────────────────────────────
//  Member helpers
// ─────────────────────────────────────────────────────────────────────────────

static std::string Col(sqlite3_stmt *s, int i)
{
    auto p = sqlite3_column_text(s, i);
    return p ? reinterpret_cast<const char *>(p) : "";
}

Member Database::RowToMember(sqlite3_stmt *s) const
{
    Member m;
    // Column order matches SELECT * FROM members
    m.id                     = sqlite3_column_int(s, 0);
    m.firstName              = Col(s, 1);
    m.lastName               = Col(s, 2);
    m.address                = Col(s, 3);
    m.cellPhone              = Col(s, 4);
    m.homePhone              = Col(s, 5);
    m.email                  = Col(s, 6);
    m.alternateEmail         = Col(s, 7);
    m.emergencyContactName   = Col(s, 8);
    m.emergencyContactPhone  = Col(s, 9);
    m.hamCallsign            = Col(s, 10);
    m.missionEligible        = sqlite3_column_int(s, 11) != 0;
    m.memberStatus           = Col(s, 12);
    m.memberRole             = Col(s, 13);
    if (m.memberStatus.empty()) m.memberStatus = "Member";
    if (m.memberRole.empty())   m.memberRole   = "None";
    m.certifications = GetMemberCertifications(m.id);
    return m;
}

std::map<std::string, std::string> Database::GetMemberCertifications(int memberId) const
{
    std::map<std::string, std::string> out;
    sqlite3_stmt *s = nullptr;
    sqlite3_prepare_v2(db_,
        "SELECT certification_name, date_completed FROM certifications WHERE member_id = ?",
        -1, &s, nullptr);
    sqlite3_bind_int(s, 1, memberId);
    while (sqlite3_step(s) == SQLITE_ROW)
        out[Col(s, 0)] = Col(s, 1);
    sqlite3_finalize(s);
    return out;
}

void Database::SaveMemberCertifications(int memberId,
    const std::map<std::string, std::string> &certs)
{
    sqlite3_stmt *s = nullptr;
    sqlite3_prepare_v2(db_, R"(
        INSERT INTO certifications (member_id, certification_name, date_completed)
        VALUES (?,?,?)
        ON CONFLICT(member_id, certification_name)
        DO UPDATE SET date_completed = excluded.date_completed
    )", -1, &s, nullptr);
    for (auto &[name, date] : certs) {
        sqlite3_bind_int (s, 1, memberId);
        sqlite3_bind_text(s, 2, name.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(s, 3, date.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_step(s);
        sqlite3_reset(s);
    }
    sqlite3_finalize(s);
}

// ─────────────────────────────────────────────────────────────────────────────
//  Members CRUD
// ─────────────────────────────────────────────────────────────────────────────

std::tuple<bool, int, std::string> Database::SaveMember(const Member &m)
{
    if (m.firstName.empty() || m.lastName.empty())
        return {false, -1, "First and last name are required"};

    auto bindMember = [&](sqlite3_stmt *s, int off) {
        // off = starting bind index (1-based)
        sqlite3_bind_text(s, off+0,  m.firstName.c_str(),             -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(s, off+1,  m.lastName.c_str(),              -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(s, off+2,  m.address.c_str(),               -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(s, off+3,  m.cellPhone.c_str(),             -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(s, off+4,  m.homePhone.c_str(),             -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(s, off+5,  m.email.c_str(),                 -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(s, off+6,  m.alternateEmail.c_str(),        -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(s, off+7,  m.emergencyContactName.c_str(),  -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(s, off+8,  m.emergencyContactPhone.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(s, off+9,  m.hamCallsign.c_str(),           -1, SQLITE_TRANSIENT);
        sqlite3_bind_int (s, off+10, m.missionEligible ? 1 : 0);
        sqlite3_bind_text(s, off+11, m.memberStatus.c_str(),          -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(s, off+12, m.memberRole.c_str(),            -1, SQLITE_TRANSIENT);
    };

    int memberId = m.id;
    std::string message;

    if (memberId > 0) {
        sqlite3_stmt *s = nullptr;
        sqlite3_prepare_v2(db_, R"(
            UPDATE members SET
                first_name=?, last_name=?, address=?, cell_phone=?, home_phone=?,
                email=?, alternate_email=?, emergency_contact_name=?,
                emergency_contact_phone=?, ham_callsign=?, mission_eligible=?,
                member_status=?, member_role=?, updated_at=CURRENT_TIMESTAMP
            WHERE id=?
        )", -1, &s, nullptr);
        bindMember(s, 1);
        sqlite3_bind_int(s, 14, memberId);
        sqlite3_step(s);
        sqlite3_finalize(s);
        message = "Member updated successfully";
    } else {
        // Check if exists by name
        sqlite3_stmt *chk = nullptr;
        sqlite3_prepare_v2(db_,
            "SELECT id FROM members WHERE first_name=? AND last_name=?",
            -1, &chk, nullptr);
        sqlite3_bind_text(chk, 1, m.firstName.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(chk, 2, m.lastName.c_str(),  -1, SQLITE_TRANSIENT);
        int existing = -1;
        if (sqlite3_step(chk) == SQLITE_ROW) existing = sqlite3_column_int(chk, 0);
        sqlite3_finalize(chk);

        if (existing > 0) {
            memberId = existing;
            sqlite3_stmt *s = nullptr;
            sqlite3_prepare_v2(db_, R"(
                UPDATE members SET
                    address=?, cell_phone=?, home_phone=?, email=?, alternate_email=?,
                    emergency_contact_name=?, emergency_contact_phone=?, ham_callsign=?,
                    mission_eligible=?, member_status=?, member_role=?,
                    updated_at=CURRENT_TIMESTAMP
                WHERE id=?
            )", -1, &s, nullptr);
            // bind without first/last (skip first 2 of full set)
            sqlite3_bind_text(s,  1, m.address.c_str(),               -1, SQLITE_TRANSIENT);
            sqlite3_bind_text(s,  2, m.cellPhone.c_str(),             -1, SQLITE_TRANSIENT);
            sqlite3_bind_text(s,  3, m.homePhone.c_str(),             -1, SQLITE_TRANSIENT);
            sqlite3_bind_text(s,  4, m.email.c_str(),                 -1, SQLITE_TRANSIENT);
            sqlite3_bind_text(s,  5, m.alternateEmail.c_str(),        -1, SQLITE_TRANSIENT);
            sqlite3_bind_text(s,  6, m.emergencyContactName.c_str(),  -1, SQLITE_TRANSIENT);
            sqlite3_bind_text(s,  7, m.emergencyContactPhone.c_str(), -1, SQLITE_TRANSIENT);
            sqlite3_bind_text(s,  8, m.hamCallsign.c_str(),           -1, SQLITE_TRANSIENT);
            sqlite3_bind_int (s,  9, m.missionEligible ? 1 : 0);
            sqlite3_bind_text(s, 10, m.memberStatus.c_str(),          -1, SQLITE_TRANSIENT);
            sqlite3_bind_text(s, 11, m.memberRole.c_str(),            -1, SQLITE_TRANSIENT);
            sqlite3_bind_int (s, 12, memberId);
            sqlite3_step(s);
            sqlite3_finalize(s);
            message = "Existing member updated successfully";
        } else {
            sqlite3_stmt *s = nullptr;
            sqlite3_prepare_v2(db_, R"(
                INSERT INTO members (
                    first_name, last_name, address, cell_phone, home_phone,
                    email, alternate_email, emergency_contact_name,
                    emergency_contact_phone, ham_callsign, mission_eligible,
                    member_status, member_role
                ) VALUES (?,?,?,?,?,?,?,?,?,?,?,?,?)
            )", -1, &s, nullptr);
            bindMember(s, 1);
            sqlite3_step(s);
            memberId = static_cast<int>(sqlite3_last_insert_rowid(db_));
            sqlite3_finalize(s);
            message = "New member added successfully";
        }
    }

    SaveMemberCertifications(memberId, m.certifications);
    return {true, memberId, message};
}

std::tuple<bool, std::string> Database::DeleteMember(int memberId)
{
    Exec(("DELETE FROM certifications WHERE member_id=" + std::to_string(memberId)).c_str());
    Exec(("DELETE FROM attendance WHERE member_id="     + std::to_string(memberId)).c_str());
    sqlite3_stmt *s = nullptr;
    sqlite3_prepare_v2(db_, "DELETE FROM members WHERE id=?", -1, &s, nullptr);
    sqlite3_bind_int(s, 1, memberId);
    sqlite3_step(s);
    int rows = sqlite3_changes(db_);
    sqlite3_finalize(s);
    return rows > 0
        ? std::make_tuple(true,  "Member deleted successfully")
        : std::make_tuple(false, "Member not found");
}

std::optional<Member> Database::GetMember(int memberId) const
{
    sqlite3_stmt *s = nullptr;
    sqlite3_prepare_v2(db_, "SELECT * FROM members WHERE id=?", -1, &s, nullptr);
    sqlite3_bind_int(s, 1, memberId);
    std::optional<Member> result;
    if (sqlite3_step(s) == SQLITE_ROW) result = RowToMember(s);
    sqlite3_finalize(s);
    return result;
}

std::optional<Member> Database::GetMemberByName(const std::string &first,
                                                  const std::string &last) const
{
    sqlite3_stmt *s = nullptr;
    sqlite3_prepare_v2(db_,
        "SELECT * FROM members WHERE first_name=? AND last_name=?", -1, &s, nullptr);
    sqlite3_bind_text(s, 1, first.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(s, 2, last.c_str(),  -1, SQLITE_TRANSIENT);
    std::optional<Member> result;
    if (sqlite3_step(s) == SQLITE_ROW) result = RowToMember(s);
    sqlite3_finalize(s);
    return result;
}

std::vector<Member> Database::GetAllMembers() const
{
    std::vector<Member> out;
    sqlite3_stmt *s = nullptr;
    sqlite3_prepare_v2(db_,
        "SELECT * FROM members ORDER BY last_name, first_name", -1, &s, nullptr);
    while (sqlite3_step(s) == SQLITE_ROW)
        out.push_back(RowToMember(s));
    sqlite3_finalize(s);
    return out;
}

std::vector<std::string> Database::GetUniqueLastNames() const
{
    std::vector<std::string> out;
    sqlite3_stmt *s = nullptr;
    sqlite3_prepare_v2(db_,
        "SELECT DISTINCT last_name FROM members ORDER BY last_name", -1, &s, nullptr);
    while (sqlite3_step(s) == SQLITE_ROW)
        out.emplace_back(Col(s, 0));
    sqlite3_finalize(s);
    return out;
}

// ─────────────────────────────────────────────────────────────────────────────
//  Session helpers
// ─────────────────────────────────────────────────────────────────────────────

Session Database::RowToSession(sqlite3_stmt *s) const
{
    Session sess;
    sess.id          = sqlite3_column_int(s, 0);
    sess.location    = Col(s, 1);
    sess.date        = Col(s, 2);
    sess.type        = Col(s, 3);
    sess.description = Col(s, 4);
    return sess;
}

void Database::InitAttendanceForSession(int sessionId)
{
    sqlite3_stmt *members = nullptr;
    sqlite3_prepare_v2(db_, "SELECT id FROM members", -1, &members, nullptr);
    sqlite3_stmt *ins = nullptr;
    sqlite3_prepare_v2(db_,
        "INSERT OR IGNORE INTO attendance (session_id, member_id, attended) VALUES (?,?,0)",
        -1, &ins, nullptr);
    while (sqlite3_step(members) == SQLITE_ROW) {
        int mid = sqlite3_column_int(members, 0);
        sqlite3_bind_int(ins, 1, sessionId);
        sqlite3_bind_int(ins, 2, mid);
        sqlite3_step(ins);
        sqlite3_reset(ins);
    }
    sqlite3_finalize(ins);
    sqlite3_finalize(members);
}

// ─────────────────────────────────────────────────────────────────────────────
//  Sessions CRUD
// ─────────────────────────────────────────────────────────────────────────────

std::tuple<bool, int, std::string> Database::SaveSession(const Session &sess)
{
    if (sess.location.empty() || sess.date.empty())
        return {false, -1, "Location and date are required"};

    int sessionId = sess.id;
    std::string message;

    if (sessionId > 0) {
        sqlite3_stmt *s = nullptr;
        sqlite3_prepare_v2(db_, R"(
            UPDATE training_sessions SET
                location=?, session_date=?, session_type=?, description=?,
                updated_at=CURRENT_TIMESTAMP
            WHERE id=?
        )", -1, &s, nullptr);
        sqlite3_bind_text(s, 1, sess.location.c_str(),    -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(s, 2, sess.date.c_str(),        -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(s, 3, sess.type.c_str(),        -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(s, 4, sess.description.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_int (s, 5, sessionId);
        sqlite3_step(s);
        int rows = sqlite3_changes(db_);
        sqlite3_finalize(s);
        if (rows == 0) return {false, sessionId, "Session not found"};
        message = "Session updated successfully";
    } else {
        // Check for existing
        sqlite3_stmt *chk = nullptr;
        sqlite3_prepare_v2(db_,
            "SELECT id FROM training_sessions WHERE location=? AND session_date=?",
            -1, &chk, nullptr);
        sqlite3_bind_text(chk, 1, sess.location.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(chk, 2, sess.date.c_str(),     -1, SQLITE_TRANSIENT);
        int existing = -1;
        if (sqlite3_step(chk) == SQLITE_ROW) existing = sqlite3_column_int(chk, 0);
        sqlite3_finalize(chk);

        if (existing > 0) {
            sessionId = existing;
            sqlite3_stmt *s = nullptr;
            sqlite3_prepare_v2(db_, R"(
                UPDATE training_sessions SET
                    session_type=?, description=?, updated_at=CURRENT_TIMESTAMP
                WHERE id=?
            )", -1, &s, nullptr);
            sqlite3_bind_text(s, 1, sess.type.c_str(),        -1, SQLITE_TRANSIENT);
            sqlite3_bind_text(s, 2, sess.description.c_str(), -1, SQLITE_TRANSIENT);
            sqlite3_bind_int (s, 3, sessionId);
            sqlite3_step(s);
            sqlite3_finalize(s);
            message = "Existing session updated";
        } else {
            sqlite3_stmt *s = nullptr;
            sqlite3_prepare_v2(db_, R"(
                INSERT INTO training_sessions (location, session_date, session_type, description)
                VALUES (?,?,?,?)
            )", -1, &s, nullptr);
            sqlite3_bind_text(s, 1, sess.location.c_str(),    -1, SQLITE_TRANSIENT);
            sqlite3_bind_text(s, 2, sess.date.c_str(),        -1, SQLITE_TRANSIENT);
            sqlite3_bind_text(s, 3, sess.type.c_str(),        -1, SQLITE_TRANSIENT);
            sqlite3_bind_text(s, 4, sess.description.c_str(), -1, SQLITE_TRANSIENT);
            sqlite3_step(s);
            sessionId = static_cast<int>(sqlite3_last_insert_rowid(db_));
            sqlite3_finalize(s);
            InitAttendanceForSession(sessionId);
            message = "New session added successfully";
        }
    }
    return {true, sessionId, message};
}

std::tuple<bool, std::string> Database::DeleteSession(int sessionId)
{
    Exec(("DELETE FROM attendance WHERE session_id=" + std::to_string(sessionId)).c_str());
    sqlite3_stmt *s = nullptr;
    sqlite3_prepare_v2(db_, "DELETE FROM training_sessions WHERE id=?", -1, &s, nullptr);
    sqlite3_bind_int(s, 1, sessionId);
    sqlite3_step(s);
    int rows = sqlite3_changes(db_);
    sqlite3_finalize(s);
    return rows > 0
        ? std::make_tuple(true,  "Session deleted successfully")
        : std::make_tuple(false, "Session not found");
}

std::optional<Session> Database::GetSession(int sessionId) const
{
    sqlite3_stmt *s = nullptr;
    sqlite3_prepare_v2(db_,
        "SELECT id, location, session_date, session_type, description "
        "FROM training_sessions WHERE id=?", -1, &s, nullptr);
    sqlite3_bind_int(s, 1, sessionId);
    std::optional<Session> result;
    if (sqlite3_step(s) == SQLITE_ROW) result = RowToSession(s);
    sqlite3_finalize(s);
    return result;
}

std::optional<Session> Database::GetSessionByDateLocation(
    const std::string &date, const std::string &location) const
{
    sqlite3_stmt *s = nullptr;
    sqlite3_prepare_v2(db_,
        "SELECT id, location, session_date, session_type, description "
        "FROM training_sessions WHERE session_date=? AND location=?",
        -1, &s, nullptr);
    sqlite3_bind_text(s, 1, date.c_str(),     -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(s, 2, location.c_str(), -1, SQLITE_TRANSIENT);
    std::optional<Session> result;
    if (sqlite3_step(s) == SQLITE_ROW) result = RowToSession(s);
    sqlite3_finalize(s);
    return result;
}

std::vector<Session> Database::GetAllSessions() const
{
    std::vector<Session> out;
    sqlite3_stmt *s = nullptr;
    sqlite3_prepare_v2(db_,
        "SELECT id, location, session_date, session_type, description "
        "FROM training_sessions ORDER BY session_date DESC",
        -1, &s, nullptr);
    while (sqlite3_step(s) == SQLITE_ROW)
        out.push_back(RowToSession(s));
    sqlite3_finalize(s);
    return out;
}

std::vector<Session> Database::GetSessionsByDate(const std::string &date) const
{
    std::vector<Session> out;
    sqlite3_stmt *s = nullptr;
    sqlite3_prepare_v2(db_,
        "SELECT id, location, session_date, session_type, description "
        "FROM training_sessions WHERE session_date=?",
        -1, &s, nullptr);
    sqlite3_bind_text(s, 1, date.c_str(), -1, SQLITE_TRANSIENT);
    while (sqlite3_step(s) == SQLITE_ROW)
        out.push_back(RowToSession(s));
    sqlite3_finalize(s);
    return out;
}

// ─────────────────────────────────────────────────────────────────────────────
//  Attendance
// ─────────────────────────────────────────────────────────────────────────────

bool Database::UpdateAttendance(int sessionId, int memberId, bool attended)
{
    sqlite3_stmt *s = nullptr;
    sqlite3_prepare_v2(db_, R"(
        INSERT INTO attendance (session_id, member_id, attended, updated_at)
        VALUES (?,?,?,CURRENT_TIMESTAMP)
        ON CONFLICT(session_id, member_id)
        DO UPDATE SET attended=excluded.attended, updated_at=CURRENT_TIMESTAMP
    )", -1, &s, nullptr);
    sqlite3_bind_int(s, 1, sessionId);
    sqlite3_bind_int(s, 2, memberId);
    sqlite3_bind_int(s, 3, attended ? 1 : 0);
    int rc = sqlite3_step(s);
    sqlite3_finalize(s);
    return rc == SQLITE_DONE;
}

std::map<int, bool> Database::GetSessionAttendance(int sessionId) const
{
    std::map<int, bool> out;
    sqlite3_stmt *s = nullptr;
    sqlite3_prepare_v2(db_,
        "SELECT member_id, attended FROM attendance WHERE session_id=?",
        -1, &s, nullptr);
    sqlite3_bind_int(s, 1, sessionId);
    while (sqlite3_step(s) == SQLITE_ROW)
        out[sqlite3_column_int(s, 0)] = sqlite3_column_int(s, 1) != 0;
    sqlite3_finalize(s);
    return out;
}

bool Database::GetAttendanceStatus(int sessionId, int memberId) const
{
    sqlite3_stmt *s = nullptr;
    sqlite3_prepare_v2(db_,
        "SELECT attended FROM attendance WHERE session_id=? AND member_id=?",
        -1, &s, nullptr);
    sqlite3_bind_int(s, 1, sessionId);
    sqlite3_bind_int(s, 2, memberId);
    bool result = false;
    if (sqlite3_step(s) == SQLITE_ROW)
        result = sqlite3_column_int(s, 0) != 0;
    sqlite3_finalize(s);
    return result;
}

std::vector<AttendanceSummaryRow> Database::GetMemberAttendanceSummary(int sessionId) const
{
    std::vector<AttendanceSummaryRow> out;
    sqlite3_stmt *s = nullptr;
    sqlite3_prepare_v2(db_, R"(
        SELECT m.id, m.first_name, m.last_name, m.member_status,
               COALESCE(a.attended, 0)
        FROM members m
        LEFT JOIN attendance a ON m.id=a.member_id AND a.session_id=?
        ORDER BY m.last_name, m.first_name
    )", -1, &s, nullptr);
    sqlite3_bind_int(s, 1, sessionId);
    while (sqlite3_step(s) == SQLITE_ROW) {
        AttendanceSummaryRow r;
        r.memberId     = sqlite3_column_int(s, 0);
        r.firstName    = Col(s, 1);
        r.lastName     = Col(s, 2);
        r.memberStatus = Col(s, 3);
        if (r.memberStatus.empty()) r.memberStatus = "Member";
        r.attended     = sqlite3_column_int(s, 4) != 0;
        out.push_back(r);
    }
    sqlite3_finalize(s);
    return out;
}

// ─────────────────────────────────────────────────────────────────────────────
//  Certification types
// ─────────────────────────────────────────────────────────────────────────────

std::vector<std::string> Database::GetCertificationTypes() const
{
    std::vector<std::string> out;
    sqlite3_stmt *s = nullptr;
    sqlite3_prepare_v2(db_,
        "SELECT certification_name FROM certification_types ORDER BY sort_order, certification_name",
        -1, &s, nullptr);
    while (sqlite3_step(s) == SQLITE_ROW)
        out.emplace_back(Col(s, 0));
    sqlite3_finalize(s);
    return out.empty() ? UISupport::LoadCertificationNames() : out;
}

bool Database::AddCertificationType(const std::string &name)
{
    sqlite3_stmt *mx = nullptr;
    sqlite3_prepare_v2(db_, "SELECT MAX(sort_order) FROM certification_types", -1, &mx, nullptr);
    int maxOrd = 0;
    if (sqlite3_step(mx) == SQLITE_ROW) maxOrd = sqlite3_column_int(mx, 0);
    sqlite3_finalize(mx);

    sqlite3_stmt *s = nullptr;
    sqlite3_prepare_v2(db_,
        "INSERT INTO certification_types (certification_name, sort_order) VALUES (?,?)",
        -1, &s, nullptr);
    sqlite3_bind_text(s, 1, name.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_int (s, 2, maxOrd + 1);
    int rc = sqlite3_step(s);
    sqlite3_finalize(s);
    return rc == SQLITE_DONE;
}

bool Database::RemoveCertificationType(const std::string &name)
{
    sqlite3_stmt *s = nullptr;
    sqlite3_prepare_v2(db_,
        "DELETE FROM certification_types WHERE certification_name=?", -1, &s, nullptr);
    sqlite3_bind_text(s, 1, name.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_step(s);
    int rows = sqlite3_changes(db_);
    sqlite3_finalize(s);
    return rows > 0;
}

// ─────────────────────────────────────────────────────────────────────────────
//  Users
// ─────────────────────────────────────────────────────────────────────────────

std::vector<std::string> Database::GetUsers() const
{
    std::vector<std::string> out;
    sqlite3_stmt *s = nullptr;
    sqlite3_prepare_v2(db_,
        "SELECT username FROM users ORDER BY username", -1, &s, nullptr);
    while (sqlite3_step(s) == SQLITE_ROW)
        out.emplace_back(Col(s, 0));
    sqlite3_finalize(s);
    return out;
}

bool Database::AddUser(const std::string &username)
{
    sqlite3_stmt *s = nullptr;
    sqlite3_prepare_v2(db_,
        "INSERT INTO users (username) VALUES (?)", -1, &s, nullptr);
    sqlite3_bind_text(s, 1, username.c_str(), -1, SQLITE_TRANSIENT);
    int rc = sqlite3_step(s);
    sqlite3_finalize(s);
    return rc == SQLITE_DONE;
}

// ─────────────────────────────────────────────────────────────────────────────
//  Export / Import (JSON backup)
//  Uses a hand-rolled minimal JSON builder/parser to avoid adding a dep.
// ─────────────────────────────────────────────────────────────────────────────

static std::string JStr(const std::string &s)
{
    std::string out = "\"";
    for (char c : s) {
        if      (c == '"')  out += "\\\"";
        else if (c == '\\') out += "\\\\";
        else                out += c;
    }
    return out + "\"";
}

std::string Database::ExportAllDataJson() const
{
    std::ostringstream j;
    j << "{\n  \"members\": [\n";

    auto members = GetAllMembers();
    for (size_t i = 0; i < members.size(); ++i) {
        auto &m = members[i];
        j << "    {\"id\":" << m.id
          << ",\"first_name\":"             << JStr(m.firstName)
          << ",\"last_name\":"              << JStr(m.lastName)
          << ",\"address\":"               << JStr(m.address)
          << ",\"cell_phone\":"            << JStr(m.cellPhone)
          << ",\"home_phone\":"            << JStr(m.homePhone)
          << ",\"email\":"                 << JStr(m.email)
          << ",\"alternate_email\":"       << JStr(m.alternateEmail)
          << ",\"emergency_contact_name\":" << JStr(m.emergencyContactName)
          << ",\"emergency_contact_phone\":" << JStr(m.emergencyContactPhone)
          << ",\"ham_callsign\":"          << JStr(m.hamCallsign)
          << ",\"mission_eligible\":"      << (m.missionEligible ? 1 : 0)
          << ",\"member_status\":"         << JStr(m.memberStatus)
          << ",\"member_role\":"           << JStr(m.memberRole)
          << ",\"certifications\":{";
        bool fc = true;
        for (auto &[cn, dt] : m.certifications) {
            if (!fc) j << ",";
            j << JStr(cn) << ":" << JStr(dt);
            fc = false;
        }
        j << "}}";
        if (i + 1 < members.size()) j << ",";
        j << "\n";
    }

    j << "  ],\n  \"training_sessions\": [\n";
    auto sessions = GetAllSessions();
    for (size_t i = 0; i < sessions.size(); ++i) {
        auto &s = sessions[i];
        j << "    {\"id\":" << s.id
          << ",\"location\":"    << JStr(s.location)
          << ",\"session_date\":" << JStr(s.date)
          << ",\"session_type\":" << JStr(s.type)
          << ",\"description\":" << JStr(s.description)
          << "}";
        if (i + 1 < sessions.size()) j << ",";
        j << "\n";
    }

    j << "  ],\n  \"attendance\": [\n";
    sqlite3_stmt *att = nullptr;
    sqlite3_prepare_v2(db_, "SELECT session_id, member_id, attended FROM attendance",
                       -1, &att, nullptr);
    bool first = true;
    while (sqlite3_step(att) == SQLITE_ROW) {
        if (!first) j << ",\n";
        j << "    {\"session_id\":" << sqlite3_column_int(att, 0)
          << ",\"member_id\":"    << sqlite3_column_int(att, 1)
          << ",\"attended\":"     << sqlite3_column_int(att, 2)
          << "}";
        first = false;
    }
    sqlite3_finalize(att);

    j << "\n  ],\n  \"training_locations\": [";
    auto locs = GetLocations();
    for (size_t i = 0; i < locs.size(); ++i) {
        j << JStr(locs[i]);
        if (i + 1 < locs.size()) j << ",";
    }

    j << "],\n  \"certification_types\": [";
    auto certs = GetCertificationTypes();
    for (size_t i = 0; i < certs.size(); ++i) {
        j << JStr(certs[i]);
        if (i + 1 < certs.size()) j << ",";
    }

    j << "]\n}\n";
    return j.str();
}

// ── Minimal JSON parser (file-local) ─────────────────────────────────────────

namespace {

struct Parser {
    const char *p, *end;
    explicit Parser(const std::string &s)
        : p(s.c_str()), end(s.c_str() + s.size()) {}

    bool atEnd() const { return p >= end; }

    void ws()
    {
        while (p < end && (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n'))
            ++p;
    }
    bool ch(char c)
    {
        ws();
        if (p < end && *p == c) { ++p; return true; }
        return false;
    }
    bool peek(char c)
    {
        ws();
        return p < end && *p == c;
    }
    std::string str()
    {
        ws();
        if (p >= end || *p != '"') return {};
        ++p;
        std::string r;
        while (p < end && *p != '"') {
            if (*p == '\\') {
                ++p;
                if (p >= end) break;
                switch (*p) {
                    case '"':  r += '"';  break;
                    case '\\': r += '\\'; break;
                    case 'n':  r += '\n'; break;
                    case 't':  r += '\t'; break;
                    case 'r':  r += '\r'; break;
                    default:   r += *p;  break;
                }
            } else {
                r += *p;
            }
            ++p;
        }
        if (p < end) ++p;
        return r;
    }
    int integer()
    {
        ws();
        bool neg = p < end && *p == '-';
        if (neg) ++p;
        int v = 0;
        while (p < end && *p >= '0' && *p <= '9')
            v = v * 10 + (*p++ - '0');
        return neg ? -v : v;
    }
    std::string key() { std::string k = str(); ch(':'); return k; }
    void skipValue()
    {
        ws();
        if (atEnd()) return;
        if (*p == '"') { str(); return; }
        if (*p == '{') {
            ++p;
            if (ch('}')) return;
            do { str(); ch(':'); skipValue(); } while (ch(','));
            ch('}');
            return;
        }
        if (*p == '[') {
            ++p;
            if (ch(']')) return;
            do { skipValue(); } while (ch(','));
            ch(']');
            return;
        }
        // number, true, false, null
        while (p < end && *p != ',' && *p != '}' && *p != ']'
               && *p != ' ' && *p != '\t' && *p != '\r' && *p != '\n')
            ++p;
    }
};

} // anonymous namespace

std::tuple<bool, std::string> Database::ImportAllDataJson(const std::string &json)
{
    if (!db_) return {false, "Database not open"};

    Parser p(json);

    // Backup files are wrapped: { "backup_timestamp": "...", "data": { ... } }
    if (!p.ch('{')) return {false, "Invalid backup: expected '{'"};

    bool foundData = false;
    while (!p.peek('}') && !p.atEnd()) {
        std::string k = p.key();
        if (k == "data") { foundData = true; break; }
        p.skipValue();
        p.ch(',');
    }
    if (!foundData) return {false, "Backup file is missing the 'data' section"};
    if (!p.ch('{')) return {false, "Invalid backup: 'data' is not an object"};

    // ── Collect all records before touching the DB ────────────────────────────

    struct MemberRec { int oldId = -1; Member m; };
    struct SessionRec { int oldId = -1; Session s; };
    struct AttRec { int oldSessionId = 0, oldMemberId = 0, attended = 0; };

    std::vector<MemberRec>   memberRecs;
    std::vector<SessionRec>  sessionRecs;
    std::vector<AttRec>      attRecs;
    std::vector<std::string> locations;
    std::vector<std::string> certTypes;

    while (!p.peek('}') && !p.atEnd()) {
        std::string section = p.key();

        if (section == "members") {
            if (!p.ch('[')) return {false, "Expected array for 'members'"};
            while (!p.peek(']') && !p.atEnd()) {
                if (!p.ch('{')) break;
                MemberRec rec;
                rec.m.memberStatus = "Member";
                rec.m.memberRole   = "None";
                while (!p.peek('}') && !p.atEnd()) {
                    std::string k2 = p.key();
                    if      (k2 == "id")                      rec.oldId = p.integer();
                    else if (k2 == "first_name")              rec.m.firstName = p.str();
                    else if (k2 == "last_name")               rec.m.lastName = p.str();
                    else if (k2 == "address")                 rec.m.address = p.str();
                    else if (k2 == "cell_phone")              rec.m.cellPhone = p.str();
                    else if (k2 == "home_phone")              rec.m.homePhone = p.str();
                    else if (k2 == "email")                   rec.m.email = p.str();
                    else if (k2 == "alternate_email")         rec.m.alternateEmail = p.str();
                    else if (k2 == "emergency_contact_name")  rec.m.emergencyContactName = p.str();
                    else if (k2 == "emergency_contact_phone") rec.m.emergencyContactPhone = p.str();
                    else if (k2 == "ham_callsign")            rec.m.hamCallsign = p.str();
                    else if (k2 == "mission_eligible")        rec.m.missionEligible = p.integer() != 0;
                    else if (k2 == "member_status")           rec.m.memberStatus = p.str();
                    else if (k2 == "member_role")             rec.m.memberRole = p.str();
                    else if (k2 == "certifications") {
                        if (p.ch('{')) {
                            while (!p.peek('}') && !p.atEnd()) {
                                std::string cn = p.str(); p.ch(':');
                                std::string cd = p.str();
                                if (!cn.empty()) rec.m.certifications[cn] = cd;
                                p.ch(',');
                            }
                            p.ch('}');
                        } else { p.skipValue(); }
                    } else { p.skipValue(); }
                    p.ch(',');
                }
                p.ch('}');
                if (!rec.m.firstName.empty() && !rec.m.lastName.empty())
                    memberRecs.push_back(std::move(rec));
                p.ch(',');
            }
            p.ch(']');

        } else if (section == "training_sessions") {
            if (!p.ch('[')) return {false, "Expected array for 'training_sessions'"};
            while (!p.peek(']') && !p.atEnd()) {
                if (!p.ch('{')) break;
                SessionRec rec;
                rec.s.type = "Weekend Training";
                while (!p.peek('}') && !p.atEnd()) {
                    std::string k2 = p.key();
                    if      (k2 == "id")           rec.oldId = p.integer();
                    else if (k2 == "location")     rec.s.location = p.str();
                    else if (k2 == "session_date") rec.s.date = p.str();
                    else if (k2 == "session_type") rec.s.type = p.str();
                    else if (k2 == "description")  rec.s.description = p.str();
                    else                           p.skipValue();
                    p.ch(',');
                }
                p.ch('}');
                if (!rec.s.location.empty() && !rec.s.date.empty())
                    sessionRecs.push_back(std::move(rec));
                p.ch(',');
            }
            p.ch(']');

        } else if (section == "attendance") {
            if (!p.ch('[')) return {false, "Expected array for 'attendance'"};
            while (!p.peek(']') && !p.atEnd()) {
                if (!p.ch('{')) break;
                AttRec rec{};
                while (!p.peek('}') && !p.atEnd()) {
                    std::string k2 = p.key();
                    if      (k2 == "session_id") rec.oldSessionId = p.integer();
                    else if (k2 == "member_id")  rec.oldMemberId  = p.integer();
                    else if (k2 == "attended")   rec.attended     = p.integer();
                    else                         p.skipValue();
                    p.ch(',');
                }
                p.ch('}');
                attRecs.push_back(rec);
                p.ch(',');
            }
            p.ch(']');

        } else if (section == "training_locations") {
            if (!p.ch('[')) return {false, "Expected array for 'training_locations'"};
            while (!p.peek(']') && !p.atEnd()) {
                std::string loc = p.str();
                if (!loc.empty()) locations.push_back(loc);
                p.ch(',');
            }
            p.ch(']');

        } else if (section == "certification_types") {
            if (!p.ch('[')) return {false, "Expected array for 'certification_types'"};
            while (!p.peek(']') && !p.atEnd()) {
                std::string cert = p.str();
                if (!cert.empty()) certTypes.push_back(cert);
                p.ch(',');
            }
            p.ch(']');

        } else {
            p.skipValue();
        }
        p.ch(',');
    }

    // ── Write to database in a transaction ────────────────────────────────────

    Exec("BEGIN TRANSACTION");

    Exec("DELETE FROM attendance");
    Exec("DELETE FROM certifications");
    Exec("DELETE FROM members");
    Exec("DELETE FROM training_sessions");
    Exec("DELETE FROM training_locations");
    Exec("DELETE FROM certification_types");

    std::map<int, int> memberIdMap;
    std::map<int, int> sessionIdMap;

    // Certification types
    {
        sqlite3_stmt *s = nullptr;
        sqlite3_prepare_v2(db_,
            "INSERT INTO certification_types (certification_name, sort_order) VALUES (?,?)",
            -1, &s, nullptr);
        for (int i = 0; i < static_cast<int>(certTypes.size()); ++i) {
            sqlite3_bind_text(s, 1, certTypes[i].c_str(), -1, SQLITE_TRANSIENT);
            sqlite3_bind_int (s, 2, i);
            sqlite3_step(s); sqlite3_reset(s);
        }
        sqlite3_finalize(s);
    }

    // Training locations
    {
        sqlite3_stmt *s = nullptr;
        sqlite3_prepare_v2(db_,
            "INSERT OR IGNORE INTO training_locations (location_name) VALUES (?)",
            -1, &s, nullptr);
        for (auto &loc : locations) {
            sqlite3_bind_text(s, 1, loc.c_str(), -1, SQLITE_TRANSIENT);
            sqlite3_step(s); sqlite3_reset(s);
        }
        sqlite3_finalize(s);
    }

    // Members
    {
        sqlite3_stmt *ins = nullptr;
        sqlite3_prepare_v2(db_, R"(
            INSERT INTO members (
                first_name, last_name, address, cell_phone, home_phone,
                email, alternate_email, emergency_contact_name,
                emergency_contact_phone, ham_callsign, mission_eligible,
                member_status, member_role
            ) VALUES (?,?,?,?,?,?,?,?,?,?,?,?,?)
        )", -1, &ins, nullptr);
        sqlite3_stmt *cert = nullptr;
        sqlite3_prepare_v2(db_, R"(
            INSERT INTO certifications (member_id, certification_name, date_completed)
            VALUES (?,?,?)
        )", -1, &cert, nullptr);

        for (auto &rec : memberRecs) {
            const Member &m = rec.m;
            sqlite3_bind_text(ins,  1, m.firstName.c_str(),             -1, SQLITE_TRANSIENT);
            sqlite3_bind_text(ins,  2, m.lastName.c_str(),              -1, SQLITE_TRANSIENT);
            sqlite3_bind_text(ins,  3, m.address.c_str(),               -1, SQLITE_TRANSIENT);
            sqlite3_bind_text(ins,  4, m.cellPhone.c_str(),             -1, SQLITE_TRANSIENT);
            sqlite3_bind_text(ins,  5, m.homePhone.c_str(),             -1, SQLITE_TRANSIENT);
            sqlite3_bind_text(ins,  6, m.email.c_str(),                 -1, SQLITE_TRANSIENT);
            sqlite3_bind_text(ins,  7, m.alternateEmail.c_str(),        -1, SQLITE_TRANSIENT);
            sqlite3_bind_text(ins,  8, m.emergencyContactName.c_str(),  -1, SQLITE_TRANSIENT);
            sqlite3_bind_text(ins,  9, m.emergencyContactPhone.c_str(), -1, SQLITE_TRANSIENT);
            sqlite3_bind_text(ins, 10, m.hamCallsign.c_str(),           -1, SQLITE_TRANSIENT);
            sqlite3_bind_int (ins, 11, m.missionEligible ? 1 : 0);
            sqlite3_bind_text(ins, 12, m.memberStatus.c_str(),          -1, SQLITE_TRANSIENT);
            sqlite3_bind_text(ins, 13, m.memberRole.c_str(),            -1, SQLITE_TRANSIENT);
            if (sqlite3_step(ins) == SQLITE_DONE) {
                int newId = static_cast<int>(sqlite3_last_insert_rowid(db_));
                if (rec.oldId > 0) memberIdMap[rec.oldId] = newId;
                for (auto &[cn, cd] : m.certifications) {
                    sqlite3_bind_int (cert, 1, newId);
                    sqlite3_bind_text(cert, 2, cn.c_str(), -1, SQLITE_TRANSIENT);
                    sqlite3_bind_text(cert, 3, cd.c_str(), -1, SQLITE_TRANSIENT);
                    sqlite3_step(cert); sqlite3_reset(cert);
                }
            }
            sqlite3_reset(ins);
        }
        sqlite3_finalize(cert);
        sqlite3_finalize(ins);
    }

    // Training sessions
    {
        sqlite3_stmt *s = nullptr;
        sqlite3_prepare_v2(db_, R"(
            INSERT INTO training_sessions (location, session_date, session_type, description)
            VALUES (?,?,?,?)
        )", -1, &s, nullptr);
        for (auto &rec : sessionRecs) {
            sqlite3_bind_text(s, 1, rec.s.location.c_str(),    -1, SQLITE_TRANSIENT);
            sqlite3_bind_text(s, 2, rec.s.date.c_str(),        -1, SQLITE_TRANSIENT);
            sqlite3_bind_text(s, 3, rec.s.type.c_str(),        -1, SQLITE_TRANSIENT);
            sqlite3_bind_text(s, 4, rec.s.description.c_str(), -1, SQLITE_TRANSIENT);
            if (sqlite3_step(s) == SQLITE_DONE) {
                int newId = static_cast<int>(sqlite3_last_insert_rowid(db_));
                if (rec.oldId > 0) sessionIdMap[rec.oldId] = newId;
            }
            sqlite3_reset(s);
        }
        sqlite3_finalize(s);
    }

    // Attendance (apply remapped IDs)
    {
        sqlite3_stmt *s = nullptr;
        sqlite3_prepare_v2(db_, R"(
            INSERT INTO attendance (session_id, member_id, attended)
            VALUES (?,?,?)
        )", -1, &s, nullptr);
        for (auto &rec : attRecs) {
            auto sit = sessionIdMap.find(rec.oldSessionId);
            auto mit = memberIdMap.find(rec.oldMemberId);
            if (sit == sessionIdMap.end() || mit == memberIdMap.end()) continue;
            sqlite3_bind_int(s, 1, sit->second);
            sqlite3_bind_int(s, 2, mit->second);
            sqlite3_bind_int(s, 3, rec.attended);
            sqlite3_step(s); sqlite3_reset(s);
        }
        sqlite3_finalize(s);
    }

    Exec("COMMIT");

    return {true,
        "Restored " + std::to_string(memberRecs.size()) + " members and " +
        std::to_string(sessionRecs.size()) + " sessions"};
}
