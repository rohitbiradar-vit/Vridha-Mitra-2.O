#ifndef VRIDHAMITRA_AUTH_MANAGER_HPP
#define VRIDHAMITRA_AUTH_MANAGER_HPP

#include <string>
#include <unordered_map>

#include "admin.hpp"
#include "crypto.hpp"
#include "file_manager.hpp"
#include "platform_sync.hpp"

namespace vridhamitra {

struct AdminRegistrationInput {
    std::string username;
    std::string full_name;
    std::string email;
    std::string mobile;
    std::string password;
    std::string designation = "System Administrator";
};

/**
 * @brief Handles Admin authentication, PBKDF2-HMAC-SHA256 password hashing,
 * signed HMAC-SHA256 Bearer tokens, and active session lifecycle.
 */
class AuthenticationManager {
public:
    AuthenticationManager(FileManager& fileManager,
                          const std::string& sessionSecret,
                          long long tokenTtlSeconds = 86400);

    bool hasAnyAdmin(bool& outExists, std::string& error) const;
    bool registerAdmin(const AdminRegistrationInput& input,
                       Admin& outAdmin,
                       std::string& error,
                       int& outHttpStatus);

    bool login(const std::string& identifier,
               const std::string& password,
               Admin& outAdmin,
               std::string& outAccessToken,
               std::string& outSessionId,
               std::string& error,
               int& outHttpStatus);

    bool authenticateToken(const std::string& bearerToken,
                           crypto::AccessTokenClaims& outClaims,
                           std::string& error,
                           std::string& outCode);

    void logoutSession(const std::string& sessionId);

    bool getAdminById(int adminId, bool& found, Admin& outAdmin, std::string& error) const;
    bool updateAdminProfile(int adminId,
                            const std::string& fullName,
                            const std::string& mobile,
                            const std::string& designation,
                            const std::string& newPassword,
                            Admin& outAdmin,
                            std::string& error,
                            int& outHttpStatus);

    const std::string& sessionSecret() const { return session_secret_; }
    long long tokenTtlSeconds() const { return token_ttl_seconds_; }

private:
    FileManager& file_manager_;
    std::string session_secret_;
    long long token_ttl_seconds_;
    mutable PlatformMutex session_mutex_;
    std::unordered_map<std::string, long long> active_sessions_; // session_id -> expires_at

    static std::string toLower(const std::string& s);
};

} // namespace vridhamitra

#endif // VRIDHAMITRA_AUTH_MANAGER_HPP
