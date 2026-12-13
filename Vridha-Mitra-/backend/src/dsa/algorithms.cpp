#include "dsa/algorithms.hpp"

#include <algorithm>
#include <cctype>

namespace vridhamitra {
namespace dsa {

namespace {

std::string toLowerCopy(const std::string& s) {
    std::string out = s;
    for (size_t i = 0; i < out.size(); ++i) {
        out[i] = static_cast<char>(std::tolower(static_cast<unsigned char>(out[i])));
    }
    return out;
}

int statusRank(const std::string& status) {
    if (status == "active") return 3;
    if (status == "acknowledged") return 2;
    return 1; // resolved
}

bool compareEmergency(const EmergencyEventRecord& a,
                      const EmergencyEventRecord& b,
                      EmergencySortField field,
                      bool descending) {
    int cmp = 0;
    switch (field) {
        case EmergencySortField::PriorityAndTime: {
            int sa = statusRank(a.status);
            int sb = statusRank(b.status);
            if (sa != sb) {
                cmp = (sa < sb) ? -1 : 1;
                break;
            }
            int ra = severityRank(a.severity);
            int rb = severityRank(b.severity);
            if (ra != rb) {
                cmp = (ra < rb) ? -1 : 1;
                break;
            }
            if (a.scanned_at != b.scanned_at) {
                cmp = (a.scanned_at < b.scanned_at) ? -1 : 1;
                break;
            }
            cmp = (a.event_id < b.event_id) ? -1 : (a.event_id > b.event_id ? 1 : 0);
            break;
        }
        case EmergencySortField::Timestamp: {
            if (a.scanned_at != b.scanned_at) {
                cmp = (a.scanned_at < b.scanned_at) ? -1 : 1;
            } else {
                cmp = (a.event_id < b.event_id) ? -1 : (a.event_id > b.event_id ? 1 : 0);
            }
            break;
        }
        case EmergencySortField::Status: {
            int sa = statusRank(a.status);
            int sb = statusRank(b.status);
            if (sa != sb) {
                cmp = (sa < sb) ? -1 : 1;
            } else if (a.scanned_at != b.scanned_at) {
                cmp = (a.scanned_at < b.scanned_at) ? -1 : 1;
            }
            break;
        }
    }
    return descending ? (cmp >= 0) : (cmp <= 0);
}

bool compareVeterans(const VeteranSummaryRecord& a,
                     const VeteranSummaryRecord& b,
                     VeteranSortField field,
                     bool descending) {
    int cmp = 0;
    switch (field) {
        case VeteranSortField::UserId:
            cmp = (a.user_id < b.user_id) ? -1 : (a.user_id > b.user_id ? 1 : 0);
            break;
        case VeteranSortField::Age:
            cmp = (a.age < b.age) ? -1 : (a.age > b.age ? 1 : 0);
            break;
        case VeteranSortField::Email: {
            std::string ea = toLowerCopy(a.email);
            std::string eb = toLowerCopy(b.email);
            cmp = (ea < eb) ? -1 : (ea > eb ? 1 : 0);
            break;
        }
        case VeteranSortField::Name: {
            std::string na = toLowerCopy(a.first_name + " " + a.last_name);
            std::string nb = toLowerCopy(b.first_name + " " + b.last_name);
            cmp = (na < nb) ? -1 : (na > nb ? 1 : 0);
            break;
        }
    }
    return descending ? (cmp >= 0) : (cmp <= 0);
}

template <typename T, typename Comparator>
void mergeSortRange(std::vector<T>& arr,
                    std::vector<T>& temp,
                    size_t left,
                    size_t right,
                    Comparator comp) {
    if (right - left <= 1) return;
    size_t mid = left + (right - left) / 2;
    mergeSortRange(arr, temp, left, mid, comp);
    mergeSortRange(arr, temp, mid, right, comp);

    size_t i = left;
    size_t j = mid;
    size_t k = left;
    while (i < mid && j < right) {
        if (comp(arr[i], arr[j])) {
            temp[k++] = arr[i++];
        } else {
            temp[k++] = arr[j++];
        }
    }
    while (i < mid) temp[k++] = arr[i++];
    while (j < right) temp[k++] = arr[j++];

    for (size_t idx = left; idx < right; ++idx) {
        arr[idx] = temp[idx];
    }
}

} // namespace

int severityRank(const std::string& severity) {
    if (severity == "critical") return 3;
    if (severity == "high") return 2;
    return 1;
}

void mergeSortEmergencyEvents(std::vector<EmergencyEventRecord>& items,
                              EmergencySortField field,
                              bool descending) {
    if (items.size() <= 1) return;
    std::vector<EmergencyEventRecord> temp(items.size());
    mergeSortRange(items, temp, 0, items.size(),
                   [field, descending](const EmergencyEventRecord& a, const EmergencyEventRecord& b) {
                       return compareEmergency(a, b, field, descending);
                   });
}

void mergeSortVeterans(std::vector<VeteranSummaryRecord>& items,
                       VeteranSortField field,
                       bool descending) {
    if (items.size() <= 1) return;
    std::vector<VeteranSummaryRecord> temp(items.size());
    mergeSortRange(items, temp, 0, items.size(),
                   [field, descending](const VeteranSummaryRecord& a, const VeteranSummaryRecord& b) {
                       return compareVeterans(a, b, field, descending);
                   });
}

BinarySearchResult binarySearchVeteranById(const std::vector<VeteranSummaryRecord>& sortedById,
                                           int targetUserId) {
    BinarySearchResult result;
    int low = 0;
    int high = static_cast<int>(sortedById.size()) - 1;

    while (low <= high) {
        int mid = low + (high - low) / 2;
        ++result.comparisons;
        if (sortedById[mid].user_id == targetUserId) {
            result.found = true;
            result.index = mid;
            result.record = sortedById[mid];
            return result;
        }
        if (sortedById[mid].user_id < targetUserId) {
            low = mid + 1;
        } else {
            high = mid - 1;
        }
    }
    return result;
}

BinarySearchResult binarySearchVeteranByEmail(const std::vector<VeteranSummaryRecord>& sortedByEmail,
                                              const std::string& targetEmail) {
    BinarySearchResult result;
    std::string targetLower = toLowerCopy(targetEmail);
    int low = 0;
    int high = static_cast<int>(sortedByEmail.size()) - 1;

    while (low <= high) {
        int mid = low + (high - low) / 2;
        ++result.comparisons;
        std::string midEmail = toLowerCopy(sortedByEmail[mid].email);
        if (midEmail == targetLower) {
            result.found = true;
            result.index = mid;
            result.record = sortedByEmail[mid];
            return result;
        }
        if (midEmail < targetLower) {
            low = mid + 1;
        } else {
            high = mid - 1;
        }
    }
    return result;
}

} // namespace dsa
} // namespace vridhamitra
