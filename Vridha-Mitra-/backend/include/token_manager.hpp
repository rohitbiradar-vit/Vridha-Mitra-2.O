#ifndef VRIDHAMITRA_TOKEN_MANAGER_HPP
#define VRIDHAMITRA_TOKEN_MANAGER_HPP

#include <string>
#include <vector>

#include "file_manager.hpp"

namespace vridhamitra {

/**
 * @brief Generates, validates, hashes, and encrypts cryptographically secure
 * emergency access tokens using the OS CSPRNG (CryptGenRandom / /dev/urandom).
 * Never uses predictable sequences, timestamps, or rand().
 */
class TokenManager {
public:
    explicit TokenManager(const std::string& encryptionKey);

    bool generateUniqueToken(const std::vector<EmergencyTokenRecord>& existingTokens,
                             std::string& outRawToken,
                             std::string& outTokenHash,
                             std::string& outTokenCipher,
                             std::string& error) const;

    bool decryptToken(const std::string& tokenCipher, std::string& outRawToken) const;

    static std::string hashToken(const std::string& rawToken);
    static bool isValidTokenFormat(const std::string& token);

private:
    std::string encryption_key_;
};

} // namespace vridhamitra

#endif // VRIDHAMITRA_TOKEN_MANAGER_HPP
