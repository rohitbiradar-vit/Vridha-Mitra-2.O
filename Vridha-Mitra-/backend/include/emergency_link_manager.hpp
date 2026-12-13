#ifndef VRIDHAMITRA_EMERGENCY_LINK_MANAGER_HPP
#define VRIDHAMITRA_EMERGENCY_LINK_MANAGER_HPP

#include <string>
#include <vector>

#include "family_manager.hpp"
#include "file_manager.hpp"
#include "token_manager.hpp"
#include "veteran_manager.hpp"

namespace vridhamitra {

struct EmergencyLinkInfo {
    int veteran_id = 0;
    std::string veteran_code;
    std::string status = "unassigned"; // active, revoked, unassigned
    std::string emergency_url;
    std::string pc_ip;
    std::string suggested_pc_ip;
    int server_port = 8080;
    std::string created_at;
    std::string revoked_at;
    bool has_active_token = false;
    bool needs_ip_configuration = false;
    bool using_public_base_url = false;
};

struct PublicEmergencyContact {
    std::string full_name;
    std::string relationship;
    std::string mobile;
    bool is_primary = true;
};

// Strictly minimal approved emergency profile exposed via public GET /api/emergency/{token}
struct PublicEmergencyProfileData {
    std::string veteran_code;
    std::string full_name;
    int age = 0;
    std::string gender;
    std::string blood_group;
    std::string allergies;
    std::string medical_conditions;
    std::string medical_instructions;
    std::string city;
    std::string state;
    std::string last_updated;
    std::vector<PublicEmergencyContact> family_contacts;
};

/**
 * @brief Coordinates emergency access tokens, IPv4 / PUBLIC_BASE_URL generation,
 * token revocation/regeneration, and privacy-filtered public emergency profile retrieval.
 */
class EmergencyLinkManager {
public:
    EmergencyLinkManager(FileManager& fileManager,
                         TokenManager& tokenManager,
                         VeteranManager& veteranManager,
                         FamilyManager& familyManager,
                         const std::string& configuredPublicBaseUrl = "",
                         int serverPort = 8080);

    static bool isValidLanIpv4(const std::string& ip, std::string& outError);

    std::string buildEmergencyUrlFromBase(const std::string& baseUrl, const std::string& rawToken) const;
    std::string buildEmergencyUrlFromIp(const std::string& ipv4, const std::string& rawToken) const;

    bool ensureActiveLinkForVeteran(int veteranId,
                                    const std::string& optionalPcIp,
                                    EmergencyLinkInfo& outInfo,
                                    std::string& error,
                                    int& outHttpStatus);

    bool generateOrUpdateQrLink(int veteranId,
                                const std::string& pcIp,
                                EmergencyLinkInfo& outInfo,
                                std::string& error,
                                int& outHttpStatus);

    bool getLinkForVeteran(int veteranId,
                           EmergencyLinkInfo& outInfo,
                           std::string& error,
                           int& outHttpStatus) const;

    bool regenerateLinkForVeteran(int veteranId,
                                  const std::string& optionalPcIp,
                                  EmergencyLinkInfo& outInfo,
                                  std::string& error,
                                  int& outHttpStatus);

    bool revokeLinkForVeteran(int veteranId,
                              EmergencyLinkInfo& outInfo,
                              std::string& error,
                              int& outHttpStatus);

    bool resolveEmergencyProfile(const std::string& rawToken,
                                 PublicEmergencyProfileData& outProfile,
                                 std::string& outError,
                                 std::string& outCode,
                                 int& outHttpStatus) const;

    int serverPort() const { return server_port_; }
    const std::string& configuredPublicBaseUrl() const { return configured_base_url_; }

private:
    FileManager& file_manager_;
    TokenManager& token_manager_;
    VeteranManager& veteran_manager_;
    FamilyManager& family_manager_;
    std::string configured_base_url_;
    int server_port_;

    void populateInfoFromToken(const Veteran& vet,
                               const EmergencyTokenRecord& rec,
                               const std::string& rawToken,
                               const std::string& suggestedIp,
                               EmergencyLinkInfo& outInfo) const;
};

} // namespace vridhamitra

#endif // VRIDHAMITRA_EMERGENCY_LINK_MANAGER_HPP
