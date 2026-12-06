package io.github.xiaotong6666.fusehide.runtime;

import static org.junit.Assert.assertEquals;

import android.content.ContextWrapper;
import android.os.Handler;
import org.junit.Test;

/**
 * One request runs and at most one waits. Every new request bumps the generation, so a waiting
 * request that is not the newest is superseded when it runs; the newest request must be the one
 * that waits, or its reload is lost once the config has loaded (no retry follows).
 */
public class ConfigReloadQueueTest {
    private static ConfigReloadHelper helperWithRunningRequest() {
        // The worker never runs anything: the first request stays the running one.
        ConfigReloadHelper helper =
                new ConfigReloadHelper(new ContextWrapper(null), new Handler(), command -> {}, context -> true);
        helper.requestReload("running");
        return helper;
    }

    @Test
    public void observedReloadWaitsInsteadOfAnOlderExplicitReload() {
        ConfigReloadHelper helper = helperWithRunningRequest();
        helper.requestReload("waiting");
        helper.requestObservedReload();
        assertEquals("observer", helper.waitingSource());
    }

    @Test
    public void explicitReloadWaitsInsteadOfAnOlderObservedReload() {
        ConfigReloadHelper helper = helperWithRunningRequest();
        helper.requestObservedReload();
        helper.requestReload("newest");
        assertEquals("explicit", helper.waitingSource());
    }
}
