// Copyright (C) 2026 XiaoTong6666
// SPDX-License-Identifier: Apache-2.0
//
// Runs posted tasks one at a time, in posting order, on one worker thread that starts when work
// arrives and exits when no task is left. Post never waits for a task, so a FUSE request thread
// can hand off work that may block (an invalidation queue applying backpressure) before it
// replies.
#pragma once

#include <deque>
#include <functional>
#include <mutex>
#include <thread>
#include <utility>

namespace fusehide {

class SerialWorker {
   public:
    void Post(std::function<void()> task) {
        std::lock_guard<std::mutex> lock(mutex_);
        tasks_.push_back(std::move(task));
        if (running_)
            return;
        running_ = true;
        std::thread([this] { Drain(); }).detach();
    }

   private:
    void Drain() {
        for (;;) {
            std::function<void()> task;
            {
                std::lock_guard<std::mutex> lock(mutex_);
                if (tasks_.empty()) {
                    running_ = false;
                    return;
                }
                task = std::move(tasks_.front());
                tasks_.pop_front();
            }
            task();
        }
    }

    std::mutex mutex_;
    std::deque<std::function<void()>> tasks_;
    bool running_ = false;
};

}  // namespace fusehide
