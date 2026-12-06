package io.github.xiaotong6666.fusehide.runtime;

import java.util.function.Consumer;

/**
 * Registration of the content observer a work profile's MediaProvider follows user 0's rules
 * with. Main looper only.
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
    private boolean registered;

    ObserverRegistration(Attempt attempt, Delayer delayer, Runnable onLateSuccess, Consumer<Throwable> logFailure) {
        this.attempt = attempt;
        this.delayer = delayer;
        this.onLateSuccess = onLateSuccess;
        this.logFailure = logFailure;
    }

    void start() {
        if (registered) return;
        try {
            attempt.register();
            registered = true;
        } catch (Throwable th) {
            logFailure.accept(th);
        }
    }
}
