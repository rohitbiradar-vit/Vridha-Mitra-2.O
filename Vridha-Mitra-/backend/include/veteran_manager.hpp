#ifndef VRIDHAMITRA_VETERAN_MANAGER_HPP
#define VRIDHAMITRA_VETERAN_MANAGER_HPP

#include <string>
#include <vector>

#include "dsa/algorithms.hpp"
#include "file_manager.hpp"
#include "veteran.hpp"

namespace vridhamitra {

struct VeteranRegistrationInput {
    std::string veteran_code; // Optional; auto-generated if empty
    std::string full_name;
    std::string date_of_birth;
    int age = 0;
    bool has_age = false;
    std::string gender;
    std::string mobile;
    std::string email;

    std::string blood_group;
    std::string allergies;
    std::string medical_conditions;
    std::string medical_instructions;

    std::string address;
    std::string city;
    std::string state;
    std::string postal_code;
    bool has_coordinates = false;
    double latitude = 0.0;
    double longitude = 0.0;
    bool is_active = true;
    bool emergency_consent = true;
};

struct VeteranUpdateInput {
    bool has_full_name = false;
    std::string full_name;
    bool has_dob = false;
    std::string date_of_birth;
    bool has_age = false;
    int age = 0;
    bool has_gender = false;
    std::string gender;
    bool has_mobile = false;
    std::string mobile;
    bool has_email = false;
    std::string email;

    bool has_blood_group = false;
    std::string blood_group;
    bool has_allergies = false;
    std::string allergies;
    bool has_medical_conditions = false;
    std::string medical_conditions;
    bool has_medical_instructions = false;
    std::string medical_instructions;

    bool has_address = false;
    std::string address;
    bool has_city = false;
    std::string city;
    bool has_state = false;
    std::string state;
    bool has_postal_code = false;
    std::string postal_code;
    bool has_coordinates = false;
    bool clear_coordinates = false;
    double latitude = 0.0;
    double longitude = 0.0;
    bool has_is_active = false;
    bool is_active = true;
    bool has_emergency_consent = false;
    bool emergency_consent = true;
};

/**
 * @brief Manages Veteran CRUD, validation, duplicate prevention, Merge Sort,
 * and Binary Search backed by FileManager.
 */
class VeteranManager {
public:
    explicit VeteranManager(FileManager& fileManager);

    bool registerVeteran(const VeteranRegistrationInput& input, Veteran& outVeteran, std::string& error, int& outHttpStatus);
    bool getAllVeterans(std::vector<Veteran>& outVeterans, std::string& error) const;
    bool getVeteranById(int id, bool& found, Veteran& outVeteran, std::string& error) const;
    bool getVeteranByCodeOrId(const std::string& key, bool& found, Veteran& outVeteran, std::string& error) const;
    bool updateVeteran(int id, const VeteranUpdateInput& upd, Veteran& outVeteran, std::string& error, int& outHttpStatus);
    bool deleteVeteran(int id, bool& found, int& deletedFamilyCount, std::string& error);

    bool binarySearchById(int id, dsa::BinarySearchResult& outResult, int& totalRecords, std::string& error) const;

    static int calculateAgeFromDob(const std::string& dob);
    static bool isValidDob(const std::string& dob);
    static std::string toLower(const std::string& s);

private:
    FileManager& file_manager_;

    static dsa::VeteranSummaryRecord toDsaSummary(const Veteran& v);
};

} // namespace vridhamitra

#endif // VRIDHAMITRA_VETERAN_MANAGER_HPP
