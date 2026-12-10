#pragma once

#include <condition_variable>
#include <deque>
#include <functional>
#include <mutex>
#include <thread>
#include <utility>
#include <vector>

namespace http {

template <typename Handle>
class ConnectionPool {
public:
    explicit ConnectionPool(std::function<void(Handle)> process) : process_(std::move(process)) {
        try {
            for (int i = 0; i < 6; ++i) workers_.emplace_back([this] { work(); });
        } catch (...) {
            stop();
            throw;
        }
    }

    ~ConnectionPool() { stop(); }

    bool enqueue(Handle handle) {
        {
            std::lock_guard<std::mutex> lock(mutex_);
            if (pending_.size() == 24) return false;
            pending_.push_back(handle);
        }
        ready_.notify_one();
        return true;
    }

private:
    void work() {
        while (true) {
            Handle handle;
            {
                std::unique_lock<std::mutex> lock(mutex_);
                ready_.wait(lock, [&] { return stopping_ || !pending_.empty(); });
                if (pending_.empty()) return;
                handle = pending_.front();
                pending_.pop_front();
            }
            process_(handle);
        }
    }

    void stop() {
        {
            std::lock_guard<std::mutex> lock(mutex_);
            stopping_ = true;
        }
        ready_.notify_all();
        for (auto& worker : workers_) worker.join();
    }

    std::function<void(Handle)> process_;
    std::mutex mutex_;
    std::condition_variable ready_;
    std::deque<Handle> pending_;
    std::vector<std::thread> workers_;
    bool stopping_ = false;
};

} // namespace http
