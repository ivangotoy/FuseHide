package io.github.xiaotong6666.fusehide.runtime;

import android.content.Context;
import io.github.xiaotong6666.fusehide.util.Logger;
import java.util.function.Predicate;

/** The FuseHide app's request to restart MediaProvider, handled inside MediaProvider. */
final class RestartRequest {
    private static final Logger LOGGER = new Logger("Runtime");

    /** The app's restart_ack PendingIntent. */
    interface Acknowledgement {
        String creatorPackage();

        void send() throws Exception;
    }

    private RestartRequest() {}

    /**
     * Acknowledges the request and ends MediaProvider (it restarts on demand). An app MediaProvider
     * does not trust (CompanionTrust) is treated as absent: it gets no acknowledgement and ends
     * nothing. Returns whether MediaProvider was ended.
     */
    static boolean handle(
            Context app,
            Acknowledgement acknowledgement,
            String appPackage,
            Predicate<Context> trusted,
            Runnable terminate) {
        if (!trusted.test(app)) return false;
        if (acknowledgement == null || !appPackage.equals(acknowledgement.creatorPackage())) {
            LOGGER.w("ignore restart request without manager acknowledgement");
            return false;
        }
        try {
            acknowledgement.send();
        } catch (Exception e) {
            LOGGER.e("restart acknowledgement cancelled", e);
            return false;
        }
        LOGGER.i("restart requested by manager");
        terminate.run();
        return true;
    }
}
