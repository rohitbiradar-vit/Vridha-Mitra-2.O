#ifndef VRIDHAMITRA_FAMILY_MANAGER_HPP
#define VRIDHAMITRA_FAMILY_MANAGER_HPP

#include <string>
#include <vector>

#include "family_member.hpp"
#include "file_manager.hpp"

namespace vridhamitra {

struct FamilyMemberInput {
    int veteran_id = 0;
    std::string full_name;
    std::string relationship;
    std::string mobile;
    std::string email;
    bool is_primary = true;
};

/**
 * @brief Manages FamilyMember records and ensures every family contact
 * is linked to a valid Veteran ID in FileManager.
 */
class FamilyManager {
public:
    explicit FamilyManager(FileManager& fileManager);

    bool addFamilyMember(const FamilyMemberInput& input,
                         FamilyMember& outMember,
                         std::string& error,
                         int& outHttpStatus);

    bool getAllFamilyMembers(std::vector<FamilyMember>& outMembers, std::string& error) const;
    bool getFamilyMembersByVeteranId(int veteranId, std::vector<FamilyMember>& outMembers, std::string& error) const;
    bool updateFamilyMember(int familyId,
                            const FamilyMemberInput& upd,
                            FamilyMember& outMember,
                            std::string& error,
                            int& outHttpStatus);
    bool deleteFamilyMember(int familyId, bool& found, std::string& error);

private:
    FileManager& file_manager_;
};

} // namespace vridhamitra

#endif // VRIDHAMITRA_FAMILY_MANAGER_HPP
