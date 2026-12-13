#pragma once

/*
 * AppConfig — reads and writes ~/.attendance.json.
 *
 * Mirrors Python config.py ConfigManager.
 *
 * Fields
 * ------
 *   primary_storage_folder       Path to the SQLite DB folder
 *   secondary_backup_folder      Path for JSON backups
 *   excel_participation_folder   Path for generated .xlsx files
 *   window_geometry              "WxH+X+Y" string restored on startup
 *   last_tab                     0=Setup, 1=Demographics, 2=Sessions
 *   last_backup_cleanup_date     ISO date of last backup pruning run
 *   last_email_month             "YYYY-MM" of last email send
 *   smtp_server                  SMTP hostname
 *   smtp_port                    SMTP port (default 587)
 *   smtp_username                SMTP login username
 *   sender_email                 From: address
 *   sender_password_encrypted    DPAPI-encrypted password (hex)
 *   smtp_encryption              "TLS", "SSL", or "None"
 *   pdf_months_to_review         Months included in emailed PDF
 */

#include <string>

class AppConfig
{
public:
    static AppConfig &Get();

    bool Load();
    bool Save() const;

    // ── Fields ────────────────────────────────────────────────────────────────
    std::string primaryStorageFolder;
    std::string secondaryBackupFolder;
    std::string excelParticipationFolder;
    std::string windowGeometry;
    int         lastTab                  = 0;
    std::string lastBackupCleanupDate;
    std::string lastEmailMonth;

    // SMTP / email
    std::string smtpServer              = "smtp.gmail.com";
    int         smtpPort                = 587;
    std::string smtpUsername;
    std::string senderEmail;
    std::string senderPasswordEncrypted; // stored as hex-encoded DPAPI blob
    std::string smtpEncryption          = "TLS"; // "TLS", "SSL", "None"
    int         pdfMonthsToReview       = 1;

    // Convenience: decrypt/encrypt the SMTP password via PasswordManager
    std::string GetSenderPassword() const;
    void        SetSenderPassword(const std::string &plaintext);

private:
    AppConfig()  = default;
    ~AppConfig() = default;
    AppConfig(const AppConfig &) = delete;
    AppConfig &operator=(const AppConfig &) = delete;

    static std::string JsonPath();
};
