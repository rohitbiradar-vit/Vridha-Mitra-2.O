#ifndef VRIDHAMITRA_DSA_LINKED_LIST_HPP
#define VRIDHAMITRA_DSA_LINKED_LIST_HPP

#include <string>
#include <vector>

namespace vridhamitra {
namespace dsa {

struct EmergencyEventRecord {
    int event_id = 0;
    int veteran_id = 0;
    std::string veteran_name;
    std::string veteran_email;
    std::string blood_group;
    double latitude = 0.0;
    double longitude = 0.0;
    std::string status;         // active, acknowledged, resolved
    std::string trigger_source; // manual, nfc, qr
    std::string severity;       // critical, high, medium
    std::string category;
    std::string notes;
    std::string scanned_at;
    std::string acknowledged_at;
    std::string resolved_at;
};

struct EmergencyEventNode {
    EmergencyEventRecord data;
    EmergencyEventNode* next;

    explicit EmergencyEventNode(const EmergencyEventRecord& rec)
        : data(rec), next(nullptr) {}
};

// Singly Linked List for managing a veteran's chronological emergency event timeline.
// Supports O(1) head/tail insertion and O(n) linear traversal, search, and removal.
class EmergencyHistoryList {
public:
    EmergencyHistoryList();
    ~EmergencyHistoryList();

    EmergencyHistoryList(const EmergencyHistoryList&) = delete;
    EmergencyHistoryList& operator=(const EmergencyHistoryList&) = delete;

    void insertAtHead(const EmergencyEventRecord& rec);
    void insertAtTail(const EmergencyEventRecord& rec);

    const EmergencyEventRecord* searchByEventId(int eventId) const;
    std::vector<EmergencyEventRecord> searchByStatus(const std::string& status) const;
    bool removeByEventId(int eventId);

    std::vector<EmergencyEventRecord> toVector() const;
    size_t size() const { return count_; }
    bool empty() const { return head_ == nullptr; }
    void clear();

private:
    EmergencyEventNode* head_;
    EmergencyEventNode* tail_;
    size_t count_;
};

} // namespace dsa
} // namespace vridhamitra

#endif // VRIDHAMITRA_DSA_LINKED_LIST_HPP
