package io.github.xiaotong6666.fusehide.runtime;

import android.content.Context;
import io.github.xiaotong6666.fusehide.util.Logger;
import java.util.Collections;
import java.util.List;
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
     * The MediaProvider names a restart request goes to: the hooked one when it is a trusted name,
     * else every trusted name (the hook status may not have arrived yet). trustedNames: the names
     * MediaPackages.broadcastTargets returns; another app can install under the name a device's
     * MediaProvider does not use, and it gets nothing.
     */
    static List<String> targets(String hookedPackage, List<String> trustedNames) {
        if (hookedPackage != null && trustedNames.contains(hookedPackage)) {
            return Collections.singletonList(hookedPackage);
        }
        return trustedNames;
    }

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
