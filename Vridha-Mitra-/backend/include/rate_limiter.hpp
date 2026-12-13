#ifndef VRIDHAMITRA_RATE_LIMITER_HPP
#define VRIDHAMITRA_RATE_LIMITER_HPP

#include <ctime>
#include <deque>
#include <string>
#include <unordered_map>

#include "platform_sync.hpp"

namespace vridhamitra {

// Thread-safe sliding-window rate limiter for public emergency identification endpoints.
class RateLimiter {
public:
    RateLimiter(size_t maxRequests = 30, int windowSeconds = 60)
        : max_requests_(maxRequests), window_seconds_(windowSeconds) {}

    bool allow(const std::string& key, int& retryAfterSeconds) {
        LockGuard lock(mutex_);
        long long now = static_cast<long long>(std::time(nullptr));
        std::deque<long long>& q = buckets_[key];

        while (!q.empty() && (now - q.front()) >= window_seconds_) {
            q.pop_front();
        }

        if (q.size() >= max_requests_) {
            long long oldest = q.front();
            retryAfterSeconds = static_cast<int>(window_seconds_ - (now - oldest));
            if (retryAfterSeconds < 1) retryAfterSeconds = 1;
            return false;
        }

        q.push_back(now);
        retryAfterSeconds = 0;
        return true;
    }

    void reset() {
        LockGuard lock(mutex_);
        buckets_.clear();
    }

private:
    size_t max_requests_;
    int window_seconds_;
    std::unordered_map<std::string, std::deque<long long>> buckets_;
    PlatformMutex mutex_;
};

} // namespace vridhamitra

#endif // VRIDHAMITRA_RATE_LIMITER_HPP
