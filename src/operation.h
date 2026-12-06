#pragma once
#include "launch_flow.h"
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <mutex>

class Operation {
    std::atomic<bool> cancelled_{};
    std::mutex mutex_;
    std::condition_variable wake_;

public:
    bool Cancelled() const {
        return cancelled_.load();
    }

    void Cancel() {
        {
            std::lock_guard lock(mutex_);
            cancelled_.store(true);
        }
        wake_.notify_all();
    }

    void Check() const {
        if (Cancelled())
            throw launch::Cancelled();
    }

    void Pause(unsigned milliseconds) {
        std::unique_lock lock(mutex_);
        wake_.wait_for(lock, std::chrono::milliseconds(milliseconds), [&] {
            return Cancelled();
        });
        Check();
    }
};
