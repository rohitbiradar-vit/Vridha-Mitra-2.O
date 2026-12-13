#include "dashboard_manager.hpp"

#include <algorithm>
#include <ctime>
#include <map>
#include <set>

namespace vridhamitra {

namespace {

bool isWithinLastNDays(const std::string& timestamp, int days) {
    if (timestamp.size() < 10) return false;
    int y = std::atoi(timestamp.substr(0, 4).c_str());
    int m = std::atoi(timestamp.substr(5, 2).c_str());
    int d = std::atoi(timestamp.substr(8, 2).c_str());
    if (y < 1970 || m < 1 || m > 12 || d < 1 || d > 31) return false;

    std::tm tmVal = {};
    tmVal.tm_year = y - 1900;
    tmVal.tm_mon = m - 1;
    tmVal.tm_mday = d;
    std::time_t recTime = std::mktime(&tmVal);
    if (recTime == static_cast<std::time_t>(-1)) return false;

    std::time_t now = std::time(nullptr);
    double diffDays = std::difftime(now, recTime) / 86400.0;
    return diffDays >= -1.0 && diffDays <= static_cast<double>(days);
}

} // namespace

DashboardManager::DashboardManager(FileManager& fileManager,
                                   VeteranManager& veteranManager,
                                   FamilyManager& familyManager)
    : file_manager_(fileManager),
      veteran_manager_(veteranManager),
      family_manager_(familyManager) {}

bool DashboardManager::computeOverviewStats(DashboardOverviewStats& outStats, std::string& error) const {
    outStats = DashboardOverviewStats();

    std::vector<Veteran> veterans;
    if (!veteran_manager_.getAllVeterans(veterans, error)) return false;

    std::vector<FamilyMember> members;
    if (!family_manager_.getAllFamilyMembers(members, error)) return false;

    std::vector<EmergencyHistoryRecord> emerg;
    int invalidEm = 0;
    if (!file_manager_.loadEmergencyHistory(emerg, invalidEm, error)) return false;

    std::set<int> vetsWithFamily;
    for (size_t i = 0; i < members.size(); ++i) {
        vetsWithFamily.insert(members[i].getVeteranId());
    }

    outStats.total_veterans = static_cast<int>(veterans.size());
    outStats.total_family_members = static_cast<int>(members.size());
    outStats.emergency_history_count = static_cast<int>(emerg.size());

    for (size_t i = 0; i < veterans.size(); ++i) {
        const Veteran& v = veterans[i];
        if (v.isActive()) ++outStats.active_veterans;
        if (vetsWithFamily.count(v.getId()) > 0) ++outStats.veterans_with_family;
        if (v.hasLocationInfo()) ++outStats.veterans_with_location;
        if (v.hasCoordinates()) ++outStats.veterans_with_coordinates;
        if (isWithinLastNDays(v.getCreatedAt(), 7)) ++outStats.recent_registrations;
    }

    return true;
}

bool DashboardManager::computeChartsData(DashboardChartsData& outCharts, std::string& error) const {
    outCharts = DashboardChartsData();

    std::vector<Veteran> veterans;
    if (!veteran_manager_.getAllVeterans(veterans, error)) return false;

    std::vector<FamilyMember> members;
    if (!family_manager_.getAllFamilyMembers(members, error)) return false;

    std::vector<EmergencyHistoryRecord> emerg;
    int invalidEm = 0;
    if (!file_manager_.loadEmergencyHistory(emerg, invalidEm, error)) return false;

    std::set<int> vetsWithFamily;
    for (size_t i = 0; i < members.size(); ++i) {
        vetsWithFamily.insert(members[i].getVeteranId());
    }

    std::map<std::string, int> regByDate;
    std::map<std::string, int> bloodCounts;
    std::map<std::string, int> ageBuckets;
    ageBuckets["Under 60"] = 0;
    ageBuckets["60-69"] = 0;
    ageBuckets["70-79"] = 0;
    ageBuckets["80-89"] = 0;
    ageBuckets["90+"] = 0;

    for (size_t i = 0; i < veterans.size(); ++i) {
        const Veteran& v = veterans[i];
        std::string dateKey = v.getCreatedAt().size() >= 10 ? v.getCreatedAt().substr(0, 10) : "Unknown";
        regByDate[dateKey]++;

        std::string bg = v.getBloodGroup().empty() ? "Unknown" : v.getBloodGroup();
        bloodCounts[bg]++;

        int age = v.getAge();
        if (age < 60) ageBuckets["Under 60"]++;
        else if (age < 70) ageBuckets["60-69"]++;
        else if (age < 80) ageBuckets["70-79"]++;
        else if (age < 90) ageBuckets["80-89"]++;
        else ageBuckets["90+"]++;

        if (vetsWithFamily.count(v.getId()) > 0) outCharts.with_family_count++;
        else outCharts.without_family_count++;
    }

    for (auto it = regByDate.begin(); it != regByDate.end(); ++it) {
        outCharts.registrations_over_time.push_back(LabelCount{it->first, it->second});
    }
    for (auto it = bloodCounts.begin(); it != bloodCounts.end(); ++it) {
        outCharts.blood_group_distribution.push_back(LabelCount{it->first, it->second});
    }

    const char* ageOrder[] = {"Under 60", "60-69", "70-79", "80-89", "90+"};
    if (!veterans.empty()) {
        for (int idx = 0; idx < 5; ++idx) {
            outCharts.age_group_distribution.push_back(LabelCount{ageOrder[idx], ageBuckets[ageOrder[idx]]});
        }
    }

    if (!emerg.empty()) {
        outCharts.has_emergency_data = true;
        std::map<std::string, int> emByStatus;
        for (size_t i = 0; i < emerg.size(); ++i) {
            std::string st = emerg[i].status.empty() ? "recorded" : emerg[i].status;
            emByStatus[st]++;
        }
        for (auto it = emByStatus.begin(); it != emByStatus.end(); ++it) {
            outCharts.emergency_status_summary.push_back(LabelCount{it->first, it->second});
        }
    }

    return true;
}

bool DashboardManager::getRecentActivity(int limit, std::vector<ActivityRecord>& outActivities, std::string& error) const {
    outActivities.clear();
    std::vector<ActivityRecord> all;
    if (!file_manager_.loadActivities(all, error)) return false;

    // Also include any emergency_history.txt entries as activity items if present
    std::vector<EmergencyHistoryRecord> emerg;
    int invalidEm = 0;
    if (file_manager_.loadEmergencyHistory(emerg, invalidEm, error)) {
        for (size_t i = 0; i < emerg.size(); ++i) {
            ActivityRecord act;
            act.timestamp = emerg[i].timestamp;
            act.action_type = "emergency_record";
            act.entity_type = "emergency";
            act.entity_id = emerg[i].veteran_code.empty() ? std::to_string(emerg[i].veteran_id) : emerg[i].veteran_code;
            act.summary = "Historical record: " + emerg[i].category + " for " + emerg[i].veteran_name + " (" + emerg[i].status + ")";
            all.push_back(act);
        }
    }

    // Fallback: if activity_log.txt is empty while veterans exist, derive registration events from veterans.txt
    if (all.empty()) {
        std::vector<Veteran> vets;
        if (veteran_manager_.getAllVeterans(vets, error)) {
            for (size_t i = 0; i < vets.size(); ++i) {
                ActivityRecord act;
                act.timestamp = vets[i].getCreatedAt();
                act.action_type = "veteran_registered";
                act.entity_type = "veteran";
                act.entity_id = vets[i].getVeteranCode();
                act.summary = "Registered veteran " + vets[i].getFullName() + " (" + vets[i].getVeteranCode() + ")";
                all.push_back(act);
            }
        }
    }

    std::sort(all.begin(), all.end(), [](const ActivityRecord& a, const ActivityRecord& b) {
        return a.timestamp > b.timestamp;
    });

    if (limit > 0 && static_cast<int>(all.size()) > limit) {
        all.resize(static_cast<size_t>(limit));
    }
    outActivities = all;
    return true;
}

bool DashboardManager::getVeteranLocations(std::vector<VeteranLocationMarker>& outMarkers, std::string& error) const {
    outMarkers.clear();

    std::vector<Veteran> veterans;
    if (!veteran_manager_.getAllVeterans(veterans, error)) return false;

    std::vector<FamilyMember> members;
    if (!family_manager_.getAllFamilyMembers(members, error)) return false;

    for (size_t i = 0; i < veterans.size(); ++i) {
        const Veteran& v = veterans[i];
        VeteranLocationMarker m;
        m.veteran_id = v.getId();
        m.veteran_code = v.getVeteranCode();
        m.full_name = v.getFullName();
        m.age = v.getAge();
        m.blood_group = v.getBloodGroup();
        m.address = v.getAddress();
        m.city = v.getCity();
        m.state = v.getState();
        m.postal_code = v.getPostalCode();
        m.has_coordinates = v.hasCoordinates();
        m.latitude = v.getLatitude();
        m.longitude = v.getLongitude();
        m.is_active = v.isActive();

        for (size_t j = 0; j < members.size(); ++j) {
            if (members[j].getVeteranId() == v.getId()) {
                ++m.family_count;
                if (m.primary_contact_name.empty() || members[j].isPrimary()) {
                    m.primary_contact_name = members[j].getFullName() + " (" + members[j].getRelationship() + ")";
                    m.primary_contact_mobile = members[j].getMobile();
                }
            }
        }
        outMarkers.push_back(m);
    }
    return true;
}

bool DashboardManager::getEmergencyHistory(std::vector<EmergencyHistoryRecord>& outRecords, std::string& error) const {
    int invalidLines = 0;
    return file_manager_.loadEmergencyHistory(outRecords, invalidLines, error);
}

} // namespace vridhamitra
