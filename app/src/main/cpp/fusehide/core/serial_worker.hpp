// Copyright (C) 2026 XiaoTong6666
// SPDX-License-Identifier: Apache-2.0
//
// Runs posted tasks one at a time, in posting order, on one worker thread that starts when work
// arrives and exits when no task is left. Post does not wait for a task while a worker runs, so a
// FUSE request thread can hand off work that may block (an invalidation queue applying
// backpressure) before it replies. The worker is started with pthread_create: these libraries are
// built with -fno-exceptions, where a std::thread that cannot start aborts MediaProvider. When no
// thread can start, Post runs the queued tasks itself, so none is lost.
#pragma once

#include <pthread.h>

#include <deque>
#include <functional>
#include <mutex>
#include <utility>

namespace fusehide {

class SerialWorker {
   public:
    void Post(std::function<void()> task) {
        {
            std::lock_guard<std::mutex> lock(mutex_);
            tasks_.push_back(std::move(task));
            if (running_)
                return;
            running_ = true;
        }
        pthread_t thread;
        if (pthread_create(&thread, nullptr, &SerialWorker::Run, this) == 0) {
            pthread_detach(thread);
            return;
        }
        Drain();
    }

   private:
    static void* Run(void* self) {
        static_cast<SerialWorker*>(self)->Drain();
        return nullptr;
    }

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
