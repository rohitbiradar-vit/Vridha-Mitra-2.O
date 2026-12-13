#include "dsa/queue.hpp"

namespace vridhamitra {
namespace dsa {

NotificationJobQueue::NotificationJobQueue()
    : front_(nullptr), rear_(nullptr), count_(0) {}

NotificationJobQueue::~NotificationJobQueue() {
    clear();
}

void NotificationJobQueue::enqueue(const NotificationJobItem& job) {
    LockGuard lock(mutex_);
    QueueNode* node = new QueueNode(job);
    if (rear_ == nullptr) {
        front_ = node;
        rear_ = node;
    } else {
        rear_->next = node;
        rear_ = node;
    }
    ++count_;
}

bool NotificationJobQueue::dequeue(NotificationJobItem& outJob) {
    LockGuard lock(mutex_);
    if (front_ == nullptr) {
        return false;
    }
    QueueNode* temp = front_;
    outJob = temp->job;
    front_ = front_->next;
    if (front_ == nullptr) {
        rear_ = nullptr;
    }
    delete temp;
    --count_;
    return true;
}

bool NotificationJobQueue::peek(NotificationJobItem& outJob) const {
    LockGuard lock(mutex_);
    if (front_ == nullptr) {
        return false;
    }
    outJob = front_->job;
    return true;
}

bool NotificationJobQueue::containsJobId(int jobId) const {
    LockGuard lock(mutex_);
    QueueNode* curr = front_;
    while (curr != nullptr) {
        if (curr->job.job_id == jobId && jobId > 0) {
            return true;
        }
        curr = curr->next;
    }
    return false;
}

std::vector<NotificationJobItem> NotificationJobQueue::snapshot() const {
    LockGuard lock(mutex_);
    std::vector<NotificationJobItem> items;
    items.reserve(count_);
    QueueNode* curr = front_;
    while (curr != nullptr) {
        items.push_back(curr->job);
        curr = curr->next;
    }
    return items;
}

size_t NotificationJobQueue::size() const {
    LockGuard lock(mutex_);
    return count_;
}

bool NotificationJobQueue::empty() const {
    LockGuard lock(mutex_);
    return front_ == nullptr;
}

void NotificationJobQueue::clear() {
    LockGuard lock(mutex_);
    QueueNode* curr = front_;
    while (curr != nullptr) {
        QueueNode* nextNode = curr->next;
        delete curr;
        curr = nextNode;
    }
    front_ = nullptr;
    rear_ = nullptr;
    count_ = 0;
}

} // namespace dsa
} // namespace vridhamitra
