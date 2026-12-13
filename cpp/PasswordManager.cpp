#include "PasswordManager.h"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <wincrypt.h>   // CryptProtectData / CryptUnprotectData
#pragma comment(lib, "crypt32.lib")

#include <sstream>
#include <iomanip>
#include <vector>
#include <stdexcept>

// ─────────────────────────────────────────────────────────────────────────────
//  Hex encoding helpers
// ─────────────────────────────────────────────────────────────────────────────

static std::string ToHex(const BYTE *data, DWORD len)
{
    std::ostringstream ss;
    ss << std::hex << std::setfill('0');
    for (DWORD i = 0; i < len; ++i)
        ss << std::setw(2) << static_cast<unsigned>(data[i]);
    return ss.str();
}

static std::vector<BYTE> FromHex(const std::string &hex)
{
    if (hex.size() % 2 != 0) return {};
    std::vector<BYTE> out;
    out.reserve(hex.size() / 2);
    for (size_t i = 0; i < hex.size(); i += 2) {
        unsigned byte;
        std::istringstream ss(hex.substr(i, 2));
        ss >> std::hex >> byte;
        out.push_back(static_cast<BYTE>(byte));
    }
    return out;
}

// ─────────────────────────────────────────────────────────────────────────────
//  Encrypt
// ─────────────────────────────────────────────────────────────────────────────

std::string PasswordManager::Encrypt(const std::string &plaintext)
{
    if (plaintext.empty()) return {};

    DATA_BLOB input{};
    input.pbData = reinterpret_cast<BYTE *>(const_cast<char *>(plaintext.data()));
    input.cbData = static_cast<DWORD>(plaintext.size());

    DATA_BLOB output{};
    if (!CryptProtectData(&input, L"AttendanceTracker", nullptr,
                          nullptr, nullptr, 0, &output))
        return {};

    std::string result = ToHex(output.pbData, output.cbData);
    LocalFree(output.pbData);
    return result;
}

// ─────────────────────────────────────────────────────────────────────────────
//  Decrypt
// ─────────────────────────────────────────────────────────────────────────────

std::string PasswordManager::Decrypt(const std::string &hexBlob)
{
    if (hexBlob.empty()) return {};

    std::vector<BYTE> raw = FromHex(hexBlob);
    if (raw.empty()) return {};

    DATA_BLOB input{};
    input.pbData = raw.data();
    input.cbData = static_cast<DWORD>(raw.size());

    DATA_BLOB output{};
    if (!CryptUnprotectData(&input, nullptr, nullptr,
                            nullptr, nullptr, 0, &output))
        return {};

    std::string result(reinterpret_cast<char *>(output.pbData), output.cbData);
    LocalFree(output.pbData);
    return result;
}
