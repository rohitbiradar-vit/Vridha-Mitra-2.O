#ifndef VRIDHAMITRA_DASHBOARD_MANAGER_HPP
#define VRIDHAMITRA_DASHBOARD_MANAGER_HPP

#include <map>
#include <string>
#include <utility>
#include <vector>

#include "family_manager.hpp"
#include "file_manager.hpp"
#include "veteran_manager.hpp"

namespace vridhamitra {

struct DashboardOverviewStats {
    int total_veterans = 0;
    int total_family_members = 0;
    int active_veterans = 0;
    int veterans_with_family = 0;
    int veterans_with_location = 0;
    int veterans_with_coordinates = 0;
    int recent_registrations = 0;
    int emergency_history_count = 0;
};

struct LabelCount {
    std::string label;
    int count = 0;
};

struct DashboardChartsData {
    std::vector<LabelCount> registrations_over_time;
    std::vector<LabelCount> blood_group_distribution;
    std::vector<LabelCount> age_group_distribution;
    int with_family_count = 0;
    int without_family_count = 0;
    bool has_emergency_data = false;
    std::vector<LabelCount> emergency_status_summary;
};

struct VeteranLocationMarker {
    int veteran_id = 0;
    std::string veteran_code;
    std::string full_name;
    int age = 0;
    std::string blood_group;
    std::string address;
    std::string city;
    std::string state;
    std::string postal_code;
    bool has_coordinates = false;
    double latitude = 0.0;
    double longitude = 0.0;
    bool is_active = true;
    int family_count = 0;
    std::string primary_contact_name;
    std::string primary_contact_mobile;
};

/**
 * @brief Computes real-time dashboard statistics, Chart.js datasets,
 * recent activity feeds, and veteran location markers exclusively from
 * file-based records (no hardcoded or invented data).
 */
class DashboardManager {
public:
    DashboardManager(FileManager& fileManager,
                     VeteranManager& veteranManager,
                     FamilyManager& familyManager);

    bool computeOverviewStats(DashboardOverviewStats& outStats, std::string& error) const;
    bool computeChartsData(DashboardChartsData& outCharts, std::string& error) const;
    bool getRecentActivity(int limit, std::vector<ActivityRecord>& outActivities, std::string& error) const;
    bool getVeteranLocations(std::vector<VeteranLocationMarker>& outMarkers, std::string& error) const;
    bool getEmergencyHistory(std::vector<EmergencyHistoryRecord>& outRecords, std::string& error) const;

private:
    FileManager& file_manager_;
    VeteranManager& veteran_manager_;
    FamilyManager& family_manager_;
};

} // namespace vridhamitra

#endif // VRIDHAMITRA_DASHBOARD_MANAGER_HPP
