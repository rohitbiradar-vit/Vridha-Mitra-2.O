#ifndef VRIDHAMITRA_ADMIN_HPP
#define VRIDHAMITRA_ADMIN_HPP

#include <string>

#include "person.hpp"

namespace vridhamitra {

/**
 * @brief Represents a system administrator account.
 * Stores PBKDF2-HMAC-SHA256 hashed credentials (never plaintext passwords).
 */
class Admin : public Person {
private:
    std::string username_;
    std::string password_hash_;
    std::string designation_;
    std::string last_login_at_;

public:
    Admin() : Person() {}

    Admin(int id,
          const std::string& username,
          const std::string& fullName,
          const std::string& email,
          const std::string& mobile,
          const std::string& passwordHash,
          const std::string& designation = "System Administrator")
        : Person(id, fullName, mobile, email),
          username_(username),
          password_hash_(passwordHash),
          designation_(designation) {}

    std::string getRole() const override { return "admin"; }

    const std::string& getUsername() const { return username_; }
    const std::string& getPasswordHash() const { return password_hash_; }
    const std::string& getDesignation() const { return designation_; }
    const std::string& getLastLoginAt() const { return last_login_at_; }

    void setUsername(const std::string& username) { username_ = username; }
    void setPasswordHash(const std::string& passwordHash) { password_hash_ = passwordHash; }
    void setDesignation(const std::string& designation) { designation_ = designation; }
    void setLastLoginAt(const std::string& ts) { last_login_at_ = ts; }

    std::string getDisplaySummary() const override {
        return full_name_ + " [" + designation_ + "]";
    }
};

} // namespace vridhamitra

#endif // VRIDHAMITRA_ADMIN_HPP
