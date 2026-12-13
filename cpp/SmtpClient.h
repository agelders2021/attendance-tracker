#pragma once

/*
 * SmtpClient — raw Winsock2 SMTP sender.
 *
 * Supports TLS (STARTTLS on port 587), SSL (implicit TLS on port 465),
 * and plain (no encryption, port 25).
 *
 * Mirrors the Python smtplib usage in attendance.py.
 */

#include <string>
#include <vector>

struct EmailAttachment {
    std::string filename;     // name shown in email
    std::string contentType;  // e.g. "application/pdf"
    std::vector<char> data;   // raw file bytes
};

class SmtpClient
{
public:
    SmtpClient() = default;
    ~SmtpClient();

    // Configure before calling Send().
    void SetServer    (const std::string &host, int port) { host_ = host; port_ = port; }
    void SetCredentials(const std::string &user, const std::string &pass)
        { user_ = user; pass_ = pass; }
    void SetEncryption(const std::string &enc) { encryption_ = enc; } // "TLS","SSL","None"

    // Send a plain-text + optional attachments email.
    // Returns empty string on success, error message on failure.
    std::string Send(const std::string &from,
                     const std::vector<std::string> &to,
                     const std::string &subject,
                     const std::string &body,
                     const std::vector<EmailAttachment> &attachments = {});

private:
    std::string host_;
    int         port_       = 587;
    std::string user_;
    std::string pass_;
    std::string encryption_ = "TLS";

    // Socket handle (SOCKET = uintptr_t on Windows)
    uintptr_t sock_         = ~uintptr_t(0); // INVALID_SOCKET
    void      *sslCtx_      = nullptr;        // reserved for future SChannel impl
    bool       wsaInited_   = false;

    std::string Connect();
    std::string Handshake();
    std::string Auth();
    void        Disconnect();

    // Low-level send/receive
    std::string SendLine(const std::string &line);
    std::string RecvLine(std::string &out);
    std::string Expect(int code);

    // MIME helpers
    static std::string Base64Encode(const std::vector<char> &data);
    static std::string Base64Encode(const std::string &s);
    static std::string MimeBoundary();
    static std::string BuildMessage(const std::string &from,
                                    const std::vector<std::string> &to,
                                    const std::string &subject,
                                    const std::string &body,
                                    const std::vector<EmailAttachment> &attachments,
                                    const std::string &boundary);
};
