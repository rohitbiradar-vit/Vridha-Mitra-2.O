#ifndef VRIDHAMITRA_FILE_MANAGER_HPP
#define VRIDHAMITRA_FILE_MANAGER_HPP

#include <string>
#include <vector>

#include "admin.hpp"
#include "family_member.hpp"
#include "platform_sync.hpp"
#include "veteran.hpp"

namespace vridhamitra {

struct EmergencyHistoryRecord {
    int event_id = 0;
    int veteran_id = 0;
    std::string veteran_code;
    std::string veteran_name;
    std::string category;
    std::string severity;
    std::string status;
    std::string source;
    double latitude = 0.0;
    double longitude = 0.0;
    std::string timestamp;
};

struct ApplicationSettings {
    std::string app_name = "VridhaMitra";
    std::string organization_name = "VridhaMitra Elderly Care & Assistance";
    std::string default_city = "Pune";
    std::string default_state = "Maharashtra";
    double map_default_lat = 20.0059;
    double map_default_lng = 73.7602;
    int map_default_zoom = 12;
    std::string emergency_helpline = "112 / 108";
    std::string phase = "Phase 2";
    std::string last_pc_ip;
};

struct ActivityRecord {
    std::string timestamp;
    std::string action_type;  // veteran_registered, veteran_updated, veteran_deleted, family_added, admin_login, emergency_record
    std::string entity_type;  // veteran, family, admin, emergency
    std::string entity_id;
    std::string summary;
};

struct EmergencyTokenRecord {
    int id = 0;
    int veteran_id = 0;
    std::string veteran_code;
    std::string token_hash;
    std::string token_cipher;
    std::string status = "active"; // active, revoked
    std::string created_at;
    std::string revoked_at;
    std::string updated_at;
    std::string custom_ip; // Optional saved LAN IPv4 for mobile QR access
};

struct FileStorageDiagnostics {
    std::string data_dir;
    bool veterans_file_ok = false;
    bool family_file_ok = false;
    bool admin_file_ok = false;
    bool emergency_file_ok = false;
    bool emergency_tokens_file_ok = false;
    bool settings_file_ok = false;
    int invalid_veteran_lines = 0;
    int invalid_family_lines = 0;
    int invalid_admin_lines = 0;
    int invalid_emergency_lines = 0;
    int invalid_token_lines = 0;
};

/**
 * @brief Central C++ file-handling layer replacing MySQL.
 * Uses ifstream, ofstream, and fstream with safe record escaping and
 * atomic temporary-file replacement for updates and deletions.
 */
class FileManager {
public:
    explicit FileManager(const std::string& dataDir = "data");

    const std::string& getDataDir() const { return data_dir_; }
    std::string getFilePath(const std::string& filename) const;

    bool initializeStorage(std::string& error);

    // Veterans
    bool loadVeterans(std::vector<Veteran>& outVeterans, int& invalidLines, std::string& error) const;
    bool appendVeteran(const Veteran& veteran, std::string& error);
    bool saveAllVeterans(const std::vector<Veteran>& veterans, std::string& error);

    // Family Members
    bool loadFamilyMembers(std::vector<FamilyMember>& outMembers, int& invalidLines, std::string& error) const;
    bool appendFamilyMember(const FamilyMember& member, std::string& error);
    bool saveAllFamilyMembers(const std::vector<FamilyMember>& members, std::string& error);

    // Admins
    bool loadAdmins(std::vector<Admin>& outAdmins, int& invalidLines, std::string& error) const;
    bool appendAdmin(const Admin& admin, std::string& error);
    bool saveAllAdmins(const std::vector<Admin>& admins, std::string& error);

    // Emergency History (read-only in Phase 1; supports existing records if present)
    bool loadEmergencyHistory(std::vector<EmergencyHistoryRecord>& outRecords, int& invalidLines, std::string& error) const;

    // Emergency Access Tokens (Phase 2)
    bool loadEmergencyTokens(std::vector<EmergencyTokenRecord>& outTokens, int& invalidLines, std::string& error) const;
    bool appendEmergencyToken(const EmergencyTokenRecord& record, std::string& error);
    bool saveAllEmergencyTokens(const std::vector<EmergencyTokenRecord>& records, std::string& error);

    // Application Settings
    bool loadSettings(ApplicationSettings& outSettings, std::string& error) const;
    bool saveSettings(const ApplicationSettings& settings, std::string& error);

    // Activity Log
    bool appendActivity(const ActivityRecord& record, std::string& error);
    bool loadActivities(std::vector<ActivityRecord>& outRecords, std::string& error) const;

    FileStorageDiagnostics getDiagnostics() const;

    // Utility helpers
    static std::string currentTimestamp();
    static std::string escapeField(const std::string& input);
    static std::string unescapeField(const std::string& input);
    static std::vector<std::string> splitRecord(const std::string& line);

private:
    std::string data_dir_;
    mutable PlatformMutex mutex_;

    bool ensureDirectoryExists(const std::string& path, std::string& error) const;
    bool ensureFileWithHeader(const std::string& filePath, const std::string& headerLine, std::string& error) const;
    bool writeFileAtomically(const std::string& filePath, const std::string& headerLine, const std::vector<std::string>& lines, std::string& error) const;
    bool appendLineToFile(const std::string& filePath, const std::string& headerLine, const std::string& line, std::string& error) const;

    static std::string serializeVeteran(const Veteran& v);
    static bool deserializeVeteran(const std::string& line, Veteran& out);

    static std::string serializeFamilyMember(const FamilyMember& f);
    static bool deserializeFamilyMember(const std::string& line, FamilyMember& out);

    static std::string serializeAdmin(const Admin& a);
    static bool deserializeAdmin(const std::string& line, Admin& out);

    static bool deserializeEmergency(const std::string& line, EmergencyHistoryRecord& out);

    static std::string serializeEmergencyToken(const EmergencyTokenRecord& t);
    static bool deserializeEmergencyToken(const std::string& line, EmergencyTokenRecord& out);
};

} // namespace vridhamitra

#endif // VRIDHAMITRA_FILE_MANAGER_HPP
