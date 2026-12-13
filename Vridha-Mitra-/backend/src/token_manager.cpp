#include "token_manager.hpp"

#include <cctype>

#include "crypto.hpp"

namespace vridhamitra {

TokenManager::TokenManager(const std::string& encryptionKey)
    : encryption_key_(encryptionKey.empty() ? crypto::generateSecureToken(32) : encryptionKey) {}

std::string TokenManager::hashToken(const std::string& rawToken) {
    return crypto::sha256Hex(rawToken);
}

bool TokenManager::isValidTokenFormat(const std::string& token) {
    if (token.size() < 16 || token.size() > 128) return false;
    for (size_t i = 0; i < token.size(); ++i) {
        unsigned char c = static_cast<unsigned char>(token[i]);
        bool ok = std::isalnum(c) || c == '-' || c == '_';
        if (!ok) return false;
    }
    return true;
}

bool TokenManager::generateUniqueToken(const std::vector<EmergencyTokenRecord>& existingTokens,
                                       std::string& outRawToken,
                                       std::string& outTokenHash,
                                       std::string& outTokenCipher,
                                       std::string& error) const {
    for (int attempt = 0; attempt < 8; ++attempt) {
        std::string candidate = crypto::generateSecureToken(24); // 192-bit OS CSPRNG -> 32 URL-safe chars
        if (!isValidTokenFormat(candidate)) {
            continue;
        }
        std::string candHash = hashToken(candidate);
        bool collision = false;
        for (size_t i = 0; i < existingTokens.size(); ++i) {
            if (existingTokens[i].token_hash == candHash) {
                collision = true;
                break;
            }
        }
        if (!collision) {
            outRawToken = candidate;
            outTokenHash = candHash;
            outTokenCipher = crypto::encryptSecret(candidate, encryption_key_);
            return true;
        }
    }
    error = "Failed to generate a unique cryptographic emergency token.";
    return false;
}

bool TokenManager::decryptToken(const std::string& tokenCipher, std::string& outRawToken) const {
    if (tokenCipher.empty()) return false;
    return crypto::decryptSecret(tokenCipher, encryption_key_, outRawToken);
}

} // namespace vridhamitra
