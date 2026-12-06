package io.github.xiaotong6666.fusehide.runtime;

import java.util.function.Consumer;

/**
 * Registration of the content observer a work profile's MediaProvider follows user 0's rules
 * with. Main looper only. Android refuses it while user 0 has no FuseHide app, so a failed
 * registration is retried, 15 s after the first failure and then with the delay doubled up to
 * 15 min, without a limit on the count (one binder call per try). The first failure is logged,
 * later ones are not. A registration that succeeds after a failure runs onLateSuccess: the rules
 * may have changed unobserved, and the config retries may have run out.
 */
final class ObserverRegistration {
    interface Attempt {
        void register() throws Exception;
    }

    interface Delayer {
        void postDelayed(Runnable task, long delayMs);
    }

    private final Attempt attempt;
    private final Delayer delayer;
    private final Runnable onLateSuccess;
    private final Consumer<Throwable> logFailure;
    static final long FIRST_RETRY_DELAY_MS = 15_000L;
    static final long MAX_RETRY_DELAY_MS = 15L * 60_000L;

    private boolean registered;
    private boolean retryWaiting;
    private boolean failed;
    private long nextDelayMs = FIRST_RETRY_DELAY_MS;

    ObserverRegistration(Attempt attempt, Delayer delayer, Runnable onLateSuccess, Consumer<Throwable> logFailure) {
        this.attempt = attempt;
        this.delayer = delayer;
        this.onLateSuccess = onLateSuccess;
        this.logFailure = logFailure;
    }

    void start() {
        if (registered || retryWaiting) return;
        tryRegister();
    }

    private void tryRegister() {
        retryWaiting = false;
        try {
            attempt.register();
        } catch (Throwable th) {
            if (!failed) logFailure.accept(th);
            failed = true;
            retryWaiting = true;
            delayer.postDelayed(this::tryRegister, nextDelayMs);
            nextDelayMs = Math.min(nextDelayMs * 2, MAX_RETRY_DELAY_MS);
            return;
        }
        registered = true;
        if (failed) onLateSuccess.run();
    }
}
