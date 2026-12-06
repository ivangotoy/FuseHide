package io.github.xiaotong6666.fusehide.runtime;

import static org.junit.Assert.assertEquals;

import java.util.ArrayDeque;
import java.util.ArrayList;
import java.util.List;
import java.util.Queue;
import org.junit.Test;

/**
 * A work profile's observer on user 0's rules cannot register while user 0 has no FuseHide app.
 * The registration is retried, with a growing delay, until it succeeds; it then re-reads the rules
 * once, as config retries may have run out in the meantime. The failure is logged once.
 */
public class ObserverRegistrationTest {
    private final Queue<Runnable> posted = new ArrayDeque<>();
    private final List<Long> delays = new ArrayList<>();
    private int attempts;
    private int failuresLeft;
    private int lateSuccesses;
    private int logged;

    private ObserverRegistration registration() {
        return new ObserverRegistration(
                () -> {
                    attempts++;
                    if (failuresLeft > 0) {
                        failuresLeft--;
                        throw new SecurityException("no provider");
                    }
                },
                (task, delayMs) -> {
                    posted.add(task);
                    delays.add(delayMs);
                },
                () -> lateSuccesses++,
                th -> logged++);
    }

    @Test
    public void aFailedRegistrationIsRetriedUntilItSucceedsThenRereadsOnce() {
        failuresLeft = 10;
        ObserverRegistration registration = registration();
        registration.start();
        while (!posted.isEmpty()) posted.poll().run();
        assertEquals(11, attempts);
        assertEquals(1, lateSuccesses);
        assertEquals(1, logged);
        assertEquals(10, delays.size());
        assertEquals(15_000L, (long) delays.get(0));
        assertEquals(30_000L, (long) delays.get(1));
        assertEquals(15L * 60_000L, (long) delays.get(9));
        registration.start();
        assertEquals(11, attempts);
    }

    @Test
    public void aStartWhileARetryWaitsAddsNoSecondRetry() {
        failuresLeft = 1;
        ObserverRegistration registration = registration();
        registration.start();
        registration.start();
        assertEquals(1, attempts);
        assertEquals(1, posted.size());
        posted.poll().run();
        assertEquals(2, attempts);
        assertEquals(1, lateSuccesses);
    }

    @Test
    public void aFirstTimeRegistrationRereadsNothing() {
        ObserverRegistration registration = registration();
        registration.start();
        assertEquals(1, attempts);
        assertEquals(0, lateSuccesses);
        assertEquals(0, posted.size());
    }
}
