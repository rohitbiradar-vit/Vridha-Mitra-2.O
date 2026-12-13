#include "veteran_manager.hpp"

#include <cctype>
#include <cstdlib>
#include <ctime>

namespace vridhamitra {

std::string VeteranManager::toLower(const std::string& s) {
    std::string out = s;
    for (size_t i = 0; i < out.size(); ++i) {
        out[i] = static_cast<char>(std::tolower(static_cast<unsigned char>(out[i])));
    }
    return out;
}

bool VeteranManager::isValidDob(const std::string& dob) {
    if (dob.size() != 10 || dob[4] != '-' || dob[7] != '-') return false;
    for (size_t i = 0; i < dob.size(); ++i) {
        if (i == 4 || i == 7) continue;
        if (!std::isdigit(static_cast<unsigned char>(dob[i]))) return false;
    }
    int year = std::atoi(dob.substr(0, 4).c_str());
    int month = std::atoi(dob.substr(5, 2).c_str());
    int day = std::atoi(dob.substr(8, 2).c_str());
    if (year < 1900 || year > 2100) return false;
    if (month < 1 || month > 12) return false;
    if (day < 1 || day > 31) return false;
    return true;
}

int VeteranManager::calculateAgeFromDob(const std::string& dob) {
    if (!isValidDob(dob)) return -1;
    int birthYear = std::atoi(dob.substr(0, 4).c_str());
    int birthMonth = std::atoi(dob.substr(5, 2).c_str());
    int birthDay = std::atoi(dob.substr(8, 2).c_str());

    std::time_t now = std::time(nullptr);
    std::tm* tmPtr = std::localtime(&now);
    if (!tmPtr) return -1;

    int curYear = tmPtr->tm_year + 1900;
    int curMonth = tmPtr->tm_mon + 1;
    int curDay = tmPtr->tm_mday;

    int age = curYear - birthYear;
    if (curMonth < birthMonth || (curMonth == birthMonth && curDay < birthDay)) {
        --age;
    }
    if (age < 0 || age > 130) return -1;
    return age;
}

dsa::VeteranSummaryRecord VeteranManager::toDsaSummary(const Veteran& v) {
    dsa::VeteranSummaryRecord rec;
    rec.user_id = v.getId();
    size_t sp = v.getFullName().find(' ');
    if (sp == std::string::npos) {
        rec.first_name = v.getFullName();
    } else {
        rec.first_name = v.getFullName().substr(0, sp);
        rec.last_name = v.getFullName().substr(sp + 1);
    }
    rec.email = v.getEmail();
    rec.mobile = v.getMobile();
    rec.age = v.getAge();
    rec.gender = v.getGender();
    rec.blood_group = v.getBloodGroup();
    rec.state = v.getState();
    rec.city = v.getCity();
    rec.area = v.getAddress();
    return rec;
}

VeteranManager::VeteranManager(FileManager& fileManager) : file_manager_(fileManager) {}

bool VeteranManager::registerVeteran(const VeteranRegistrationInput& input,
                                     Veteran& outVeteran,
                                     std::string& error,
                                     int& outHttpStatus) {
    outHttpStatus = 400;
    if (input.full_name.empty()) {
        error = "Full name is required.";
        return false;
    }
    if (input.mobile.size() < 7) {
        error = "A valid mobile number is required.";
        return false;
    }

    int computedAge = input.age;
    if (!input.date_of_birth.empty()) {
        int calc = calculateAgeFromDob(input.date_of_birth);
        if (calc < 0) {
            error = "Invalid date of birth format. Expected YYYY-MM-DD.";
            return false;
        }
        computedAge = calc;
    } else if (!input.has_age || input.age <= 0 || input.age > 130) {
        error = "Provide a valid date of birth or age (1-130).";
        return false;
    }

    if (input.has_coordinates && (input.latitude < -90.0 || input.latitude > 90.0 ||
                                  input.longitude < -180.0 || input.longitude > 180.0)) {
        error = "Invalid latitude or longitude coordinates.";
        return false;
    }

    std::vector<Veteran> existing;
    int invalidLines = 0;
    std::string ioErr;
    if (!file_manager_.loadVeterans(existing, invalidLines, ioErr)) {
        outHttpStatus = 500;
        error = ioErr;
        return false;
    }

    int maxId = 0;
    std::string targetEmailLower = toLower(input.email);
    std::string requestedCodeLower = toLower(input.veteran_code);

    for (size_t i = 0; i < existing.size(); ++i) {
        if (existing[i].getId() > maxId) {
            maxId = existing[i].getId();
        }
        if (!requestedCodeLower.empty() && toLower(existing[i].getVeteranCode()) == requestedCodeLower) {
            outHttpStatus = 409;
            error = "Duplicate Veteran ID: '" + input.veteran_code + "' is already registered.";
            return false;
        }
        if (!targetEmailLower.empty() && toLower(existing[i].getEmail()) == targetEmailLower) {
            outHttpStatus = 409;
            error = "A veteran with email '" + input.email + "' already exists.";
            return false;
        }
    }

    int newId = maxId + 1;
    std::string finalCode = input.veteran_code.empty() ? Veteran::formatVeteranCode(newId) : input.veteran_code;
    // Double check auto-generated code doesn't collide with a custom code
    for (size_t i = 0; i < existing.size(); ++i) {
        if (toLower(existing[i].getVeteranCode()) == toLower(finalCode)) {
            ++newId;
            finalCode = Veteran::formatVeteranCode(newId);
            i = 0; // re-scan
        }
    }

    std::string now = FileManager::currentTimestamp();

    Veteran vet;
    vet.setId(newId);
    vet.setVeteranCode(finalCode);
    vet.setFullName(input.full_name);
    vet.setDateOfBirth(input.date_of_birth);
    vet.setAge(computedAge);
    vet.setGender(input.gender.empty() ? "Not Specified" : input.gender);
    vet.setMobile(input.mobile);
    vet.setEmail(input.email);
    vet.setBloodGroup(input.blood_group.empty() ? "Unknown" : input.blood_group);
    vet.setAllergies(input.allergies.empty() ? "None Reported" : input.allergies);
    vet.setMedicalConditions(input.medical_conditions.empty() ? "None Reported" : input.medical_conditions);
    vet.setMedicalInstructions(input.medical_instructions);
    vet.setAddress(input.address);
    vet.setCity(input.city);
    vet.setState(input.state);
    vet.setPostalCode(input.postal_code);
    if (input.has_coordinates) {
        vet.setCoordinates(input.latitude, input.longitude);
    }
    vet.setActive(input.is_active);
    vet.setEmergencyConsent(input.emergency_consent);
    vet.setCreatedAt(now);
    vet.setUpdatedAt(now);

    if (!file_manager_.appendVeteran(vet, ioErr)) {
        outHttpStatus = 500;
        error = ioErr;
        return false;
    }

    ActivityRecord act;
    act.timestamp = now;
    act.action_type = "veteran_registered";
    act.entity_type = "veteran";
    act.entity_id = vet.getVeteranCode();
    act.summary = "Registered veteran " + vet.getFullName() + " (" + vet.getVeteranCode() + ")";
    std::string actErr;
    file_manager_.appendActivity(act, actErr);

    outVeteran = vet;
    outHttpStatus = 201;
    return true;
}

bool VeteranManager::getAllVeterans(std::vector<Veteran>& outVeterans, std::string& error) const {
    int invalidLines = 0;
    return file_manager_.loadVeterans(outVeterans, invalidLines, error);
}

bool VeteranManager::getVeteranById(int id, bool& found, Veteran& outVeteran, std::string& error) const {
    found = false;
    std::vector<Veteran> all;
    if (!getAllVeterans(all, error)) return false;

    for (size_t i = 0; i < all.size(); ++i) {
        if (all[i].getId() == id) {
            found = true;
            outVeteran = all[i];
            return true;
        }
    }
    return true;
}

bool VeteranManager::getVeteranByCodeOrId(const std::string& key, bool& found, Veteran& outVeteran, std::string& error) const {
    found = false;
    std::vector<Veteran> all;
    if (!getAllVeterans(all, error)) return false;

    std::string keyLow = toLower(key);
    int numericId = std::atoi(key.c_str());

    for (size_t i = 0; i < all.size(); ++i) {
        if ((numericId > 0 && all[i].getId() == numericId && std::to_string(numericId) == key) ||
            toLower(all[i].getVeteranCode()) == keyLow ||
            (!keyLow.empty() && toLower(all[i].getEmail()) == keyLow)) {
            found = true;
            outVeteran = all[i];
            return true;
        }
    }
    return true;
}

bool VeteranManager::updateVeteran(int id,
                                   const VeteranUpdateInput& upd,
                                   Veteran& outVeteran,
                                   std::string& error,
                                   int& outHttpStatus) {
    outHttpStatus = 400;
    std::vector<Veteran> all;
    std::string ioErr;
    int invalidLines = 0;
    if (!file_manager_.loadVeterans(all, invalidLines, ioErr)) {
        outHttpStatus = 500;
        error = ioErr;
        return false;
    }

    int targetIdx = -1;
    for (size_t i = 0; i < all.size(); ++i) {
        if (all[i].getId() == id) {
            targetIdx = static_cast<int>(i);
            break;
        }
    }
    if (targetIdx < 0) {
        outHttpStatus = 404;
        error = "Veteran not found.";
        return false;
    }

    Veteran updated = all[targetIdx];
    if (upd.has_full_name && !upd.full_name.empty()) updated.setFullName(upd.full_name);
    if (upd.has_dob && !upd.date_of_birth.empty()) {
        int calc = calculateAgeFromDob(upd.date_of_birth);
        if (calc < 0) {
            error = "Invalid date of birth format (expected YYYY-MM-DD).";
            return false;
        }
        updated.setDateOfBirth(upd.date_of_birth);
        updated.setAge(calc);
    } else if (upd.has_age) {
        if (upd.age <= 0 || upd.age > 130) {
            error = "Age must be between 1 and 130.";
            return false;
        }
        updated.setAge(upd.age);
    }
    if (upd.has_gender) updated.setGender(upd.gender);
    if (upd.has_mobile) {
        if (upd.mobile.size() < 7) {
            error = "Invalid mobile number.";
            return false;
        }
        updated.setMobile(upd.mobile);
    }
    if (upd.has_email) {
        std::string emailLow = toLower(upd.email);
        if (!emailLow.empty()) {
            for (size_t i = 0; i < all.size(); ++i) {
                if (static_cast<int>(i) != targetIdx && toLower(all[i].getEmail()) == emailLow) {
                    outHttpStatus = 409;
                    error = "Another veteran already uses that email address.";
                    return false;
                }
            }
        }
        updated.setEmail(upd.email);
    }
    if (upd.has_blood_group) updated.setBloodGroup(upd.blood_group);
    if (upd.has_allergies) updated.setAllergies(upd.allergies);
    if (upd.has_medical_conditions) updated.setMedicalConditions(upd.medical_conditions);
    if (upd.has_medical_instructions) updated.setMedicalInstructions(upd.medical_instructions);
    if (upd.has_address) updated.setAddress(upd.address);
    if (upd.has_city) updated.setCity(upd.city);
    if (upd.has_state) updated.setState(upd.state);
    if (upd.has_postal_code) updated.setPostalCode(upd.postal_code);

    if (upd.clear_coordinates) {
        updated.clearCoordinates();
    } else if (upd.has_coordinates) {
        if (upd.latitude < -90.0 || upd.latitude > 90.0 || upd.longitude < -180.0 || upd.longitude > 180.0) {
            error = "Invalid GPS coordinates.";
            return false;
        }
        updated.setCoordinates(upd.latitude, upd.longitude);
    }

    if (upd.has_is_active) updated.setActive(upd.is_active);
    if (upd.has_emergency_consent) updated.setEmergencyConsent(upd.emergency_consent);
    std::string now = FileManager::currentTimestamp();
    updated.setUpdatedAt(now);

    all[targetIdx] = updated;
    if (!file_manager_.saveAllVeterans(all, ioErr)) {
        outHttpStatus = 500;
        error = ioErr;
        return false;
    }

    ActivityRecord act;
    act.timestamp = now;
    act.action_type = "veteran_updated";
    act.entity_type = "veteran";
    act.entity_id = updated.getVeteranCode();
    act.summary = "Updated profile for " + updated.getFullName() + " (" + updated.getVeteranCode() + ")";
    std::string actErr;
    file_manager_.appendActivity(act, actErr);

    outVeteran = updated;
    outHttpStatus = 200;
    return true;
}

bool VeteranManager::deleteVeteran(int id, bool& found, int& deletedFamilyCount, std::string& error) {
    found = false;
    deletedFamilyCount = 0;

    std::vector<Veteran> all;
    int invalidLines = 0;
    if (!file_manager_.loadVeterans(all, invalidLines, error)) return false;

    std::vector<Veteran> remaining;
    Veteran removedVet;
    for (size_t i = 0; i < all.size(); ++i) {
        if (all[i].getId() == id) {
            found = true;
            removedVet = all[i];
        } else {
            remaining.push_back(all[i]);
        }
    }
    if (!found) return true;

    if (!file_manager_.saveAllVeterans(remaining, error)) return false;

    // Safely cascade removal of associated family member records using temporary-file replacement
    std::vector<FamilyMember> allFamily;
    int invalidFam = 0;
    if (file_manager_.loadFamilyMembers(allFamily, invalidFam, error)) {
        std::vector<FamilyMember> remainingFamily;
        for (size_t i = 0; i < allFamily.size(); ++i) {
            if (allFamily[i].getVeteranId() == id) {
                ++deletedFamilyCount;
            } else {
                remainingFamily.push_back(allFamily[i]);
            }
        }
        if (deletedFamilyCount > 0) {
            if (!file_manager_.saveAllFamilyMembers(remainingFamily, error)) return false;
        }
    }

    // Safely remove associated emergency tokens when veteran is deleted
    std::vector<EmergencyTokenRecord> allTokens;
    int invalidTok = 0;
    if (file_manager_.loadEmergencyTokens(allTokens, invalidTok, error)) {
        std::vector<EmergencyTokenRecord> remainingTokens;
        bool tokensChanged = false;
        for (size_t i = 0; i < allTokens.size(); ++i) {
            if (allTokens[i].veteran_id == id) {
                tokensChanged = true;
            } else {
                remainingTokens.push_back(allTokens[i]);
            }
        }
        if (tokensChanged) {
            if (!file_manager_.saveAllEmergencyTokens(remainingTokens, error)) return false;
        }
    }

    ActivityRecord act;
    act.timestamp = FileManager::currentTimestamp();
    act.action_type = "veteran_deleted";
    act.entity_type = "veteran";
    act.entity_id = removedVet.getVeteranCode();
    act.summary = "Deleted veteran " + removedVet.getFullName() + " (" + removedVet.getVeteranCode() + ")";
    std::string actErr;
    file_manager_.appendActivity(act, actErr);

    return true;
}

bool VeteranManager::binarySearchById(int id, dsa::BinarySearchResult& outResult, int& totalRecords, std::string& error) const {
    std::vector<Veteran> all;
    if (!getAllVeterans(all, error)) return false;

    std::vector<dsa::VeteranSummaryRecord> summaries;
    summaries.reserve(all.size());
    for (size_t i = 0; i < all.size(); ++i) {
        summaries.push_back(toDsaSummary(all[i]));
    }
    totalRecords = static_cast<int>(summaries.size());
    dsa::mergeSortVeterans(summaries, dsa::VeteranSortField::UserId, false);
    outResult = dsa::binarySearchVeteranById(summaries, id);
    return true;
}

} // namespace vridhamitra
