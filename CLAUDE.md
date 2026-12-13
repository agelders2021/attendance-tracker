# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Project Overview

Attendance Tracker is a desktop application for managing training attendance in search and rescue organizations. It is written in Python 3 with a Tkinter GUI and SQLite backend.

## Commands

**Run the application:**
```bash
python attendance.py
```

**Build a Windows executable:**
```bash
build.bat
# Equivalent to: pyinstaller --onefile --windowed --exclude-module matplotlib --exclude-module numpy --exclude-module scipy --exclude-module PyQt5 --hidden-import babel.numbers attendance.py
```

**Run database migration** (updates legacy session type terminology):
```bash
python migrate_session_types.py <path_to_database>
```

## Architecture

The app uses a single-instance pattern with no automated tests. All code is in the top-level directory.

### Module Responsibilities

| File | Purpose |
|------|---------|
| `attendance.py` | Main entry point; `TrainingTrackerApp` class owns the entire UI (~4,900 lines) |
| `database.py` | `DatabaseManager` — all SQLite CRUD operations and schema migrations |
| `config.py` | `ConfigManager` — reads/writes `~/.attendance.json`; backup/restore logic |
| `ui_support.py` | Validation, treeview helpers, member/session type definitions, sorting utilities |
| `sv.py` | `AppVariables` — single global instance holding all Tkinter `StringVar`/`IntVar`/`BooleanVar` |
| `password_manager.py` | Fernet encryption for SMTP passwords using machine-specific keys |
| `splash_screen.py` | Startup splash screen shown while app initializes |
| `migrate_session_types.py` | Standalone migration utility (not imported by main app) |

### Database Schema

Four core tables in `training_tracker.db` (path configured by user):
- `members` — personal info, status, role, certifications, mission eligibility
- `training_sessions` — date, location, type (Weekend Training / Weeknight Training / Mission / Team Meeting / Other)
- `attendance` — join table linking members to sessions
- `training_locations` — available locations
- `certification_types` — loaded from `certifications.json`
- `users` — dropdown user records

### Configuration

Config lives in `~/.attendance.json` (user's home directory). Key settings:
- Storage folder paths (database, secondary backup, Excel output)
- Email/SMTP settings with Fernet-encrypted password
- Window geometry (restored on startup)

### Key Data Flows

**Startup:** Splash screen → load `~/.attendance.json` → connect database → restore window geometry → populate member/session lists.

**Exit:** If data was modified (`_modified_years` set), generate Excel participation sheets and create a timestamped JSON backup. Backups older than 6 months are pruned once per month.

**Excel output:** One `Participation-{year}.xlsx` file per year, monthly sheets, color-coded by session type, protected (read-only in Excel).

**Email:** SMTP send of monthly attendance PDF; recipient selection is configurable.

### UI Structure

Three-tab Tkinter interface inside a scrollable canvas:
1. **Setup** — paths, SMTP config, training locations, certifications
2. **Demographics** — member list + detail form + certification dates treeview
3. **Training Sessions** — session creation, attendance treeview, report/email actions

### Important Patterns

- **`AppVariables` (`sv.py`)** is instantiated once globally; all form fields bind to its vars. Clear form state by calling its clear methods.
- **Member sort order**: status (Member → Candidate → Guest) then name (last-first or first-first, configurable).
- **Session type auto-suggestion**: Saturday/Sunday → Weekend Training; weekdays → Weeknight Training.
- **`_modified_years`** is a set on `TrainingTrackerApp` tracking which years had attendance changes; Excel regeneration only runs for those years on exit.
- **tkcalendar** is optional — the app falls back to a manual date entry if the package is unavailable.
- **Certifications** are driven by `certifications.json` (bundled with the app); editable from the Setup tab and stored in the database.
