#include "auth_manager.hpp"

#include <cctype>
#include <ctime>
#include <vector>

namespace vridhamitra {

std::string AuthenticationManager::toLower(const std::string& s) {
    std::string out = s;
    for (size_t i = 0; i < out.size(); ++i) {
        out[i] = static_cast<char>(std::tolower(static_cast<unsigned char>(out[i])));
    }
    return out;
}

AuthenticationManager::AuthenticationManager(FileManager& fileManager,
                                             const std::string& sessionSecret,
                                             long long tokenTtlSeconds)
    : file_manager_(fileManager),
      session_secret_(sessionSecret.empty() ? crypto::generateSecureToken(32) : sessionSecret),
      token_ttl_seconds_(tokenTtlSeconds > 60 ? tokenTtlSeconds : 86400) {}

bool AuthenticationManager::hasAnyAdmin(bool& outExists, std::string& error) const {
    std::vector<Admin> admins;
    int invalidLines = 0;
    if (!file_manager_.loadAdmins(admins, invalidLines, error)) {
        outExists = false;
        return false;
    }
    outExists = !admins.empty();
    return true;
}

bool AuthenticationManager::registerAdmin(const AdminRegistrationInput& input,
                                          Admin& outAdmin,
                                          std::string& error,
                                          int& outHttpStatus) {
    outHttpStatus = 400;
    if (input.full_name.empty()) {
        error = "Full name is required.";
        return false;
    }
    if (input.email.empty() && input.username.empty()) {
        error = "Email or username is required.";
        return false;
    }
    if (input.password.size() < 6) {
        error = "Password must be at least 6 characters long.";
        return false;
    }

    std::vector<Admin> existing;
    int invalidLines = 0;
    std::string ioErr;
    if (!file_manager_.loadAdmins(existing, invalidLines, ioErr)) {
        outHttpStatus = 500;
        error = ioErr;
        return false;
    }

    std::string uname = input.username.empty() ? input.email : input.username;
    std::string unameLow = toLower(uname);
    std::string emailLow = toLower(input.email);

    int maxId = 0;
    for (size_t i = 0; i < existing.size(); ++i) {
        if (existing[i].getId() > maxId) maxId = existing[i].getId();
        if (toLower(existing[i].getUsername()) == unameLow) {
            outHttpStatus = 409;
            error = "Admin username already exists.";
            return false;
        }
        if (!emailLow.empty() && toLower(existing[i].getEmail()) == emailLow) {
            outHttpStatus = 409;
            error = "Admin email already exists.";
            return false;
        }
    }

    std::string now = FileManager::currentTimestamp();
    std::string passHash = crypto::hashPassword(input.password);

    Admin adm;
    adm.setId(maxId + 1);
    adm.setUsername(uname);
    adm.setFullName(input.full_name);
    adm.setEmail(input.email.empty() ? uname : input.email);
    adm.setMobile(input.mobile);
    adm.setPasswordHash(passHash);
    adm.setDesignation(input.designation.empty() ? "System Administrator" : input.designation);
    adm.setCreatedAt(now);
    adm.setLastLoginAt("");

    if (!file_manager_.appendAdmin(adm, ioErr)) {
        outHttpStatus = 500;
        error = ioErr;
        return false;
    }

    ActivityRecord act;
    act.timestamp = now;
    act.action_type = "admin_created";
    act.entity_type = "admin";
    act.entity_id = std::to_string(adm.getId());
    act.summary = "Registered admin account: " + adm.getFullName();
    std::string actErr;
    file_manager_.appendActivity(act, actErr);

    outAdmin = adm;
    outHttpStatus = 201;
    return true;
}

bool AuthenticationManager::login(const std::string& identifier,
                                  const std::string& password,
                                  Admin& outAdmin,
                                  std::string& outAccessToken,
                                  std::string& outSessionId,
                                  std::string& error,
                                  int& outHttpStatus) {
    outHttpStatus = 401;
    if (identifier.empty() || password.empty()) {
        outHttpStatus = 400;
        error = "Username/email and password are required.";
        return false;
    }

    std::vector<Admin> admins;
    int invalidLines = 0;
    std::string ioErr;
    if (!file_manager_.loadAdmins(admins, invalidLines, ioErr)) {
        outHttpStatus = 500;
        error = ioErr;
        return false;
    }

    std::string idLow = toLower(identifier);
    int foundIdx = -1;
    for (size_t i = 0; i < admins.size(); ++i) {
        if (toLower(admins[i].getEmail()) == idLow || toLower(admins[i].getUsername()) == idLow) {
            foundIdx = static_cast<int>(i);
            break;
        }
    }

    if (foundIdx < 0) {
        error = "Invalid credentials.";
        return false;
    }

    if (!crypto::verifyPassword(password, admins[foundIdx].getPasswordHash())) {
        error = "Invalid credentials.";
        return false;
    }

    std::string now = FileManager::currentTimestamp();
    admins[foundIdx].setLastLoginAt(now);
    // Persist updated last_login_at safely
    std::string saveErr;
    file_manager_.saveAllAdmins(admins, saveErr);

    outAdmin = admins[foundIdx];
    outSessionId = crypto::generateUuidV4();
    long long nowSec = static_cast<long long>(std::time(nullptr));
    long long expSec = nowSec + token_ttl_seconds_;

    {
        LockGuard lock(session_mutex_);
        active_sessions_[outSessionId] = expSec;
    }

    crypto::AccessTokenClaims claims;
    claims.user_id = outAdmin.getId();
    claims.email = outAdmin.getEmail();
    claims.role = "admin";
    claims.session_id = outSessionId;
    claims.issued_at = nowSec;
    claims.expires_at = expSec;

    outAccessToken = crypto::createAccessToken(claims, session_secret_);
    outHttpStatus = 200;
    return true;
}

bool AuthenticationManager::authenticateToken(const std::string& bearerToken,
                                              crypto::AccessTokenClaims& outClaims,
                                              std::string& error,
                                              std::string& outCode) {
    if (bearerToken.empty()) {
        error = "Authentication required";
        outCode = "AUTH_REQUIRED";
        return false;
    }

    bool expired = false;
    if (!crypto::verifyAccessToken(bearerToken, session_secret_, outClaims, expired)) {
        if (expired) {
            error = "Access token expired";
            outCode = "TOKEN_EXPIRED";
        } else {
            error = "Invalid access token";
            outCode = "INVALID_TOKEN";
        }
        return false;
    }

    long long nowSec = static_cast<long long>(std::time(nullptr));
    LockGuard lock(session_mutex_);
    auto it = active_sessions_.find(outClaims.session_id);
    if (it == active_sessions_.end() || it->second <= nowSec) {
        // Also verify admin still exists in admin.txt? Session revoked/expired on server restart
        error = "Session has expired or been logged out. Please log in again.";
        outCode = "SESSION_REVOKED";
        return false;
    }
    return true;
}

void AuthenticationManager::logoutSession(const std::string& sessionId) {
    if (sessionId.empty()) return;
    LockGuard lock(session_mutex_);
    active_sessions_.erase(sessionId);
}

bool AuthenticationManager::getAdminById(int adminId, bool& found, Admin& outAdmin, std::string& error) const {
    found = false;
    std::vector<Admin> admins;
    int invalidLines = 0;
    if (!file_manager_.loadAdmins(admins, invalidLines, error)) return false;

    for (size_t i = 0; i < admins.size(); ++i) {
        if (admins[i].getId() == adminId) {
            found = true;
            outAdmin = admins[i];
            return true;
        }
    }
    return true;
}

bool AuthenticationManager::updateAdminProfile(int adminId,
                                               const std::string& fullName,
                                               const std::string& mobile,
                                               const std::string& designation,
                                               const std::string& newPassword,
                                               Admin& outAdmin,
                                               std::string& error,
                                               int& outHttpStatus) {
    outHttpStatus = 400;
    std::vector<Admin> admins;
    int invalidLines = 0;
    std::string ioErr;
    if (!file_manager_.loadAdmins(admins, invalidLines, ioErr)) {
        outHttpStatus = 500;
        error = ioErr;
        return false;
    }

    int idx = -1;
    for (size_t i = 0; i < admins.size(); ++i) {
        if (admins[i].getId() == adminId) {
            idx = static_cast<int>(i);
            break;
        }
    }
    if (idx < 0) {
        outHttpStatus = 404;
        error = "Admin account not found.";
        return false;
    }

    if (!fullName.empty()) admins[idx].setFullName(fullName);
    if (!mobile.empty()) admins[idx].setMobile(mobile);
    if (!designation.empty()) admins[idx].setDesignation(designation);
    if (!newPassword.empty()) {
        if (newPassword.size() < 6) {
            error = "New password must be at least 6 characters.";
            return false;
        }
        admins[idx].setPasswordHash(crypto::hashPassword(newPassword));
    }

    if (!file_manager_.saveAllAdmins(admins, ioErr)) {
        outHttpStatus = 500;
        error = ioErr;
        return false;
    }

    outAdmin = admins[idx];
    outHttpStatus = 200;
    return true;
}

} // namespace vridhamitra
