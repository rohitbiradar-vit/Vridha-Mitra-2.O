#include "file_manager.hpp"

#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <fstream>
#include <sstream>

#ifdef _WIN32
  #ifndef WIN32_LEAN_AND_MEAN
    #define WIN32_LEAN_AND_MEAN
  #endif
  #include <windows.h>
#else
  #include <sys/stat.h>
  #include <sys/types.h>
  #include <cerrno>
#endif

namespace vridhamitra {

namespace {

const char* kVeteransHeader    = "# VridhaMitra Veterans Data v2 | fields: id|code|name|dob|age|gender|mobile|email|blood|allergies|conditions|instructions|address|city|state|postal|has_coords|lat|lng|active|created|updated|consent";
const char* kFamilyHeader      = "# VridhaMitra Family Members Data v1 | fields: id|veteran_id|veteran_code|name|relationship|mobile|email|is_primary|created|updated";
const char* kAdminHeader       = "# VridhaMitra Admin Accounts v1 | fields: id|username|full_name|email|mobile|password_hash|designation|created|last_login";
const char* kEmergHeader       = "# VridhaMitra Emergency History v1 | fields: event_id|veteran_id|veteran_code|veteran_name|category|severity|status|source|lat|lng|timestamp";
const char* kEmergTokensHeader = "# VridhaMitra Emergency Tokens v2 | fields: id|veteran_id|veteran_code|token_hash|token_cipher|status|created_at|revoked_at|updated_at|custom_ip";
const char* kActivityHeader    = "# VridhaMitra Activity Log v1 | fields: timestamp|action_type|entity_type|entity_id|summary";

bool parseIntStrict(const std::string& s, int& out) {
    if (s.empty()) return false;
    char* end = nullptr;
    long val = std::strtol(s.c_str(), &end, 10);
    if (end == s.c_str() || *end != '\0') return false;
    out = static_cast<int>(val);
    return true;
}

bool parseDoubleStrict(const std::string& s, double& out) {
    if (s.empty()) return false;
    char* end = nullptr;
    double val = std::strtod(s.c_str(), &end);
    if (end == s.c_str() || *end != '\0') return false;
    out = val;
    return true;
}

std::string trimLine(const std::string& s) {
    size_t b = 0;
    while (b < s.size() && (s[b] == '\r' || s[b] == '\n')) ++b;
    size_t e = s.size();
    while (e > b && (s[e - 1] == '\r' || s[e - 1] == '\n')) --e;
    return s.substr(b, e - b);
}

bool fileExistsNonEmpty(const std::string& path) {
    std::ifstream ifs(path.c_str(), std::ios::in);
    if (!ifs.is_open()) return false;
    return ifs.peek() != std::ifstream::traits_type::eof();
}

} // namespace

FileManager::FileManager(const std::string& dataDir) : data_dir_(dataDir) {
    while (!data_dir_.empty() && (data_dir_.back() == '/' || data_dir_.back() == '\\')) {
        data_dir_.pop_back();
    }
    if (data_dir_.empty()) {
        data_dir_ = "data";
    }
}

std::string FileManager::getFilePath(const std::string& filename) const {
    return data_dir_ + "/" + filename;
}

std::string FileManager::currentTimestamp() {
    std::time_t now = std::time(nullptr);
    std::tm* tmPtr = std::localtime(&now);
    char buf[32] = {0};
    if (tmPtr && std::strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", tmPtr) > 0) {
        return std::string(buf);
    }
    return "1970-01-01 00:00:00";
}

std::string FileManager::escapeField(const std::string& input) {
    std::string out;
    out.reserve(input.size());
    for (size_t i = 0; i < input.size(); ++i) {
        char c = input[i];
        if (c == '\\') out += "\\\\";
        else if (c == '|') out += "\\p";
        else if (c == '\n') out += "\\n";
        else if (c == '\r') out += "\\r";
        else out.push_back(c);
    }
    return out;
}

std::string FileManager::unescapeField(const std::string& input) {
    std::string out;
    out.reserve(input.size());
    for (size_t i = 0; i < input.size(); ++i) {
        if (input[i] == '\\' && i + 1 < input.size()) {
            char next = input[i + 1];
            if (next == '\\') { out.push_back('\\'); ++i; continue; }
            if (next == 'p') { out.push_back('|'); ++i; continue; }
            if (next == 'n') { out.push_back('\n'); ++i; continue; }
            if (next == 'r') { out.push_back('\r'); ++i; continue; }
        }
        out.push_back(input[i]);
    }
    return out;
}

std::vector<std::string> FileManager::splitRecord(const std::string& line) {
    std::vector<std::string> fields;
    std::string current;
    for (size_t i = 0; i < line.size(); ++i) {
        if (line[i] == '|') {
            fields.push_back(unescapeField(current));
            current.clear();
        } else {
            current.push_back(line[i]);
        }
    }
    fields.push_back(unescapeField(current));
    return fields;
}

bool FileManager::ensureDirectoryExists(const std::string& path, std::string& error) const {
#ifdef _WIN32
    DWORD attrs = GetFileAttributesA(path.c_str());
    if (attrs != INVALID_FILE_ATTRIBUTES && (attrs & FILE_ATTRIBUTE_DIRECTORY)) {
        return true;
    }
    if (CreateDirectoryA(path.c_str(), nullptr) || GetLastError() == ERROR_ALREADY_EXISTS) {
        return true;
    }
    error = "Failed to create data directory: " + path;
    return false;
#else
    struct stat st;
    if (stat(path.c_str(), &st) == 0 && S_ISDIR(st.st_mode)) {
        return true;
    }
    if (mkdir(path.c_str(), 0755) == 0 || errno == EEXIST) {
        return true;
    }
    error = "Failed to create data directory: " + path;
    return false;
#endif
}

bool FileManager::ensureFileWithHeader(const std::string& filePath, const std::string& headerLine, std::string& error) const {
    if (fileExistsNonEmpty(filePath)) {
        return true;
    }
    std::ofstream ofs(filePath.c_str(), std::ios::out);
    if (!ofs.is_open()) {
        error = "Unable to initialize file: " + filePath;
        return false;
    }
    if (!headerLine.empty()) {
        ofs << headerLine << "\n";
    }
    ofs.flush();
    if (!ofs.good()) {
        error = "Write error initializing file: " + filePath;
        return false;
    }
    return true;
}

bool FileManager::writeFileAtomically(const std::string& filePath,
                                        const std::string& headerLine,
                                        const std::vector<std::string>& lines,
                                        std::string& error) const {
    if (!ensureDirectoryExists(data_dir_, error)) return false;

    std::string tmpPath = filePath + ".tmp";
    {
        std::ofstream ofs(tmpPath.c_str(), std::ios::out | std::ios::trunc);
        if (!ofs.is_open()) {
            error = "Failed to open temporary file for safe write: " + tmpPath;
            return false;
        }
        if (!headerLine.empty()) {
            ofs << headerLine << "\n";
        }
        for (size_t i = 0; i < lines.size(); ++i) {
            ofs << lines[i] << "\n";
        }
        ofs.flush();
        if (!ofs.good()) {
            ofs.close();
            std::remove(tmpPath.c_str());
            error = "Failed while writing temporary file: " + tmpPath;
            return false;
        }
    }

#ifdef _WIN32
    if (!MoveFileExA(tmpPath.c_str(), filePath.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        std::remove(filePath.c_str());
        if (std::rename(tmpPath.c_str(), filePath.c_str()) != 0) {
            std::remove(tmpPath.c_str());
            error = "Failed to replace target file atomically: " + filePath;
            return false;
        }
    }
#else
    if (std::rename(tmpPath.c_str(), filePath.c_str()) != 0) {
        std::remove(tmpPath.c_str());
        error = "Failed to replace target file atomically: " + filePath;
        return false;
    }
#endif
    return true;
}

bool FileManager::appendLineToFile(const std::string& filePath,
                                   const std::string& headerLine,
                                   const std::string& line,
                                   std::string& error) const {
    if (!ensureDirectoryExists(data_dir_, error)) return false;
    if (!ensureFileWithHeader(filePath, headerLine, error)) return false;

    std::fstream fs(filePath.c_str(), std::ios::out | std::ios::app);
    if (!fs.is_open()) {
        error = "Unable to open file for append: " + filePath;
        return false;
    }
    fs << line << "\n";
    fs.flush();
    if (!fs.good()) {
        error = "Failed appending record to: " + filePath;
        return false;
    }
    return true;
}

bool FileManager::initializeStorage(std::string& error) {
    LockGuard lock(mutex_);
    if (!ensureDirectoryExists(data_dir_, error)) return false;
    if (!ensureFileWithHeader(getFilePath("veterans.txt"), kVeteransHeader, error)) return false;
    if (!ensureFileWithHeader(getFilePath("family_members.txt"), kFamilyHeader, error)) return false;
    if (!ensureFileWithHeader(getFilePath("admin.txt"), kAdminHeader, error)) return false;
    if (!ensureFileWithHeader(getFilePath("emergency_history.txt"), kEmergHeader, error)) return false;
    if (!ensureFileWithHeader(getFilePath("emergency_tokens.txt"), kEmergTokensHeader, error)) return false;
    if (!ensureFileWithHeader(getFilePath("activity_log.txt"), kActivityHeader, error)) return false;

    std::string settingsPath = getFilePath("application_settings.txt");
    if (!fileExistsNonEmpty(settingsPath)) {
        ApplicationSettings defaults;
        std::ofstream ofs(settingsPath.c_str(), std::ios::out);
        if (!ofs.is_open()) {
            error = "Unable to initialize settings file: " + settingsPath;
            return false;
        }
        ofs << "# VridhaMitra Application Settings\n"
            << "app_name=" << defaults.app_name << "\n"
            << "organization_name=" << defaults.organization_name << "\n"
            << "default_city=" << defaults.default_city << "\n"
            << "default_state=" << defaults.default_state << "\n"
            << "map_default_lat=" << defaults.map_default_lat << "\n"
            << "map_default_lng=" << defaults.map_default_lng << "\n"
            << "map_default_zoom=" << defaults.map_default_zoom << "\n"
            << "emergency_helpline=" << defaults.emergency_helpline << "\n"
            << "phase=" << defaults.phase << "\n";
        ofs.flush();
    }
    return true;
}

// ============================================================================
// Veterans Serialization & File Operations
// ============================================================================
std::string FileManager::serializeVeteran(const Veteran& v) {
    std::ostringstream oss;
    oss << v.getId() << "|"
        << escapeField(v.getVeteranCode()) << "|"
        << escapeField(v.getFullName()) << "|"
        << escapeField(v.getDateOfBirth()) << "|"
        << v.getAge() << "|"
        << escapeField(v.getGender()) << "|"
        << escapeField(v.getMobile()) << "|"
        << escapeField(v.getEmail()) << "|"
        << escapeField(v.getBloodGroup()) << "|"
        << escapeField(v.getAllergies()) << "|"
        << escapeField(v.getMedicalConditions()) << "|"
        << escapeField(v.getMedicalInstructions()) << "|"
        << escapeField(v.getAddress()) << "|"
        << escapeField(v.getCity()) << "|"
        << escapeField(v.getState()) << "|"
        << escapeField(v.getPostalCode()) << "|"
        << (v.hasCoordinates() ? "1" : "0") << "|"
        << v.getLatitude() << "|"
        << v.getLongitude() << "|"
        << (v.isActive() ? "1" : "0") << "|"
        << escapeField(v.getCreatedAt()) << "|"
        << escapeField(v.getUpdatedAt()) << "|"
        << (v.hasEmergencyConsent() ? "1" : "0");
    return oss.str();
}

bool FileManager::deserializeVeteran(const std::string& line, Veteran& out) {
    std::vector<std::string> f = splitRecord(line);
    if (f.size() < 22) return false;

    int id = 0;
    int age = 0;
    if (!parseIntStrict(f[0], id) || id <= 0) return false;
    if (!parseIntStrict(f[4], age) || age < 0) return false;
    if (f[1].empty() || f[2].empty()) return false;

    out = Veteran();
    out.setId(id);
    out.setVeteranCode(f[1]);
    out.setFullName(f[2]);
    out.setDateOfBirth(f[3]);
    out.setAge(age);
    out.setGender(f[5]);
    out.setMobile(f[6]);
    out.setEmail(f[7]);
    out.setBloodGroup(f[8]);
    out.setAllergies(f[9]);
    out.setMedicalConditions(f[10]);
    out.setMedicalInstructions(f[11]);
    out.setAddress(f[12]);
    out.setCity(f[13]);
    out.setState(f[14]);
    out.setPostalCode(f[15]);

    bool hasCoords = (f[16] == "1" || f[16] == "true");
    double lat = 0.0, lng = 0.0;
    if (hasCoords && parseDoubleStrict(f[17], lat) && parseDoubleStrict(f[18], lng)) {
        out.setCoordinates(lat, lng);
    } else {
        out.clearCoordinates();
    }

    out.setActive(f[19] != "0" && f[19] != "false");
    out.setCreatedAt(f[20]);
    out.setUpdatedAt(f[21]);
    if (f.size() >= 23) {
        out.setEmergencyConsent(f[22] != "0" && f[22] != "false");
    } else {
        out.setEmergencyConsent(true);
    }
    return true;
}

bool FileManager::loadVeterans(std::vector<Veteran>& outVeterans, int& invalidLines, std::string& error) const {
    LockGuard lock(mutex_);
    outVeterans.clear();
    invalidLines = 0;

    std::string path = getFilePath("veterans.txt");
    std::ifstream ifs(path.c_str(), std::ios::in);
    if (!ifs.is_open()) {
        return true; // Missing file handled gracefully as empty dataset
    }

    std::string raw;
    while (std::getline(ifs, raw)) {
        std::string line = trimLine(raw);
        if (line.empty() || line[0] == '#') continue;
        Veteran v;
        if (deserializeVeteran(line, v)) {
            outVeterans.push_back(v);
        } else {
            ++invalidLines;
        }
    }
    if (ifs.bad()) {
        error = "I/O error while reading veterans file";
        return false;
    }
    return true;
}

bool FileManager::appendVeteran(const Veteran& veteran, std::string& error) {
    LockGuard lock(mutex_);
    return appendLineToFile(getFilePath("veterans.txt"), kVeteransHeader, serializeVeteran(veteran), error);
}

bool FileManager::saveAllVeterans(const std::vector<Veteran>& veterans, std::string& error) {
    LockGuard lock(mutex_);
    std::vector<std::string> lines;
    lines.reserve(veterans.size());
    for (size_t i = 0; i < veterans.size(); ++i) {
        lines.push_back(serializeVeteran(veterans[i]));
    }
    return writeFileAtomically(getFilePath("veterans.txt"), kVeteransHeader, lines, error);
}

// ============================================================================
// Family Members Serialization & File Operations
// ============================================================================
std::string FileManager::serializeFamilyMember(const FamilyMember& f) {
    std::ostringstream oss;
    oss << f.getId() << "|"
        << f.getVeteranId() << "|"
        << escapeField(f.getVeteranCode()) << "|"
        << escapeField(f.getFullName()) << "|"
        << escapeField(f.getRelationship()) << "|"
        << escapeField(f.getMobile()) << "|"
        << escapeField(f.getEmail()) << "|"
        << (f.isPrimary() ? "1" : "0") << "|"
        << escapeField(f.getCreatedAt()) << "|"
        << escapeField(f.getUpdatedAt());
    return oss.str();
}

bool FileManager::deserializeFamilyMember(const std::string& line, FamilyMember& out) {
    std::vector<std::string> f = splitRecord(line);
    if (f.size() < 10) return false;

    int id = 0;
    int vetId = 0;
    if (!parseIntStrict(f[0], id) || id <= 0) return false;
    if (!parseIntStrict(f[1], vetId) || vetId <= 0) return false;
    if (f[3].empty()) return false;

    out = FamilyMember();
    out.setId(id);
    out.setVeteranId(vetId);
    out.setVeteranCode(f[2]);
    out.setFullName(f[3]);
    out.setRelationship(f[4]);
    out.setMobile(f[5]);
    out.setEmail(f[6]);
    out.setPrimary(f[7] == "1" || f[7] == "true");
    out.setCreatedAt(f[8]);
    out.setUpdatedAt(f[9]);
    return true;
}

bool FileManager::loadFamilyMembers(std::vector<FamilyMember>& outMembers, int& invalidLines, std::string& error) const {
    LockGuard lock(mutex_);
    outMembers.clear();
    invalidLines = 0;

    std::string path = getFilePath("family_members.txt");
    std::ifstream ifs(path.c_str(), std::ios::in);
    if (!ifs.is_open()) {
        return true;
    }

    std::string raw;
    while (std::getline(ifs, raw)) {
        std::string line = trimLine(raw);
        if (line.empty() || line[0] == '#') continue;
        FamilyMember fm;
        if (deserializeFamilyMember(line, fm)) {
            outMembers.push_back(fm);
        } else {
            ++invalidLines;
        }
    }
    if (ifs.bad()) {
        error = "I/O error while reading family_members file";
        return false;
    }
    return true;
}

bool FileManager::appendFamilyMember(const FamilyMember& member, std::string& error) {
    LockGuard lock(mutex_);
    return appendLineToFile(getFilePath("family_members.txt"), kFamilyHeader, serializeFamilyMember(member), error);
}

bool FileManager::saveAllFamilyMembers(const std::vector<FamilyMember>& members, std::string& error) {
    LockGuard lock(mutex_);
    std::vector<std::string> lines;
    lines.reserve(members.size());
    for (size_t i = 0; i < members.size(); ++i) {
        lines.push_back(serializeFamilyMember(members[i]));
    }
    return writeFileAtomically(getFilePath("family_members.txt"), kFamilyHeader, lines, error);
}

// ============================================================================
// Admin Serialization & File Operations
// ============================================================================
std::string FileManager::serializeAdmin(const Admin& a) {
    std::ostringstream oss;
    oss << a.getId() << "|"
        << escapeField(a.getUsername()) << "|"
        << escapeField(a.getFullName()) << "|"
        << escapeField(a.getEmail()) << "|"
        << escapeField(a.getMobile()) << "|"
        << escapeField(a.getPasswordHash()) << "|"
        << escapeField(a.getDesignation()) << "|"
        << escapeField(a.getCreatedAt()) << "|"
        << escapeField(a.getLastLoginAt());
    return oss.str();
}

bool FileManager::deserializeAdmin(const std::string& line, Admin& out) {
    std::vector<std::string> f = splitRecord(line);
    if (f.size() < 9) return false;

    int id = 0;
    if (!parseIntStrict(f[0], id) || id <= 0) return false;
    if (f[1].empty() || f[5].empty()) return false;

    out = Admin();
    out.setId(id);
    out.setUsername(f[1]);
    out.setFullName(f[2]);
    out.setEmail(f[3]);
    out.setMobile(f[4]);
    out.setPasswordHash(f[5]);
    out.setDesignation(f[6]);
    out.setCreatedAt(f[7]);
    out.setLastLoginAt(f[8]);
    return true;
}

bool FileManager::loadAdmins(std::vector<Admin>& outAdmins, int& invalidLines, std::string& error) const {
    LockGuard lock(mutex_);
    outAdmins.clear();
    invalidLines = 0;

    std::string path = getFilePath("admin.txt");
    std::ifstream ifs(path.c_str(), std::ios::in);
    if (!ifs.is_open()) {
        return true;
    }

    std::string raw;
    while (std::getline(ifs, raw)) {
        std::string line = trimLine(raw);
        if (line.empty() || line[0] == '#') continue;
        Admin adm;
        if (deserializeAdmin(line, adm)) {
            outAdmins.push_back(adm);
        } else {
            ++invalidLines;
        }
    }
    if (ifs.bad()) {
        error = "I/O error while reading admin file";
        return false;
    }
    return true;
}

bool FileManager::appendAdmin(const Admin& admin, std::string& error) {
    LockGuard lock(mutex_);
    return appendLineToFile(getFilePath("admin.txt"), kAdminHeader, serializeAdmin(admin), error);
}

bool FileManager::saveAllAdmins(const std::vector<Admin>& admins, std::string& error) {
    LockGuard lock(mutex_);
    std::vector<std::string> lines;
    lines.reserve(admins.size());
    for (size_t i = 0; i < admins.size(); ++i) {
        lines.push_back(serializeAdmin(admins[i]));
    }
    return writeFileAtomically(getFilePath("admin.txt"), kAdminHeader, lines, error);
}

// ============================================================================
// Emergency History (Read-Only in Phase 1)
// ============================================================================
bool FileManager::deserializeEmergency(const std::string& line, EmergencyHistoryRecord& out) {
    std::vector<std::string> f = splitRecord(line);
    if (f.size() < 11) return false;
    int eid = 0, vid = 0;
    if (!parseIntStrict(f[0], eid) || eid <= 0) return false;
    if (!parseIntStrict(f[1], vid) || vid <= 0) return false;

    out = EmergencyHistoryRecord();
    out.event_id = eid;
    out.veteran_id = vid;
    out.veteran_code = f[2];
    out.veteran_name = f[3];
    out.category = f[4];
    out.severity = f[5];
    out.status = f[6];
    out.source = f[7];
    parseDoubleStrict(f[8], out.latitude);
    parseDoubleStrict(f[9], out.longitude);
    out.timestamp = f[10];
    return true;
}

bool FileManager::loadEmergencyHistory(std::vector<EmergencyHistoryRecord>& outRecords, int& invalidLines, std::string& error) const {
    LockGuard lock(mutex_);
    outRecords.clear();
    invalidLines = 0;

    std::string path = getFilePath("emergency_history.txt");
    std::ifstream ifs(path.c_str(), std::ios::in);
    if (!ifs.is_open()) {
        return true;
    }

    std::string raw;
    while (std::getline(ifs, raw)) {
        std::string line = trimLine(raw);
        if (line.empty() || line[0] == '#') continue;
        EmergencyHistoryRecord rec;
        if (deserializeEmergency(line, rec)) {
            outRecords.push_back(rec);
        } else {
            ++invalidLines;
        }
    }
    if (ifs.bad()) {
        error = "I/O error while reading emergency_history file";
        return false;
    }
    return true;
}

// ============================================================================
// Emergency Access Tokens (Phase 2)
// ============================================================================
std::string FileManager::serializeEmergencyToken(const EmergencyTokenRecord& t) {
    std::ostringstream oss;
    oss << t.id << "|"
        << t.veteran_id << "|"
        << escapeField(t.veteran_code) << "|"
        << escapeField(t.token_hash) << "|"
        << escapeField(t.token_cipher) << "|"
        << escapeField(t.status) << "|"
        << escapeField(t.created_at) << "|"
        << escapeField(t.revoked_at) << "|"
        << escapeField(t.updated_at) << "|"
        << escapeField(t.custom_ip);
    return oss.str();
}

bool FileManager::deserializeEmergencyToken(const std::string& line, EmergencyTokenRecord& out) {
    std::vector<std::string> f = splitRecord(line);
    if (f.size() < 9) return false;
    int id = 0, vid = 0;
    if (!parseIntStrict(f[0], id) || id <= 0) return false;
    if (!parseIntStrict(f[1], vid) || vid <= 0) return false;
    if (f[3].empty() || f[5].empty()) return false;

    out = EmergencyTokenRecord();
    out.id = id;
    out.veteran_id = vid;
    out.veteran_code = f[2];
    out.token_hash = f[3];
    out.token_cipher = f[4];
    out.status = f[5];
    out.created_at = f[6];
    out.revoked_at = f[7];
    out.updated_at = f[8];
    if (f.size() >= 10) {
        out.custom_ip = f[9];
    }
    return true;
}

bool FileManager::loadEmergencyTokens(std::vector<EmergencyTokenRecord>& outTokens, int& invalidLines, std::string& error) const {
    LockGuard lock(mutex_);
    outTokens.clear();
    invalidLines = 0;

    std::string path = getFilePath("emergency_tokens.txt");
    std::ifstream ifs(path.c_str(), std::ios::in);
    if (!ifs.is_open()) {
        return true;
    }

    std::string raw;
    while (std::getline(ifs, raw)) {
        std::string line = trimLine(raw);
        if (line.empty() || line[0] == '#') continue;
        EmergencyTokenRecord rec;
        if (deserializeEmergencyToken(line, rec)) {
            outTokens.push_back(rec);
        } else {
            ++invalidLines;
        }
    }
    if (ifs.bad()) {
        error = "I/O error while reading emergency_tokens file";
        return false;
    }
    return true;
}

bool FileManager::appendEmergencyToken(const EmergencyTokenRecord& record, std::string& error) {
    LockGuard lock(mutex_);
    return appendLineToFile(getFilePath("emergency_tokens.txt"), kEmergTokensHeader, serializeEmergencyToken(record), error);
}

bool FileManager::saveAllEmergencyTokens(const std::vector<EmergencyTokenRecord>& records, std::string& error) {
    LockGuard lock(mutex_);
    std::vector<std::string> lines;
    lines.reserve(records.size());
    for (size_t i = 0; i < records.size(); ++i) {
        lines.push_back(serializeEmergencyToken(records[i]));
    }
    return writeFileAtomically(getFilePath("emergency_tokens.txt"), kEmergTokensHeader, lines, error);
}

// ============================================================================
// Application Settings
// ============================================================================
bool FileManager::loadSettings(ApplicationSettings& outSettings, std::string& error) const {
    LockGuard lock(mutex_);
    outSettings = ApplicationSettings();
    std::string path = getFilePath("application_settings.txt");
    std::ifstream ifs(path.c_str(), std::ios::in);
    if (!ifs.is_open()) {
        return true;
    }

    std::string raw;
    while (std::getline(ifs, raw)) {
        std::string line = trimLine(raw);
        if (line.empty() || line[0] == '#') continue;
        size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        std::string key = line.substr(0, eq);
        std::string val = line.substr(eq + 1);
        if (key == "app_name" && !val.empty()) outSettings.app_name = val;
        else if (key == "organization_name" && !val.empty()) outSettings.organization_name = val;
        else if (key == "default_city") outSettings.default_city = val;
        else if (key == "default_state") outSettings.default_state = val;
        else if (key == "map_default_lat") parseDoubleStrict(val, outSettings.map_default_lat);
        else if (key == "map_default_lng") parseDoubleStrict(val, outSettings.map_default_lng);
        else if (key == "map_default_zoom") parseIntStrict(val, outSettings.map_default_zoom);
        else if (key == "emergency_helpline") outSettings.emergency_helpline = val;
        else if (key == "phase" && !val.empty()) outSettings.phase = val;
        else if (key == "last_pc_ip") outSettings.last_pc_ip = val;
    }
    if (ifs.bad()) {
        error = "I/O error while reading application_settings file";
        return false;
    }
    return true;
}

bool FileManager::saveSettings(const ApplicationSettings& settings, std::string& error) {
    LockGuard lock(mutex_);
    std::vector<std::string> lines;
    lines.push_back("app_name=" + settings.app_name);
    lines.push_back("organization_name=" + settings.organization_name);
    lines.push_back("default_city=" + settings.default_city);
    lines.push_back("default_state=" + settings.default_state);
    {
        std::ostringstream oss;
        oss << "map_default_lat=" << settings.map_default_lat;
        lines.push_back(oss.str());
    }
    {
        std::ostringstream oss;
        oss << "map_default_lng=" << settings.map_default_lng;
        lines.push_back(oss.str());
    }
    lines.push_back("map_default_zoom=" + std::to_string(settings.map_default_zoom));
    lines.push_back("emergency_helpline=" + settings.emergency_helpline);
    lines.push_back("phase=" + settings.phase);
    lines.push_back("last_pc_ip=" + settings.last_pc_ip);
    return writeFileAtomically(getFilePath("application_settings.txt"), "# VridhaMitra Application Settings", lines, error);
}

// ============================================================================
// Activity Log
// ============================================================================
bool FileManager::appendActivity(const ActivityRecord& record, std::string& error) {
    LockGuard lock(mutex_);
    std::string line = escapeField(record.timestamp.empty() ? currentTimestamp() : record.timestamp) + "|" +
                       escapeField(record.action_type) + "|" +
                       escapeField(record.entity_type) + "|" +
                       escapeField(record.entity_id) + "|" +
                       escapeField(record.summary);
    return appendLineToFile(getFilePath("activity_log.txt"), kActivityHeader, line, error);
}

bool FileManager::loadActivities(std::vector<ActivityRecord>& outRecords, std::string& error) const {
    LockGuard lock(mutex_);
    outRecords.clear();
    std::string path = getFilePath("activity_log.txt");
    std::ifstream ifs(path.c_str(), std::ios::in);
    if (!ifs.is_open()) {
        return true;
    }
    std::string raw;
    while (std::getline(ifs, raw)) {
        std::string line = trimLine(raw);
        if (line.empty() || line[0] == '#') continue;
        std::vector<std::string> f = splitRecord(line);
        if (f.size() < 5) continue;
        ActivityRecord rec;
        rec.timestamp = f[0];
        rec.action_type = f[1];
        rec.entity_type = f[2];
        rec.entity_id = f[3];
        rec.summary = f[4];
        outRecords.push_back(rec);
    }
    if (ifs.bad()) {
        error = "I/O error while reading activity_log file";
        return false;
    }
    return true;
}

FileStorageDiagnostics FileManager::getDiagnostics() const {
    FileStorageDiagnostics diag;
    diag.data_dir = data_dir_;

    std::vector<Veteran> vets;
    std::vector<FamilyMember> fams;
    std::vector<Admin> adms;
    std::vector<EmergencyHistoryRecord> ems;
    std::vector<EmergencyTokenRecord> toks;
    ApplicationSettings st;
    std::string err;

    diag.veterans_file_ok = loadVeterans(vets, diag.invalid_veteran_lines, err);
    diag.family_file_ok = loadFamilyMembers(fams, diag.invalid_family_lines, err);
    diag.admin_file_ok = loadAdmins(adms, diag.invalid_admin_lines, err);
    diag.emergency_file_ok = loadEmergencyHistory(ems, diag.invalid_emergency_lines, err);
    diag.emergency_tokens_file_ok = loadEmergencyTokens(toks, diag.invalid_token_lines, err);
    diag.settings_file_ok = loadSettings(st, err);
    return diag;
}

} // namespace vridhamitra
