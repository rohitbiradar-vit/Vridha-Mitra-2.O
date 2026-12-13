#ifndef VRIDHAMITRA_DSA_ALGORITHMS_HPP
#define VRIDHAMITRA_DSA_ALGORITHMS_HPP

#include <string>
#include <vector>

#include "dsa/linked_list.hpp"

namespace vridhamitra {
namespace dsa {

struct VeteranSummaryRecord {
    int user_id = 0;
    std::string first_name;
    std::string last_name;
    std::string email;
    std::string mobile;
    int age = 0;
    std::string gender;
    std::string blood_group;
    std::string emergency_contact;
    std::string state;
    std::string district;
    std::string city;
    std::string area;
    int caretaker_id = 0;
    std::string caretaker_name;
    std::string nfc_status;
    std::string nfc_tag_uid;
    std::string qr_status;
    std::string qr_token_prefix;
    std::string active_sos_status;
};

enum class EmergencySortField {
    PriorityAndTime,
    Timestamp,
    Status
};

enum class VeteranSortField {
    UserId,
    Name,
    Age,
    Email
};

struct BinarySearchResult {
    bool found = false;
    int index = -1;
    int comparisons = 0;
    VeteranSummaryRecord record;
};

// Returns integer priority weight: critical=3, high=2, medium=1
int severityRank(const std::string& severity);

// Custom Stable Merge Sort: O(n log n) worst-case time complexity, O(n) auxiliary space.
void mergeSortEmergencyEvents(std::vector<EmergencyEventRecord>& items,
                              EmergencySortField field,
                              bool descending = true);

void mergeSortVeterans(std::vector<VeteranSummaryRecord>& items,
                       VeteranSortField field,
                       bool descending = false);

// Custom Binary Search: O(log n) time complexity on Merge-Sorted veteran records.
BinarySearchResult binarySearchVeteranById(const std::vector<VeteranSummaryRecord>& sortedById,
                                           int targetUserId);

BinarySearchResult binarySearchVeteranByEmail(const std::vector<VeteranSummaryRecord>& sortedByEmail,
                                              const std::string& targetEmail);

} // namespace dsa
} // namespace vridhamitra

#endif // VRIDHAMITRA_DSA_ALGORITHMS_HPP
