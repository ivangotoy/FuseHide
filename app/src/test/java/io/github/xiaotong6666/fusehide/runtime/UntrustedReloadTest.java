package io.github.xiaotong6666.fusehide.runtime;

import static org.junit.Assert.assertEquals;

import android.content.ContextWrapper;
import android.os.Handler;
import java.util.concurrent.atomic.AtomicInteger;
import org.junit.Test;

/**
 * A reload request is honoured only when MediaProvider trusts the installed app (CompanionTrust):
 * from any other sender it queues nothing, so it neither cuts short a running load nor logs a
 * result an absent app would not. Under JVM tests CompanionTrust finds no pin directory and no
 * package, so the app counts as untrusted.
 */
public class UntrustedReloadTest {
    @Test
    public void reloadRequestFromAnUntrustedAppQueuesNothing() {
        AtomicInteger queued = new AtomicInteger();
        ConfigReloadHelper helper =
                new ConfigReloadHelper(new ContextWrapper(null), new Handler(), command -> queued.incrementAndGet());
        helper.requestReload("token");
        assertEquals(0, queued.get());
    }

    @Test
    public void changeObservedFromAnUntrustedAppQueuesNothing() {
        AtomicInteger queued = new AtomicInteger();
        ConfigReloadHelper helper =
                new ConfigReloadHelper(new ContextWrapper(null), new Handler(), command -> queued.incrementAndGet());
        helper.requestObservedReload();
        assertEquals(0, queued.get());
    }
}
