#pragma once

/*
 * PasswordManager — machine-specific SMTP password encryption.
 *
 * Uses Windows DPAPI (CryptProtectData / CryptUnprotectData) so the
 * encrypted blob is only decryptable on the same Windows user account.
 * The blob is stored as a hex string in ~/.attendance.json.
 *
 * Mirrors Python password_manager.py (which used Fernet + SHA256 of
 * username@hostname).  The two implementations are NOT cross-compatible
 * (different algorithms), so existing Python-encrypted passwords must be
 * re-entered once after switching to the C++ build.
 */

#include <string>

namespace PasswordManager
{
    // Encrypt plaintext with DPAPI; returns hex string or "" on failure.
    std::string Encrypt(const std::string &plaintext);

    // Decrypt hex blob produced by Encrypt(); returns plaintext or "" on failure.
    std::string Decrypt(const std::string &hexBlob);
}
