// A rename that moves a hidden target re-plans the tracked inodes on a SerialWorker: the re-plan
// can wait on a full invalidation queue, and the rename's FUSE thread must reply first. Post hands
// the task to another thread and returns without waiting for it; tasks run one at a time, in order.
#include "check.hpp"
#include "fusehide/core/serial_worker.hpp"

#include <grp.h>
#include <pthread.h>
#include <sys/resource.h>
#include <sys/wait.h>
#include <unistd.h>

#include <chrono>
#include <cstdio>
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
// MediaProvider. When no thread can start (a process limit of 0 here), Post runs the task on the
// posting thread before it returns, and a later Post starts a worker again. Runs in a child
// process, so the limit and a uid change stay out of the other tests. The kernel does not apply
// the process limit to root: run as root, the child first drops to an unprivileged uid. A child
// that cannot refuse a thread fails the case instead of passing without testing anything.
namespace {
void PostWithoutThreads(int* hosttest_failures) {
    if (geteuid() == 0) {
        constexpr uid_t kNobody = 65534;
        const bool dropped = setgroups(0, nullptr) == 0 &&
                             setresgid(kNobody, kNobody, kNobody) == 0 &&
                             setresuid(kNobody, kNobody, kNobody) == 0;
        CHECK(dropped);
        if (!dropped)
            return;
    }
    rlimit saved{};
    const bool read = getrlimit(RLIMIT_NPROC, &saved) == 0;
    CHECK(read);
    if (!read)
        return;
    rlimit low = saved;
    low.rlim_cur = 0;
    const bool lowered = setrlimit(RLIMIT_NPROC, &low) == 0;
    CHECK(lowered);
    if (!lowered)
        return;
    pthread_t probe;
    const bool refused =
        pthread_create(&probe, nullptr, [](void*) -> void* { return nullptr; }, nullptr) != 0;
    CHECK(refused);
    if (!refused) {
        pthread_join(probe, nullptr);
        return;
    }
    auto* worker = new SerialWorker();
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
}  // namespace

TEST(a_task_runs_on_the_posting_thread_when_no_thread_can_start) {
    std::fflush(stdout);
    const pid_t child = fork();
    CHECK(child >= 0);
    if (child < 0)
        return;
    if (child == 0) {
        int failures = 0;
        PostWithoutThreads(&failures);
        std::fflush(stdout);
        _exit(failures == 0 ? 0 : 1);
    }
    int status = 0;
    CHECK(waitpid(child, &status, 0) == child);
    CHECK(WIFEXITED(status) && WEXITSTATUS(status) == 0);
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
