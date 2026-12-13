#ifndef VRIDHAMITRA_PERSON_HPP
#define VRIDHAMITRA_PERSON_HPP

#include <string>

namespace vridhamitra {

/**
 * @brief Base class representing a person in the VridhaMitra system.
 * Demonstrates OOP encapsulation, constructors, and polymorphism via virtual methods.
 */
class Person {
protected:
    int id_;
    std::string full_name_;
    std::string mobile_;
    std::string email_;
    std::string created_at_;
    std::string updated_at_;

public:
    Person() : id_(0) {}

    Person(int id,
           const std::string& fullName,
           const std::string& mobile,
           const std::string& email,
           const std::string& createdAt = "",
           const std::string& updatedAt = "")
        : id_(id),
          full_name_(fullName),
          mobile_(mobile),
          email_(email),
          created_at_(createdAt),
          updated_at_(updatedAt) {}

    virtual ~Person() = default;

    // Getters
    int getId() const { return id_; }
    const std::string& getFullName() const { return full_name_; }
    const std::string& getMobile() const { return mobile_; }
    const std::string& getEmail() const { return email_; }
    const std::string& getCreatedAt() const { return created_at_; }
    const std::string& getUpdatedAt() const { return updated_at_; }

    // Setters
    void setId(int id) { id_ = id; }
    void setFullName(const std::string& fullName) { full_name_ = fullName; }
    void setMobile(const std::string& mobile) { mobile_ = mobile; }
    void setEmail(const std::string& email) { email_ = email; }
    void setCreatedAt(const std::string& createdAt) { created_at_ = createdAt; }
    void setUpdatedAt(const std::string& updatedAt) { updated_at_ = updatedAt; }

    virtual std::string getRole() const = 0;
    virtual std::string getDisplaySummary() const {
        return full_name_ + " (" + getRole() + ")";
    }
};

} // namespace vridhamitra

#endif // VRIDHAMITRA_PERSON_HPP
