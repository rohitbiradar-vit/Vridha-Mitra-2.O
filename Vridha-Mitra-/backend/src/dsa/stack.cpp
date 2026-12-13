#include "dsa/stack.hpp"

namespace vridhamitra {
namespace dsa {

AdminActionStack::AdminActionStack(size_t maxCapacity)
    : max_capacity_(maxCapacity > 0 ? maxCapacity : 50) {}

void AdminActionStack::push(const ActionHistoryEntry& entry) {
    LockGuard lock(mutex_);
    if (stack_.size() >= max_capacity_) {
        stack_.erase(stack_.begin());
    }
    stack_.push_back(entry);
}

bool AdminActionStack::pop(ActionHistoryEntry& outEntry) {
    LockGuard lock(mutex_);
    if (stack_.empty()) {
        return false;
    }
    outEntry = stack_.back();
    stack_.pop_back();
    return true;
}

bool AdminActionStack::peek(ActionHistoryEntry& outEntry) const {
    LockGuard lock(mutex_);
    if (stack_.empty()) {
        return false;
    }
    outEntry = stack_.back();
    return true;
}

std::vector<ActionHistoryEntry> AdminActionStack::recentEntries() const {
    LockGuard lock(mutex_);
    std::vector<ActionHistoryEntry> res;
    res.reserve(stack_.size());
    for (auto it = stack_.rbegin(); it != stack_.rend(); ++it) {
        res.push_back(*it);
    }
    return res;
}

size_t AdminActionStack::size() const {
    LockGuard lock(mutex_);
    return stack_.size();
}

bool AdminActionStack::empty() const {
    LockGuard lock(mutex_);
    return stack_.empty();
}

void AdminActionStack::clear() {
    LockGuard lock(mutex_);
    stack_.clear();
}

} // namespace dsa
} // namespace vridhamitra
