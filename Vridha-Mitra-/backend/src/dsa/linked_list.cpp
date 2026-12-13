#include "dsa/linked_list.hpp"

namespace vridhamitra {
namespace dsa {

EmergencyHistoryList::EmergencyHistoryList()
    : head_(nullptr), tail_(nullptr), count_(0) {}

EmergencyHistoryList::~EmergencyHistoryList() {
    clear();
}

void EmergencyHistoryList::insertAtHead(const EmergencyEventRecord& rec) {
    EmergencyEventNode* node = new EmergencyEventNode(rec);
    node->next = head_;
    head_ = node;
    if (tail_ == nullptr) {
        tail_ = node;
    }
    ++count_;
}

void EmergencyHistoryList::insertAtTail(const EmergencyEventRecord& rec) {
    EmergencyEventNode* node = new EmergencyEventNode(rec);
    if (tail_ == nullptr) {
        head_ = node;
        tail_ = node;
    } else {
        tail_->next = node;
        tail_ = node;
    }
    ++count_;
}

const EmergencyEventRecord* EmergencyHistoryList::searchByEventId(int eventId) const {
    EmergencyEventNode* curr = head_;
    while (curr != nullptr) {
        if (curr->data.event_id == eventId) {
            return &(curr->data);
        }
        curr = curr->next;
    }
    return nullptr;
}

std::vector<EmergencyEventRecord> EmergencyHistoryList::searchByStatus(const std::string& status) const {
    std::vector<EmergencyEventRecord> matches;
    EmergencyEventNode* curr = head_;
    while (curr != nullptr) {
        if (curr->data.status == status) {
            matches.push_back(curr->data);
        }
        curr = curr->next;
    }
    return matches;
}

bool EmergencyHistoryList::removeByEventId(int eventId) {
    EmergencyEventNode* curr = head_;
    EmergencyEventNode* prev = nullptr;

    while (curr != nullptr) {
        if (curr->data.event_id == eventId) {
            if (prev == nullptr) {
                head_ = curr->next;
            } else {
                prev->next = curr->next;
            }
            if (curr == tail_) {
                tail_ = prev;
            }
            delete curr;
            --count_;
            return true;
        }
        prev = curr;
        curr = curr->next;
    }
    return false;
}

std::vector<EmergencyEventRecord> EmergencyHistoryList::toVector() const {
    std::vector<EmergencyEventRecord> items;
    items.reserve(count_);
    EmergencyEventNode* curr = head_;
    while (curr != nullptr) {
        items.push_back(curr->data);
        curr = curr->next;
    }
    return items;
}

void EmergencyHistoryList::clear() {
    EmergencyEventNode* curr = head_;
    while (curr != nullptr) {
        EmergencyEventNode* nextNode = curr->next;
        delete curr;
        curr = nextNode;
    }
    head_ = nullptr;
    tail_ = nullptr;
    count_ = 0;
}

} // namespace dsa
} // namespace vridhamitra
