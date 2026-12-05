// A rename that moves a hidden target re-plans the tracked inodes on a SerialWorker: the re-plan
// can wait on a full invalidation queue, and the rename's FUSE thread must reply first. Post hands
// the task to another thread and returns without waiting for it; tasks run one at a time, in order.
#include "check.hpp"
#include "fusehide/core/serial_worker.hpp"

#include <pthread.h>
#include <sys/resource.h>

#include <chrono>
#include <condition_variable>
#include <mutex>
#include <thread>
#include <vector>

using namespace fusehide;

namespace {
struct Gate {
    std::mutex mutex;
    std::condition_variable cv;
    bool open = false;
    void Open() {
        std::lock_guard<std::mutex> lock(mutex);
        open = true;
        cv.notify_all();
    }
    bool WaitOpen() {
        std::unique_lock<std::mutex> lock(mutex);
        return cv.wait_for(lock, std::chrono::seconds(2), [&] { return open; });
    }
};
}  // namespace

TEST(post_returns_before_its_task_runs_on_another_thread) {
    static auto* worker = new SerialWorker();
    Gate posted;
    Gate done;
    std::thread::id ranOn;
    bool sawPost = false;
    worker->Post([&] {
        sawPost = posted.WaitOpen();
        ranOn = std::this_thread::get_id();
        done.Open();
    });
    posted.Open();
    CHECK(done.WaitOpen());
    CHECK(sawPost);
    CHECK(ranOn != std::this_thread::get_id());
}

// The native libraries are built with -fno-exceptions: a std::thread that cannot start would abort
// MediaProvider. When no thread can start (a lowered process limit here), Post runs the task on
// the posting thread before it returns, and a later Post starts a worker again.
TEST(a_task_runs_on_the_posting_thread_when_no_thread_can_start) {
    rlimit saved{};
    if (getrlimit(RLIMIT_NPROC, &saved) != 0)
        return;
    rlimit low = saved;
    low.rlim_cur = 1;
    if (setrlimit(RLIMIT_NPROC, &low) != 0)
        return;
    pthread_t probe;
    if (pthread_create(&probe, nullptr, [](void*) -> void* { return nullptr; }, nullptr) == 0) {
        // The limit is not enforced for this user (root): nothing to test here.
        pthread_join(probe, nullptr);
        setrlimit(RLIMIT_NPROC, &saved);
        return;
    }
    static auto* worker = new SerialWorker();
    bool ran = false;
    std::thread::id ranOn;
    worker->Post([&] {
        ran = true;
        ranOn = std::this_thread::get_id();
    });
    const bool ranBeforePostReturned = ran;
    setrlimit(RLIMIT_NPROC, &saved);
    CHECK(ranBeforePostReturned);
    CHECK(ranOn == std::this_thread::get_id());
    Gate done;
    std::thread::id laterOn;
    worker->Post([&] {
        laterOn = std::this_thread::get_id();
        done.Open();
    });
    CHECK(done.WaitOpen());
    CHECK(laterOn != std::this_thread::get_id());
}

TEST(tasks_run_one_at_a_time_in_posting_order) {
    static auto* worker = new SerialWorker();
    std::mutex mutex;
    std::vector<int> order;
    Gate done;
    for (int n = 0; n < 3; ++n) {
        worker->Post([&, n] {
            std::lock_guard<std::mutex> lock(mutex);
            order.push_back(n);
            if (n == 2)
                done.Open();
        });
    }
    CHECK(done.WaitOpen());
    std::lock_guard<std::mutex> lock(mutex);
    CHECK((order == std::vector<int>{0, 1, 2}));
}
