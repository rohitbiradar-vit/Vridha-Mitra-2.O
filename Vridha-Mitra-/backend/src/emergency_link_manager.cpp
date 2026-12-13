#include "emergency_link_manager.hpp"

#include <cctype>
#include <cstdlib>

namespace vridhamitra {

namespace {

std::string trimWhitespaceAndSlashes(std::string s) {
    while (!s.empty() && (s.front() == ' ' || s.front() == '\t' || s.front() == '\r' || s.front() == '\n')) {
        s.erase(s.begin());
    }
    while (!s.empty() && (s.back() == ' ' || s.back() == '\t' || s.back() == '\r' || s.back() == '\n' || s.back() == '/')) {
        s.pop_back();
    }
    return s;
}

} // namespace

EmergencyLinkManager::EmergencyLinkManager(FileManager& fileManager,
                                           TokenManager& tokenManager,
                                           VeteranManager& veteranManager,
                                           FamilyManager& familyManager,
                                           const std::string& configuredPublicBaseUrl,
                                           int serverPort)
    : file_manager_(fileManager),
      token_manager_(tokenManager),
      veteran_manager_(veteranManager),
      family_manager_(familyManager),
      configured_base_url_(trimWhitespaceAndSlashes(configuredPublicBaseUrl)),
      server_port_(serverPort > 0 && serverPort <= 65535 ? serverPort : 8080) {}

bool EmergencyLinkManager::isValidLanIpv4(const std::string& ip, std::string& outError) {
    if (ip.empty()) {
        outError = "PC IP Address is required.";
        return false;
    }
    if (ip.find("://") != std::string::npos || ip.find('/') != std::string::npos ||
        ip.find(':') != std::string::npos || ip.find('?') != std::string::npos ||
        ip.find('#') != std::string::npos) {
        outError = "Enter only an IPv4 address (e.g. 192.168.1.105) without http://, ports, or paths.";
        return false;
    }

    int octets[4] = {0, 0, 0, 0};
    int octetIdx = 0;
    size_t start = 0;
    for (size_t i = 0; i <= ip.size(); ++i) {
        if (i == ip.size() || ip[i] == '.') {
            if (octetIdx >= 4) {
                outError = "Invalid IPv4 format. Expected 4 octets like 192.168.1.105.";
                return false;
            }
            std::string part = ip.substr(start, i - start);
            if (part.empty() || part.size() > 3) {
                outError = "Invalid IPv4 address segment.";
                return false;
            }
            for (size_t j = 0; j < part.size(); ++j) {
                if (!std::isdigit(static_cast<unsigned char>(part[j]))) {
                    outError = "IPv4 address may contain only digits and dots.";
                    return false;
                }
            }
            if (part.size() > 1 && part[0] == '0') {
                outError = "Invalid IPv4 address (leading zeros not allowed).";
                return false;
            }
            int val = std::atoi(part.c_str());
            if (val < 0 || val > 255) {
                outError = "Each IPv4 octet must be between 0 and 255.";
                return false;
            }
            octets[octetIdx++] = val;
            start = i + 1;
        }
    }
    if (octetIdx != 4) {
        outError = "Invalid IPv4 format. Expected 4 octets like 192.168.1.105.";
        return false;
    }
    if (octets[0] == 127 || (octets[0] == 0 && octets[1] == 0 && octets[2] == 0 && octets[3] == 0)) {
        outError = "Enter your computer's local Wi-Fi IPv4 address (e.g. 192.168.1.105), not 127.0.0.1 or 0.0.0.0.";
        return false;
    }
    return true;
}

std::string EmergencyLinkManager::buildEmergencyUrlFromBase(const std::string& baseUrl, const std::string& rawToken) const {
    if (baseUrl.empty()) return "";
    std::string b = trimWhitespaceAndSlashes(baseUrl);
    return b + "/emergency/" + rawToken;
}

std::string EmergencyLinkManager::buildEmergencyUrlFromIp(const std::string& ipv4, const std::string& rawToken) const {
    if (ipv4.empty()) return "";
    return "http://" + ipv4 + ":" + std::to_string(server_port_) + "/emergency/" + rawToken;
}

void EmergencyLinkManager::populateInfoFromToken(const Veteran& vet,
                                                 const EmergencyTokenRecord& rec,
                                                 const std::string& rawToken,
                                                 const std::string& suggestedIp,
                                                 EmergencyLinkInfo& outInfo) const {
    outInfo = EmergencyLinkInfo();
    outInfo.veteran_id = vet.getId();
    outInfo.veteran_code = vet.getVeteranCode();
    outInfo.status = rec.status;
    outInfo.server_port = server_port_;
    outInfo.created_at = rec.created_at;
    outInfo.revoked_at = rec.revoked_at;
    outInfo.pc_ip = rec.custom_ip;
    outInfo.suggested_pc_ip = rec.custom_ip.empty() ? suggestedIp : rec.custom_ip;
    outInfo.has_active_token = (rec.status == "active");
    outInfo.using_public_base_url = !configured_base_url_.empty();

    if (rec.status == "active" && !rawToken.empty()) {
        if (!rec.custom_ip.empty()) {
            outInfo.emergency_url = buildEmergencyUrlFromIp(rec.custom_ip, rawToken);
            outInfo.needs_ip_configuration = false;
        } else if (!configured_base_url_.empty()) {
            outInfo.emergency_url = buildEmergencyUrlFromBase(configured_base_url_, rawToken);
            outInfo.needs_ip_configuration = false;
        } else {
            outInfo.emergency_url = "";
            outInfo.needs_ip_configuration = true;
        }
    }
}

bool EmergencyLinkManager::ensureActiveLinkForVeteran(int veteranId,
                                                      const std::string& optionalPcIp,
                                                      EmergencyLinkInfo& outInfo,
                                                      std::string& error,
                                                      int& outHttpStatus) {
    outHttpStatus = 400;
    bool vetFound = false;
    Veteran vet;
    if (!veteran_manager_.getVeteranById(veteranId, vetFound, vet, error)) {
        outHttpStatus = 500;
        return false;
    }
    if (!vetFound) {
        outHttpStatus = 404;
        error = "Veteran not found.";
        return false;
    }

    if (!optionalPcIp.empty() && !isValidLanIpv4(optionalPcIp, error)) {
        outHttpStatus = 400;
        return false;
    }

    ApplicationSettings st;
    std::string stErr;
    file_manager_.loadSettings(st, stErr);

    std::vector<EmergencyTokenRecord> tokens;
    int invalidLines = 0;
    if (!file_manager_.loadEmergencyTokens(tokens, invalidLines, error)) {
        outHttpStatus = 500;
        return false;
    }

    for (size_t i = tokens.size(); i > 0; --i) {
        EmergencyTokenRecord& rec = tokens[i - 1];
        if (rec.veteran_id == veteranId && rec.status == "active") {
            std::string rawToken;
            if (token_manager_.decryptToken(rec.token_cipher, rawToken)) {
                if (!optionalPcIp.empty() && rec.custom_ip != optionalPcIp) {
                    rec.custom_ip = optionalPcIp;
                    rec.updated_at = FileManager::currentTimestamp();
                    file_manager_.saveAllEmergencyTokens(tokens, error);
                    st.last_pc_ip = optionalPcIp;
                    file_manager_.saveSettings(st, stErr);
                }
                populateInfoFromToken(vet, rec, rawToken, st.last_pc_ip, outInfo);
                outHttpStatus = 200;
                return true;
            }
        }
    }

    int maxId = 0;
    for (size_t i = 0; i < tokens.size(); ++i) {
        if (tokens[i].id > maxId) maxId = tokens[i].id;
    }

    std::string rawToken, tokenHash, tokenCipher;
    if (!token_manager_.generateUniqueToken(tokens, rawToken, tokenHash, tokenCipher, error)) {
        outHttpStatus = 500;
        return false;
    }

    std::string now = FileManager::currentTimestamp();
    EmergencyTokenRecord rec;
    rec.id = maxId + 1;
    rec.veteran_id = vet.getId();
    rec.veteran_code = vet.getVeteranCode();
    rec.token_hash = tokenHash;
    rec.token_cipher = tokenCipher;
    rec.status = "active";
    rec.created_at = now;
    rec.revoked_at = "";
    rec.updated_at = now;
    rec.custom_ip = optionalPcIp;

    if (!file_manager_.appendEmergencyToken(rec, error)) {
        outHttpStatus = 500;
        return false;
    }

    if (!optionalPcIp.empty()) {
        st.last_pc_ip = optionalPcIp;
        file_manager_.saveSettings(st, stErr);
    }

    ActivityRecord act;
    act.timestamp = now;
    act.action_type = "emergency_link_generated";
    act.entity_type = "veteran";
    act.entity_id = vet.getVeteranCode();
    act.summary = "Generated emergency link for " + vet.getFullName() + " (" + vet.getVeteranCode() + ")";
    std::string actErr;
    file_manager_.appendActivity(act, actErr);

    populateInfoFromToken(vet, rec, rawToken, st.last_pc_ip, outInfo);
    outHttpStatus = 201;
    return true;
}

bool EmergencyLinkManager::generateOrUpdateQrLink(int veteranId,
                                                  const std::string& pcIp,
                                                  EmergencyLinkInfo& outInfo,
                                                  std::string& error,
                                                  int& outHttpStatus) {
    outHttpStatus = 400;
    std::string cleanedIp = trimWhitespaceAndSlashes(pcIp);

    if (!cleanedIp.empty()) {
        if (!isValidLanIpv4(cleanedIp, error)) {
            outHttpStatus = 400;
            return false;
        }
    } else if (configured_base_url_.empty()) {
        error = "Please enter your PC IP Address (e.g. 192.168.1.105) so mobile devices on the same Wi-Fi can open this emergency profile.";
        outHttpStatus = 400;
        return false;
    }

    bool vetFound = false;
    Veteran vet;
    if (!veteran_manager_.getVeteranById(veteranId, vetFound, vet, error)) {
        outHttpStatus = 500;
        return false;
    }
    if (!vetFound) {
        outHttpStatus = 404;
        error = "Veteran not found.";
        return false;
    }

    ApplicationSettings st;
    std::string stErr;
    file_manager_.loadSettings(st, stErr);

    std::vector<EmergencyTokenRecord> tokens;
    int invalidLines = 0;
    if (!file_manager_.loadEmergencyTokens(tokens, invalidLines, error)) {
        outHttpStatus = 500;
        return false;
    }

    // Reuse existing active token if present (never regenerate token just because IP changed)
    for (size_t i = tokens.size(); i > 0; --i) {
        EmergencyTokenRecord& rec = tokens[i - 1];
        if (rec.veteran_id == veteranId && rec.status == "active") {
            std::string rawToken;
            if (token_manager_.decryptToken(rec.token_cipher, rawToken)) {
                rec.custom_ip = cleanedIp;
                rec.updated_at = FileManager::currentTimestamp();
                if (!file_manager_.saveAllEmergencyTokens(tokens, error)) {
                    outHttpStatus = 500;
                    return false;
                }
                if (!cleanedIp.empty()) {
                    st.last_pc_ip = cleanedIp;
                    file_manager_.saveSettings(st, stErr);
                }
                populateInfoFromToken(vet, rec, rawToken, st.last_pc_ip, outInfo);
                outHttpStatus = 200;
                return true;
            }
        }
    }

    // No active token yet -> create one
    return ensureActiveLinkForVeteran(veteranId, cleanedIp, outInfo, error, outHttpStatus);
}

bool EmergencyLinkManager::getLinkForVeteran(int veteranId,
                                             EmergencyLinkInfo& outInfo,
                                             std::string& error,
                                             int& outHttpStatus) const {
    outHttpStatus = 400;
    bool vetFound = false;
    Veteran vet;
    if (!veteran_manager_.getVeteranById(veteranId, vetFound, vet, error)) {
        outHttpStatus = 500;
        return false;
    }
    if (!vetFound) {
        outHttpStatus = 404;
        error = "Veteran not found.";
        return false;
    }

    ApplicationSettings st;
    std::string stErr;
    file_manager_.loadSettings(st, stErr);

    std::vector<EmergencyTokenRecord> tokens;
    int invalidLines = 0;
    if (!file_manager_.loadEmergencyTokens(tokens, invalidLines, error)) {
        outHttpStatus = 500;
        return false;
    }

    outInfo = EmergencyLinkInfo();
    outInfo.veteran_id = vet.getId();
    outInfo.veteran_code = vet.getVeteranCode();
    outInfo.server_port = server_port_;
    outInfo.suggested_pc_ip = st.last_pc_ip;
    outInfo.using_public_base_url = !configured_base_url_.empty();

    for (size_t i = tokens.size(); i > 0; --i) {
        const EmergencyTokenRecord& rec = tokens[i - 1];
        if (rec.veteran_id != veteranId) continue;

        if (rec.status == "active") {
            std::string rawToken;
            if (token_manager_.decryptToken(rec.token_cipher, rawToken)) {
                populateInfoFromToken(vet, rec, rawToken, st.last_pc_ip, outInfo);
                outHttpStatus = 200;
                return true;
            }
        }
        if (outInfo.status == "unassigned") {
            outInfo.status = rec.status;
            outInfo.created_at = rec.created_at;
            outInfo.revoked_at = rec.revoked_at;
            outInfo.pc_ip = rec.custom_ip;
            if (!rec.custom_ip.empty()) {
                outInfo.suggested_pc_ip = rec.custom_ip;
            }
        }
    }

    outHttpStatus = 200;
    return true;
}

bool EmergencyLinkManager::regenerateLinkForVeteran(int veteranId,
                                                    const std::string& optionalPcIp,
                                                    EmergencyLinkInfo& outInfo,
                                                    std::string& error,
                                                    int& outHttpStatus) {
    outHttpStatus = 400;
    std::string cleanedIp = trimWhitespaceAndSlashes(optionalPcIp);
    if (!cleanedIp.empty() && !isValidLanIpv4(cleanedIp, error)) {
        outHttpStatus = 400;
        return false;
    }

    bool vetFound = false;
    Veteran vet;
    if (!veteran_manager_.getVeteranById(veteranId, vetFound, vet, error)) {
        outHttpStatus = 500;
        return false;
    }
    if (!vetFound) {
        outHttpStatus = 404;
        error = "Veteran not found.";
        return false;
    }

    ApplicationSettings st;
    std::string stErr;
    file_manager_.loadSettings(st, stErr);

    std::vector<EmergencyTokenRecord> tokens;
    int invalidLines = 0;
    if (!file_manager_.loadEmergencyTokens(tokens, invalidLines, error)) {
        outHttpStatus = 500;
        return false;
    }

    std::string now = FileManager::currentTimestamp();
    std::string preservedIp = cleanedIp;
    int maxId = 0;
    for (size_t i = 0; i < tokens.size(); ++i) {
        if (tokens[i].id > maxId) maxId = tokens[i].id;
        if (tokens[i].veteran_id == veteranId && tokens[i].status == "active") {
            if (preservedIp.empty() && !tokens[i].custom_ip.empty()) {
                preservedIp = tokens[i].custom_ip;
            }
            tokens[i].status = "revoked";
            tokens[i].revoked_at = now;
            tokens[i].updated_at = now;
        }
    }

    std::string rawToken, tokenHash, tokenCipher;
    if (!token_manager_.generateUniqueToken(tokens, rawToken, tokenHash, tokenCipher, error)) {
        outHttpStatus = 500;
        return false;
    }

    EmergencyTokenRecord rec;
    rec.id = maxId + 1;
    rec.veteran_id = vet.getId();
    rec.veteran_code = vet.getVeteranCode();
    rec.token_hash = tokenHash;
    rec.token_cipher = tokenCipher;
    rec.status = "active";
    rec.created_at = now;
    rec.revoked_at = "";
    rec.updated_at = now;
    rec.custom_ip = preservedIp;
    tokens.push_back(rec);

    if (!file_manager_.saveAllEmergencyTokens(tokens, error)) {
        outHttpStatus = 500;
        return false;
    }

    if (!preservedIp.empty()) {
        st.last_pc_ip = preservedIp;
        file_manager_.saveSettings(st, stErr);
    }

    ActivityRecord act;
    act.timestamp = now;
    act.action_type = "emergency_link_regenerated";
    act.entity_type = "veteran";
    act.entity_id = vet.getVeteranCode();
    act.summary = "Regenerated emergency link for " + vet.getFullName() + " (" + vet.getVeteranCode() + ")";
    std::string actErr;
    file_manager_.appendActivity(act, actErr);

    populateInfoFromToken(vet, rec, rawToken, st.last_pc_ip, outInfo);
    outHttpStatus = 200;
    return true;
}

bool EmergencyLinkManager::revokeLinkForVeteran(int veteranId,
                                                EmergencyLinkInfo& outInfo,
                                                std::string& error,
                                                int& outHttpStatus) {
    outHttpStatus = 400;
    bool vetFound = false;
    Veteran vet;
    if (!veteran_manager_.getVeteranById(veteranId, vetFound, vet, error)) {
        outHttpStatus = 500;
        return false;
    }
    if (!vetFound) {
        outHttpStatus = 404;
        error = "Veteran not found.";
        return false;
    }

    ApplicationSettings st;
    std::string stErr;
    file_manager_.loadSettings(st, stErr);

    std::vector<EmergencyTokenRecord> tokens;
    int invalidLines = 0;
    if (!file_manager_.loadEmergencyTokens(tokens, invalidLines, error)) {
        outHttpStatus = 500;
        return false;
    }

    std::string now = FileManager::currentTimestamp();
    std::string lastIp;
    bool anyRevoked = false;
    for (size_t i = 0; i < tokens.size(); ++i) {
        if (tokens[i].veteran_id == veteranId && tokens[i].status == "active") {
            if (!tokens[i].custom_ip.empty()) lastIp = tokens[i].custom_ip;
            tokens[i].status = "revoked";
            tokens[i].revoked_at = now;
            tokens[i].updated_at = now;
            anyRevoked = true;
        }
    }

    if (anyRevoked) {
        if (!file_manager_.saveAllEmergencyTokens(tokens, error)) {
            outHttpStatus = 500;
            return false;
        }
        ActivityRecord act;
        act.timestamp = now;
        act.action_type = "emergency_link_revoked";
        act.entity_type = "veteran";
        act.entity_id = vet.getVeteranCode();
        act.summary = "Revoked emergency link for " + vet.getFullName() + " (" + vet.getVeteranCode() + ")";
        std::string actErr;
        file_manager_.appendActivity(act, actErr);
    }

    outInfo = EmergencyLinkInfo();
    outInfo.veteran_id = vet.getId();
    outInfo.veteran_code = vet.getVeteranCode();
    outInfo.status = "revoked";
    outInfo.revoked_at = now;
    outInfo.pc_ip = lastIp;
    outInfo.suggested_pc_ip = lastIp.empty() ? st.last_pc_ip : lastIp;
    outInfo.server_port = server_port_;
    outInfo.has_active_token = false;
    outInfo.using_public_base_url = !configured_base_url_.empty();
    outHttpStatus = 200;
    return true;
}

bool EmergencyLinkManager::resolveEmergencyProfile(const std::string& rawToken,
                                                   PublicEmergencyProfileData& outProfile,
                                                   std::string& outError,
                                                   std::string& outCode,
                                                   int& outHttpStatus) const {
    if (!TokenManager::isValidTokenFormat(rawToken)) {
        outHttpStatus = 400;
        outCode = "TOKEN_MALFORMED";
        outError = "Invalid emergency link format.";
        return false;
    }

    std::string lookupHash = TokenManager::hashToken(rawToken);
    std::vector<EmergencyTokenRecord> tokens;
    int invalidLines = 0;
    std::string ioErr;
    if (!file_manager_.loadEmergencyTokens(tokens, invalidLines, ioErr)) {
        outHttpStatus = 500;
        outCode = "STORAGE_ERROR";
        outError = "Unable to validate emergency link right now.";
        return false;
    }

    const EmergencyTokenRecord* matched = nullptr;
    for (size_t i = tokens.size(); i > 0; --i) {
        if (tokens[i - 1].token_hash == lookupHash) {
            matched = &tokens[i - 1];
            break;
        }
    }

    if (!matched) {
        outHttpStatus = 404;
        outCode = "TOKEN_INVALID";
        outError = "This emergency link is invalid or does not exist.";
        return false;
    }

    if (matched->status != "active") {
        outHttpStatus = 410;
        outCode = "TOKEN_REVOKED";
        outError = "This emergency link has been revoked and is no longer valid.";
        return false;
    }

    bool vetFound = false;
    Veteran vet;
    if (!veteran_manager_.getVeteranById(matched->veteran_id, vetFound, vet, ioErr)) {
        outHttpStatus = 500;
        outCode = "STORAGE_ERROR";
        outError = "Unable to retrieve veteran profile.";
        return false;
    }
    if (!vetFound || !vet.isActive()) {
        outHttpStatus = 404;
        outCode = "PROFILE_UNAVAILABLE";
        outError = "This emergency profile is no longer active.";
        return false;
    }
    if (!vet.hasEmergencyConsent()) {
        outHttpStatus = 403;
        outCode = "CONSENT_DISABLED";
        outError = "Emergency profile sharing is currently disabled by consent settings.";
        return false;
    }

    std::vector<FamilyMember> family;
    if (!family_manager_.getFamilyMembersByVeteranId(vet.getId(), family, ioErr)) {
        outHttpStatus = 500;
        outCode = "STORAGE_ERROR";
        outError = "Unable to load emergency family contacts.";
        return false;
    }

    outProfile = PublicEmergencyProfileData();
    outProfile.veteran_code = vet.getVeteranCode();
    outProfile.full_name = vet.getFullName();
    outProfile.age = vet.getAge();
    outProfile.gender = vet.getGender();
    outProfile.blood_group = vet.getBloodGroup();
    outProfile.allergies = vet.getAllergies();
    outProfile.medical_conditions = vet.getMedicalConditions();
    outProfile.medical_instructions = vet.getMedicalInstructions();
    outProfile.city = vet.getCity();
    outProfile.state = vet.getState();
    outProfile.last_updated = vet.getUpdatedAt();

    for (size_t i = 0; i < family.size(); ++i) {
        PublicEmergencyContact c;
        c.full_name = family[i].getFullName();
        c.relationship = family[i].getRelationship();
        c.mobile = family[i].getMobile();
        c.is_primary = family[i].isPrimary();
        outProfile.family_contacts.push_back(c);
    }

    outHttpStatus = 200;
    return true;
}

} // namespace vridhamitra
