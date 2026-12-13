#ifndef VRIDHAMITRA_DSA_QUEUE_HPP
#define VRIDHAMITRA_DSA_QUEUE_HPP

#include <string>
#include <vector>

#include "platform_sync.hpp"

namespace vridhamitra {
namespace dsa {

struct NotificationJobItem {
    int job_id = 0;
    int notification_id = 0;
    int event_id = 0;
    int recipient_user_id = 0;
    std::string channel = "dashboard"; // dashboard, webhook, email
    std::string payload_json;
    int attempts = 0;
    int max_attempts = 3;
};

struct QueueNode {
    NotificationJobItem job;
    QueueNode* next;

    explicit QueueNode(const NotificationJobItem& item)
        : job(item), next(nullptr) {}
};

// Thread-safe FIFO Linked Queue for pending emergency notification dispatch jobs.
// O(1) enqueue and O(1) dequeue, backed by MySQL notification_jobs for crash/restart durability.
class NotificationJobQueue {
public:
    NotificationJobQueue();
    ~NotificationJobQueue();

    NotificationJobQueue(const NotificationJobQueue&) = delete;
    NotificationJobQueue& operator=(const NotificationJobQueue&) = delete;

    void enqueue(const NotificationJobItem& job);
    bool dequeue(NotificationJobItem& outJob);
    bool peek(NotificationJobItem& outJob) const;
    bool containsJobId(int jobId) const;
    std::vector<NotificationJobItem> snapshot() const;

    size_t size() const;
    bool empty() const;
    void clear();

private:
    QueueNode* front_;
    QueueNode* rear_;
    size_t count_;
    mutable PlatformMutex mutex_;
};

} // namespace dsa
} // namespace vridhamitra

#endif // VRIDHAMITRA_DSA_QUEUE_HPP
