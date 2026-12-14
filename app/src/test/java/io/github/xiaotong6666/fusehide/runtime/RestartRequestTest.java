package io.github.xiaotong6666.fusehide.runtime;

import static org.junit.Assert.assertEquals;
import static org.junit.Assert.assertFalse;
import static org.junit.Assert.assertTrue;

import android.content.ContextWrapper;
import io.github.xiaotong6666.fusehide.config.CompanionTrust;
import org.junit.Test;

/**
 * A restart request ends MediaProvider only for the trusted FuseHide app (CompanionTrust) and only
 * after the app's acknowledgement was sent. Under JVM tests CompanionTrust finds no pin directory
 * and no package, so the app counts as untrusted.
 */
public class RestartRequestTest {
    private static final String APP = io.github.xiaotong6666.fusehide.BuildConfig.APPLICATION_ID;

    private int acks;
    private int terminations;

    private RestartRequest.Acknowledgement ack(String creator) {
        return new RestartRequest.Acknowledgement() {
            @Override
            public String creatorPackage() {
                return creator;
            }

            @Override
            public void send() {
                acks++;
            }
        };
    }

    @Test
    public void theTrustedAppIsAcknowledgedAndMediaProviderEnds() {
        assertTrue(
                RestartRequest.handle(new ContextWrapper(null), ack(APP), APP, context -> true, () -> terminations++));
        assertEquals(1, acks);
        assertEquals(1, terminations);
    }

    @Test
    public void anUntrustedAppGetsNoAcknowledgementAndEndsNothing() {
        assertFalse(RestartRequest.handle(
                new ContextWrapper(null), ack(APP), APP, CompanionTrust::isTrusted, () -> terminations++));
        assertEquals(0, acks);
        assertEquals(0, terminations);
    }

    @Test
    public void anAcknowledgementFromAnotherAppEndsNothing() {
        assertFalse(RestartRequest.handle(
                new ContextWrapper(null), ack("com.example.other"), APP, context -> true, () -> terminations++));
        assertFalse(RestartRequest.handle(new ContextWrapper(null), null, APP, context -> true, () -> terminations++));
        assertEquals(0, acks);
        assertEquals(0, terminations);
    }

    @Test
    public void aCancelledAcknowledgementEndsNothing() {
        RestartRequest.Acknowledgement cancelled = new RestartRequest.Acknowledgement() {
            @Override
            public String creatorPackage() {
                return APP;
            }

            @Override
            public void send() throws Exception {
                throw new Exception("cancelled");
            }
        };
        assertFalse(
                RestartRequest.handle(new ContextWrapper(null), cancelled, APP, context -> true, () -> terminations++));
        assertEquals(0, terminations);
    }
}
