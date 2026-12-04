package io.github.xiaotong6666.fusehide.runtime;

import java.util.concurrent.Executor;
import java.util.concurrent.atomic.AtomicBoolean;

/**
 * Runs a task on a worker for a burst of requests: at most one run is queued, and a request while
 * one is queued is covered by it.
 */
final class CoalescingRunner {
    private final Executor worker;
    private final Runnable task;
    private final AtomicBoolean queued = new AtomicBoolean();

    CoalescingRunner(Executor worker, Runnable task) {
        this.worker = worker;
        this.task = task;
    }

    void request() {
        if (queued.getAndSet(true)) return;
        worker.execute(() -> {
            queued.set(false);
            task.run();
        });
    }
}
