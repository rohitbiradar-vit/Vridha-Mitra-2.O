#ifndef VRIDHAMITRA_CRYPTO_HPP
#define VRIDHAMITRA_CRYPTO_HPP

#include <cstdint>
#include <string>
#include <vector>

namespace vridhamitra {
namespace crypto {

// Cryptographically secure random bytes (CryptGenRandom on Windows, /dev/urandom on POSIX)
bool generateRandomBytes(uint8_t* out, size_t len);

// URL-safe base64 encoding/decoding (no padding)
std::string base64UrlEncode(const uint8_t* data, size_t len);
std::string base64UrlEncode(const std::string& data);
bool base64UrlDecode(const std::string& encoded, std::string& out);

std::string toHex(const uint8_t* data, size_t len);
bool fromHex(const std::string& hex, std::vector<uint8_t>& out);

bool constantTimeEqual(const std::string& a, const std::string& b);

// Token & UUID generators
std::string generateSecureToken(size_t numBytes = 32);
std::string generateUuidV4();

// SHA-256 & HMAC-SHA256
std::vector<uint8_t> sha256Raw(const uint8_t* data, size_t len);
std::string sha256Hex(const std::string& input);

std::vector<uint8_t> hmacSha256Raw(const std::string& key, const std::string& message);
std::string hmacSha256Hex(const std::string& key, const std::string& message);

// Password Hashing: PBKDF2-HMAC-SHA256 ($pbkdf2-sha256$<iterations>$<salt_hex>$<hash_hex>)
bool isPbkdf2Hash(const std::string& stored);
std::string hashPassword(const std::string& password, int iterations = 15000);
bool verifyPassword(const std::string& password, const std::string& storedHash);

// Short-lived Access Token (signed HMAC-SHA256 token)
struct AccessTokenClaims {
    int user_id = 0;
    std::string email;
    std::string role;
    std::string session_id;
    long long issued_at = 0;
    long long expires_at = 0;
};

std::string createAccessToken(const AccessTokenClaims& claims, const std::string& secret);
bool verifyAccessToken(const std::string& token,
                       const std::string& secret,
                       AccessTokenClaims& outClaims,
                       bool& expired);

// Authenticated stream encryption for authorized QR token retrieval
// (Database stores SHA-256 hash for lookups + encrypted blob so authorized users can view/print QR)
std::string encryptSecret(const std::string& plaintext, const std::string& key);
bool decryptSecret(const std::string& cipherBundle, const std::string& key, std::string& outPlaintext);

} // namespace crypto
} // namespace vridhamitra

#endif // VRIDHAMITRA_CRYPTO_HPP
