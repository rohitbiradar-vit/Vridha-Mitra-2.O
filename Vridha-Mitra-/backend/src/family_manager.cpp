#include "family_manager.hpp"

namespace vridhamitra {

FamilyManager::FamilyManager(FileManager& fileManager) : file_manager_(fileManager) {}

bool FamilyManager::addFamilyMember(const FamilyMemberInput& input,
                                    FamilyMember& outMember,
                                    std::string& error,
                                    int& outHttpStatus) {
    outHttpStatus = 400;
    if (input.veteran_id <= 0) {
        error = "Valid veteran_id is required.";
        return false;
    }
    if (input.full_name.empty()) {
        error = "Family member full name is required.";
        return false;
    }
    if (input.relationship.empty()) {
        error = "Relationship is required.";
        return false;
    }
    if (input.mobile.size() < 7) {
        error = "A valid mobile number is required.";
        return false;
    }

    // Verify veteran exists
    std::vector<Veteran> veterans;
    int invalidVet = 0;
    std::string ioErr;
    if (!file_manager_.loadVeterans(veterans, invalidVet, ioErr)) {
        outHttpStatus = 500;
        error = ioErr;
        return false;
    }
    std::string vetCode;
    std::string vetName;
    bool vetFound = false;
    for (size_t i = 0; i < veterans.size(); ++i) {
        if (veterans[i].getId() == input.veteran_id) {
            vetFound = true;
            vetCode = veterans[i].getVeteranCode();
            vetName = veterans[i].getFullName();
            break;
        }
    }
    if (!vetFound) {
        outHttpStatus = 404;
        error = "Cannot add family member: Veteran ID #" + std::to_string(input.veteran_id) + " not found.";
        return false;
    }

    std::vector<FamilyMember> existing;
    int invalidFam = 0;
    if (!file_manager_.loadFamilyMembers(existing, invalidFam, ioErr)) {
        outHttpStatus = 500;
        error = ioErr;
        return false;
    }

    int maxId = 0;
    for (size_t i = 0; i < existing.size(); ++i) {
        if (existing[i].getId() > maxId) maxId = existing[i].getId();
    }

    std::string now = FileManager::currentTimestamp();
    FamilyMember fm;
    fm.setId(maxId + 1);
    fm.setVeteranId(input.veteran_id);
    fm.setVeteranCode(vetCode);
    fm.setFullName(input.full_name);
    fm.setRelationship(input.relationship);
    fm.setMobile(input.mobile);
    fm.setEmail(input.email);
    fm.setPrimary(input.is_primary);
    fm.setCreatedAt(now);
    fm.setUpdatedAt(now);

    if (!file_manager_.appendFamilyMember(fm, ioErr)) {
        outHttpStatus = 500;
        error = ioErr;
        return false;
    }

    ActivityRecord act;
    act.timestamp = now;
    act.action_type = "family_added";
    act.entity_type = "family";
    act.entity_id = vetCode;
    act.summary = "Added family contact " + fm.getFullName() + " (" + fm.getRelationship() + ") for " + vetName;
    std::string actErr;
    file_manager_.appendActivity(act, actErr);

    outMember = fm;
    outHttpStatus = 201;
    return true;
}

bool FamilyManager::getAllFamilyMembers(std::vector<FamilyMember>& outMembers, std::string& error) const {
    int invalidLines = 0;
    return file_manager_.loadFamilyMembers(outMembers, invalidLines, error);
}

bool FamilyManager::getFamilyMembersByVeteranId(int veteranId, std::vector<FamilyMember>& outMembers, std::string& error) const {
    outMembers.clear();
    std::vector<FamilyMember> all;
    if (!getAllFamilyMembers(all, error)) return false;

    for (size_t i = 0; i < all.size(); ++i) {
        if (all[i].getVeteranId() == veteranId) {
            outMembers.push_back(all[i]);
        }
    }
    return true;
}

bool FamilyManager::updateFamilyMember(int familyId,
                                       const FamilyMemberInput& upd,
                                       FamilyMember& outMember,
                                       std::string& error,
                                       int& outHttpStatus) {
    outHttpStatus = 400;
    std::vector<FamilyMember> all;
    int invalidLines = 0;
    std::string ioErr;
    if (!file_manager_.loadFamilyMembers(all, invalidLines, ioErr)) {
        outHttpStatus = 500;
        error = ioErr;
        return false;
    }

    int idx = -1;
    for (size_t i = 0; i < all.size(); ++i) {
        if (all[i].getId() == familyId) {
            idx = static_cast<int>(i);
            break;
        }
    }
    if (idx < 0) {
        outHttpStatus = 404;
        error = "Family member not found.";
        return false;
    }

    FamilyMember updated = all[idx];
    if (!upd.full_name.empty()) updated.setFullName(upd.full_name);
    if (!upd.relationship.empty()) updated.setRelationship(upd.relationship);
    if (!upd.mobile.empty()) {
        if (upd.mobile.size() < 7) {
            error = "Invalid mobile number.";
            return false;
        }
        updated.setMobile(upd.mobile);
    }
    updated.setEmail(upd.email);
    updated.setPrimary(upd.is_primary);
    updated.setUpdatedAt(FileManager::currentTimestamp());

    all[idx] = updated;
    if (!file_manager_.saveAllFamilyMembers(all, ioErr)) {
        outHttpStatus = 500;
        error = ioErr;
        return false;
    }

    outMember = updated;
    outHttpStatus = 200;
    return true;
}

bool FamilyManager::deleteFamilyMember(int familyId, bool& found, std::string& error) {
    found = false;
    std::vector<FamilyMember> all;
    int invalidLines = 0;
    if (!file_manager_.loadFamilyMembers(all, invalidLines, error)) return false;

    std::vector<FamilyMember> remaining;
    for (size_t i = 0; i < all.size(); ++i) {
        if (all[i].getId() == familyId) {
            found = true;
        } else {
            remaining.push_back(all[i]);
        }
    }
    if (!found) return true;
    return file_manager_.saveAllFamilyMembers(remaining, error);
}

} // namespace vridhamitra
