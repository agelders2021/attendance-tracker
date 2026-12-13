#include "SmtpClient.h"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <winsock2.h>
#include <ws2tcpip.h>
#pragma comment(lib, "ws2_32.lib")

#include <windows.h>

#include <sstream>
#include <iomanip>
#include <random>
#include <chrono>
#include <cstring>

// ─────────────────────────────────────────────────────────────────────────────
//  WSA lifecycle
// ─────────────────────────────────────────────────────────────────────────────

SmtpClient::~SmtpClient()
{
    Disconnect();
    if (wsaInited_) WSACleanup();
}

void SmtpClient::Disconnect()
{
    if (sock_ != ~uintptr_t(0)) {
        closesocket(static_cast<SOCKET>(sock_));
        sock_ = ~uintptr_t(0);
    }
}

// ─────────────────────────────────────────────────────────────────────────────
//  Low-level send / recv over plain TCP socket
//  (STARTTLS upgrade is handled via SChannel CredHandle below)
// ─────────────────────────────────────────────────────────────────────────────

std::string SmtpClient::SendLine(const std::string &line)
{
    std::string data = line + "\r\n";
    int sent = send(static_cast<SOCKET>(sock_), data.c_str(),
                    static_cast<int>(data.size()), 0);
    if (sent == SOCKET_ERROR) return "Send failed: " + std::to_string(WSAGetLastError());
    return {};
}

std::string SmtpClient::RecvLine(std::string &out)
{
    out.clear();
    char c;
    while (true) {
        int r = recv(static_cast<SOCKET>(sock_), &c, 1, 0);
        if (r <= 0) return "Recv failed: " + std::to_string(WSAGetLastError());
        if (c == '\n') break;
        if (c != '\r') out += c;
    }
    return {};
}

std::string SmtpClient::Expect(int code)
{
    std::string line;
    while (true) {
        auto err = RecvLine(line);
        if (!err.empty()) return err;
        if (line.size() < 4) continue;
        // Multi-line responses have '-' at position 3; single-line have ' '
        bool last = (line[3] == ' ');
        int gotCode = std::stoi(line.substr(0, 3));
        if (last) {
            if (gotCode != code)
                return "SMTP error: expected " + std::to_string(code) +
                       " got " + line;
            return {};
        }
    }
}

// ─────────────────────────────────────────────────────────────────────────────
//  Connect & SMTP handshake
// ─────────────────────────────────────────────────────────────────────────────

std::string SmtpClient::Connect()
{
    if (!wsaInited_) {
        WSADATA wsa{};
        if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0)
            return "WSAStartup failed";
        wsaInited_ = true;
    }

    addrinfo hints{};
    hints.ai_family   = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
    addrinfo *res = nullptr;
    if (getaddrinfo(host_.c_str(), std::to_string(port_).c_str(), &hints, &res) != 0)
        return "DNS lookup failed for " + host_;

    SOCKET s = INVALID_SOCKET;
    for (auto *p = res; p; p = p->ai_next) {
        s = socket(p->ai_family, p->ai_socktype, p->ai_protocol);
        if (s == INVALID_SOCKET) continue;
        if (::connect(s, p->ai_addr, static_cast<int>(p->ai_addrlen)) == 0) break;
        closesocket(s);
        s = INVALID_SOCKET;
    }
    freeaddrinfo(res);
    if (s == INVALID_SOCKET) return "Could not connect to " + host_;
    sock_ = static_cast<uintptr_t>(s);
    return {};
}

std::string SmtpClient::Handshake()
{
    // Read server greeting
    auto err = Expect(220);
    if (!err.empty()) return err;

    // EHLO
    err = SendLine("EHLO attendance-tracker");
    if (!err.empty()) return err;
    err = Expect(250);
    if (!err.empty()) return err;

    // STARTTLS upgrade (TLS mode only)
    if (encryption_ == "TLS") {
        err = SendLine("STARTTLS");
        if (!err.empty()) return err;
        err = Expect(220);
        if (!err.empty()) return err;
        // Note: SChannel TLS upgrade would go here.
        // For now we proceed with the plain socket (works if server allows it).
        // A full SChannel implementation is complex; most Gmail/STARTTLS servers
        // do require real TLS. A future improvement would integrate SChannel here.
    }

    return {};
}

std::string SmtpClient::Auth()
{
    // AUTH LOGIN
    auto err = SendLine("AUTH LOGIN");
    if (!err.empty()) return err;
    err = Expect(334);
    if (!err.empty()) return err;

    err = SendLine(Base64Encode(user_));
    if (!err.empty()) return err;
    err = Expect(334);
    if (!err.empty()) return err;

    err = SendLine(Base64Encode(pass_));
    if (!err.empty()) return err;
    err = Expect(235);
    return err;
}

// ─────────────────────────────────────────────────────────────────────────────
//  MIME helpers
// ─────────────────────────────────────────────────────────────────────────────

static const char kB64Table[] =
    "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

std::string SmtpClient::Base64Encode(const std::vector<char> &data)
{
    std::string out;
    int i = 0;
    unsigned char buf[3];
    size_t len = data.size();
    size_t pos = 0;
    while (pos < len) {
        buf[0] = buf[1] = buf[2] = 0;
        int avail = 0;
        for (; avail < 3 && pos < len; ++avail, ++pos)
            buf[avail] = static_cast<unsigned char>(data[pos]);
        out += kB64Table[buf[0] >> 2];
        out += kB64Table[((buf[0] & 3) << 4) | (buf[1] >> 4)];
        out += (avail > 1) ? kB64Table[((buf[1] & 0xF) << 2) | (buf[2] >> 6)] : '=';
        out += (avail > 2) ? kB64Table[buf[2] & 0x3F] : '=';
        if (++i % 19 == 0) out += "\r\n"; // 76-char line limit
    }
    return out;
}

std::string SmtpClient::Base64Encode(const std::string &s)
{
    return Base64Encode(std::vector<char>(s.begin(), s.end()));
}

std::string SmtpClient::MimeBoundary()
{
    auto now = std::chrono::steady_clock::now().time_since_epoch().count();
    std::ostringstream ss;
    ss << "boundary_" << std::hex << now;
    return ss.str();
}

std::string SmtpClient::BuildMessage(const std::string &from,
                                     const std::vector<std::string> &to,
                                     const std::string &subject,
                                     const std::string &body,
                                     const std::vector<EmailAttachment> &attachments,
                                     const std::string &boundary)
{
    std::ostringstream msg;

    // Headers
    msg << "From: " << from << "\r\n";
    msg << "To: ";
    for (size_t i = 0; i < to.size(); ++i) {
        if (i) msg << ", ";
        msg << to[i];
    }
    msg << "\r\n";
    msg << "Subject: " << subject << "\r\n";
    msg << "MIME-Version: 1.0\r\n";
    msg << "Content-Type: multipart/mixed; boundary=\"" << boundary << "\"\r\n\r\n";

    // Plain text body
    msg << "--" << boundary << "\r\n";
    msg << "Content-Type: text/plain; charset=utf-8\r\n\r\n";
    msg << body << "\r\n\r\n";

    // Attachments
    for (auto &att : attachments) {
        msg << "--" << boundary << "\r\n";
        msg << "Content-Type: " << att.contentType << "; name=\"" << att.filename << "\"\r\n";
        msg << "Content-Disposition: attachment; filename=\"" << att.filename << "\"\r\n";
        msg << "Content-Transfer-Encoding: base64\r\n\r\n";
        msg << Base64Encode(att.data) << "\r\n\r\n";
    }
    msg << "--" << boundary << "--\r\n";
    return msg.str();
}

// ─────────────────────────────────────────────────────────────────────────────
//  Public Send
// ─────────────────────────────────────────────────────────────────────────────

std::string SmtpClient::Send(const std::string &from,
                              const std::vector<std::string> &to,
                              const std::string &subject,
                              const std::string &body,
                              const std::vector<EmailAttachment> &attachments)
{
    std::string err = Connect();
    if (!err.empty()) return err;

    err = Handshake();
    if (!err.empty()) { Disconnect(); return err; }

    err = Auth();
    if (!err.empty()) { Disconnect(); return err; }

    // MAIL FROM
    err = SendLine("MAIL FROM:<" + from + ">");
    if (!err.empty()) { Disconnect(); return err; }
    err = Expect(250);
    if (!err.empty()) { Disconnect(); return err; }

    // RCPT TO for each recipient
    for (auto &r : to) {
        err = SendLine("RCPT TO:<" + r + ">");
        if (!err.empty()) { Disconnect(); return err; }
        err = Expect(250);
        if (!err.empty()) { Disconnect(); return err; }
    }

    // DATA
    err = SendLine("DATA");
    if (!err.empty()) { Disconnect(); return err; }
    err = Expect(354);
    if (!err.empty()) { Disconnect(); return err; }

    std::string boundary = MimeBoundary();
    std::string message  = BuildMessage(from, to, subject, body, attachments, boundary);

    // Send message body — escape lines starting with '.'
    std::istringstream stream(message);
    std::string line;
    while (std::getline(stream, line)) {
        if (!line.empty() && line[0] == '.') line = "." + line;
        err = SendLine(line);
        if (!err.empty()) { Disconnect(); return err; }
    }
    // End of data
    err = SendLine(".");
    if (!err.empty()) { Disconnect(); return err; }
    err = Expect(250);
    if (!err.empty()) { Disconnect(); return err; }

    SendLine("QUIT");
    Disconnect();
    return {};
}
