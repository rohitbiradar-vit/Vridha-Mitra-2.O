#ifndef VRIDHAMITRA_VETERAN_HPP
#define VRIDHAMITRA_VETERAN_HPP

#include <iomanip>
#include <sstream>
#include <string>

#include "person.hpp"

namespace vridhamitra {

/**
 * @brief Represents a registered Veteran / Elderly citizen.
 * Inherits from Person and encapsulates personal, medical, and location details.
 */
class Veteran : public Person {
private:
    std::string veteran_code_;         // Unique formatted ID e.g. VM-0001
    std::string date_of_birth_;        // YYYY-MM-DD
    int age_;
    std::string gender_;

    // Medical Information
    std::string blood_group_;
    std::string allergies_;
    std::string medical_conditions_;
    std::string medical_instructions_;

    // Location Information
    std::string address_;
    std::string city_;
    std::string state_;
    std::string postal_code_;
    bool has_coordinates_;
    double latitude_;
    double longitude_;

    bool is_active_;
    bool emergency_consent_;

public:
    Veteran()
        : Person(),
          age_(0),
          has_coordinates_(false),
          latitude_(0.0),
          longitude_(0.0),
          is_active_(true),
          emergency_consent_(true) {}

    Veteran(int id,
            const std::string& veteranCode,
            const std::string& fullName,
            const std::string& dob,
            int age,
            const std::string& gender,
            const std::string& mobile,
            const std::string& email)
        : Person(id, fullName, mobile, email),
          veteran_code_(veteranCode),
          date_of_birth_(dob),
          age_(age),
          gender_(gender),
          has_coordinates_(false),
          latitude_(0.0),
          longitude_(0.0),
          is_active_(true),
          emergency_consent_(true) {}

    std::string getRole() const override { return "veteran"; }

    static std::string formatVeteranCode(int numericId) {
        std::ostringstream oss;
        oss << "VM-" << std::setw(4) << std::setfill('0') << numericId;
        return oss.str();
    }

    // Getters
    const std::string& getVeteranCode() const { return veteran_code_; }
    const std::string& getDateOfBirth() const { return date_of_birth_; }
    int getAge() const { return age_; }
    const std::string& getGender() const { return gender_; }
    const std::string& getBloodGroup() const { return blood_group_; }
    const std::string& getAllergies() const { return allergies_; }
    const std::string& getMedicalConditions() const { return medical_conditions_; }
    const std::string& getMedicalInstructions() const { return medical_instructions_; }
    const std::string& getAddress() const { return address_; }
    const std::string& getCity() const { return city_; }
    const std::string& getState() const { return state_; }
    const std::string& getPostalCode() const { return postal_code_; }
    bool hasCoordinates() const { return has_coordinates_; }
    double getLatitude() const { return latitude_; }
    double getLongitude() const { return longitude_; }
    bool isActive() const { return is_active_; }
    bool hasEmergencyConsent() const { return emergency_consent_; }

    // Setters
    void setVeteranCode(const std::string& code) { veteran_code_ = code; }
    void setDateOfBirth(const std::string& dob) { date_of_birth_ = dob; }
    void setAge(int age) { age_ = age; }
    void setGender(const std::string& gender) { gender_ = gender; }
    void setBloodGroup(const std::string& bloodGroup) { blood_group_ = bloodGroup; }
    void setAllergies(const std::string& allergies) { allergies_ = allergies; }
    void setMedicalConditions(const std::string& conditions) { medical_conditions_ = conditions; }
    void setMedicalInstructions(const std::string& instructions) { medical_instructions_ = instructions; }
    void setAddress(const std::string& address) { address_ = address; }
    void setCity(const std::string& city) { city_ = city; }
    void setState(const std::string& state) { state_ = state; }
    void setPostalCode(const std::string& postalCode) { postal_code_ = postalCode; }
    void setCoordinates(double lat, double lng) {
        has_coordinates_ = true;
        latitude_ = lat;
        longitude_ = lng;
    }
    void clearCoordinates() {
        has_coordinates_ = false;
        latitude_ = 0.0;
        longitude_ = 0.0;
    }
    void setActive(bool active) { is_active_ = active; }
    void setEmergencyConsent(bool consent) { emergency_consent_ = consent; }

    bool hasLocationInfo() const {
        return !city_.empty() || !state_.empty() || !address_.empty() || has_coordinates_;
    }

    std::string getDisplaySummary() const override {
        return veteran_code_ + " - " + full_name_ + " (" + blood_group_ + ")";
    }
};

} // namespace vridhamitra

#endif // VRIDHAMITRA_VETERAN_HPP
