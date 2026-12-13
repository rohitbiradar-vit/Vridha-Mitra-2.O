#ifndef VRIDHAMITRA_FAMILY_MEMBER_HPP
#define VRIDHAMITRA_FAMILY_MEMBER_HPP

#include <string>

#include "person.hpp"

namespace vridhamitra {

/**
 * @brief Represents a family contact associated with a registered Veteran.
 * Inherits from Person and stores relationship and contact priority.
 */
class FamilyMember : public Person {
private:
    int veteran_id_;
    std::string veteran_code_;
    std::string relationship_;
    bool is_primary_; // true = Primary, false = Secondary

public:
    FamilyMember() : Person(), veteran_id_(0), is_primary_(true) {}

    FamilyMember(int id,
                 int veteranId,
                 const std::string& veteranCode,
                 const std::string& fullName,
                 const std::string& relationship,
                 const std::string& mobile,
                 const std::string& email,
                 bool isPrimary = true)
        : Person(id, fullName, mobile, email),
          veteran_id_(veteranId),
          veteran_code_(veteranCode),
          relationship_(relationship),
          is_primary_(isPrimary) {}

    std::string getRole() const override { return "family_member"; }

    int getVeteranId() const { return veteran_id_; }
    const std::string& getVeteranCode() const { return veteran_code_; }
    const std::string& getRelationship() const { return relationship_; }
    bool isPrimary() const { return is_primary_; }

    void setVeteranId(int veteranId) { veteran_id_ = veteranId; }
    void setVeteranCode(const std::string& code) { veteran_code_ = code; }
    void setRelationship(const std::string& rel) { relationship_ = rel; }
    void setPrimary(bool isPrimary) { is_primary_ = isPrimary; }

    std::string getDisplaySummary() const override {
        return full_name_ + " (" + relationship_ + (is_primary_ ? " - Primary" : " - Secondary") + ")";
    }
};

} // namespace vridhamitra

#endif // VRIDHAMITRA_FAMILY_MEMBER_HPP
