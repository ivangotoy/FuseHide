package io.github.xiaotong6666.fusehide.runtime;

import static org.junit.Assert.assertEquals;

import java.util.ArrayDeque;
import java.util.Queue;
import org.junit.Test;

/**
 * A burst of content-observer changes refreshes the debug setting on one worker: a change while a
 * refresh is queued adds no work, and a change after the queued refresh started queues the next.
 */
public class CoalescingRunnerTest {
    @Test
    public void aBurstQueuesOneRun() {
        Queue<Runnable> submitted = new ArrayDeque<>();
        int[] runs = {0};
        CoalescingRunner runner = new CoalescingRunner(submitted::add, () -> runs[0]++);
        runner.request();
        runner.request();
        runner.request();
        assertEquals(1, submitted.size());
        submitted.remove().run();
        assertEquals(1, runs[0]);
    }

    @Test
    public void aChangeAfterTheQueuedRunStartedQueuesTheNext() {
        Queue<Runnable> submitted = new ArrayDeque<>();
        CoalescingRunner runner = new CoalescingRunner(submitted::add, () -> {});
        runner.request();
        submitted.remove().run();
        runner.request();
        assertEquals(1, submitted.size());
    }
}
