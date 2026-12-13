#ifndef VRIDHAMITRA_DSA_STACK_HPP
#define VRIDHAMITRA_DSA_STACK_HPP

#include <string>
#include <vector>

#include "platform_sync.hpp"

namespace vridhamitra {
namespace dsa {

// Represents a recent administrative/dashboard action.
// Only safe reversible administrative metadata actions (like caretaker assignment
// or NFC status toggle) are marked reversible=true; SOS records are never deleted by undo.
struct ActionHistoryEntry {
    std::string action_type;   // e.g. "assign_caretaker", "nfc_status_change", "qr_regenerate", "sos_acknowledge"
    std::string summary;
    int actor_user_id = 0;
    int target_veteran_id = 0;
    int related_id = 0;
    std::string previous_value;
    std::string new_value;
    std::string timestamp;
    bool reversible = false;
};

// Bounded LIFO Stack (array/vector backed) for recent administrative action history
// and controlled undo of reversible operations. O(1) push, pop, and peek.
class AdminActionStack {
public:
    explicit AdminActionStack(size_t maxCapacity = 50);

    void push(const ActionHistoryEntry& entry);
    bool pop(ActionHistoryEntry& outEntry);
    bool peek(ActionHistoryEntry& outEntry) const;

    std::vector<ActionHistoryEntry> recentEntries() const;
    size_t size() const;
    bool empty() const;
    void clear();

private:
    std::vector<ActionHistoryEntry> stack_;
    size_t max_capacity_;
    mutable PlatformMutex mutex_;
};

} // namespace dsa
} // namespace vridhamitra

#endif // VRIDHAMITRA_DSA_STACK_HPP
