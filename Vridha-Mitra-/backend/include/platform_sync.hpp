#ifndef VRIDHAMITRA_PLATFORM_SYNC_HPP
#define VRIDHAMITRA_PLATFORM_SYNC_HPP

#ifdef _WIN32
  #ifndef WIN32_LEAN_AND_MEAN
    #define WIN32_LEAN_AND_MEAN
  #endif
  #ifndef NOMINMAX
    #define NOMINMAX
  #endif
  #include <windows.h>
#else
  #include <pthread.h>
  #include <unistd.h>
#endif

namespace vridhamitra {

// Cross-platform mutex compatible with MinGW GCC 6.3.0 (win32 thread model) and POSIX.
class PlatformMutex {
public:
    PlatformMutex() {
#ifdef _WIN32
        InitializeCriticalSection(&cs_);
#else
        pthread_mutex_init(&mtx_, nullptr);
#endif
    }

    ~PlatformMutex() {
#ifdef _WIN32
        DeleteCriticalSection(&cs_);
#else
        pthread_mutex_destroy(&mtx_);
#endif
    }

    PlatformMutex(const PlatformMutex&) = delete;
    PlatformMutex& operator=(const PlatformMutex&) = delete;

    void lock() {
#ifdef _WIN32
        EnterCriticalSection(&cs_);
#else
        pthread_mutex_lock(&mtx_);
#endif
    }

    void unlock() {
#ifdef _WIN32
        LeaveCriticalSection(&cs_);
#else
        pthread_mutex_unlock(&mtx_);
#endif
    }

private:
#ifdef _WIN32
    CRITICAL_SECTION cs_;
#else
    pthread_mutex_t mtx_;
#endif
};

class LockGuard {
public:
    explicit LockGuard(PlatformMutex& m) : mutex_(m) { mutex_.lock(); }
    ~LockGuard() { mutex_.unlock(); }

    LockGuard(const LockGuard&) = delete;
    LockGuard& operator=(const LockGuard&) = delete;

private:
    PlatformMutex& mutex_;
};

inline void sleepMilliseconds(unsigned int ms) {
#ifdef _WIN32
    Sleep(ms);
#else
    usleep(ms * 1000);
#endif
}

} // namespace vridhamitra

#endif // VRIDHAMITRA_PLATFORM_SYNC_HPP
