package io.github.xiaotong6666.fusehide.debug;

import static org.junit.Assert.assertEquals;
import static org.junit.Assert.assertFalse;
import static org.junit.Assert.assertNull;
import static org.junit.Assert.assertTrue;

import org.junit.Test;

/**
 * The launcher activity is exported, so any app can send it a debug intent. Read-only probes are
 * harmless (the result only shows in FuseHide's own UI), but create/mkdir/rename/rmdir/unlink run
 * as FuseHide and must not reach FuseHide's private files or anything outside shared storage.
 */
public class PathDebugIntentTest {
    private static final PathDebugActions A = PathDebugActions.INSTANCE;
    private static final String PRIVATE = "/data/user/0/io.github.xiaotong6666.fusehide/shared_prefs/x.xml";
    private static final String SHARED = "/storage/emulated/0/Download/probe";

    private static int mode(String action) {
        Integer mode = A.intentActionMode(action);
        return mode == null ? -1 : mode;
    }

    @Test
    public void actionsMapToTheirModes() {
        assertEquals(0, mode("stat"));
        assertEquals(7, mode("move"));
        assertEquals(7, mode("rename"));
        assertEquals(9, mode("unlink"));
        assertNull(A.intentActionMode("chmod"));
    }

    @Test
    public void readOnlyProbesRunOnAnyPath() {
        for (String action : new String[] {"stat", "access", "list", "open", "getcon"}) {
            assertTrue(action, A.intentMayRun(mode(action), PRIVATE, ""));
        }
    }

    @Test
    public void mutationsRunInSharedStorage() {
        for (String action : new String[] {"create", "mkdir", "rmdir", "unlink"}) {
            assertTrue(action, A.intentMayRun(mode(action), SHARED, ""));
        }
        assertTrue(A.intentMayRun(mode("rename"), SHARED, "/storage/emulated/10/Download/moved"));
        assertTrue(A.intentMayRun(mode("unlink"), "/sdcard/Download/probe", ""));
    }

    @Test
    public void mutationsOutsideSharedStorageAreRefused() {
        for (String action : new String[] {"create", "mkdir", "rmdir", "unlink"}) {
            assertFalse(action, A.intentMayRun(mode(action), PRIVATE, ""));
        }
        assertFalse(A.intentMayRun(mode("unlink"), "/storage/emulated/0/../../../data/local/tmp/x", ""));
        assertFalse(A.intentMayRun(mode("unlink"), "/storage/emulated/0", ""));
        assertFalse(A.intentMayRun(mode("unlink"), "/storage/emulated/x/probe", ""));
        assertFalse(A.intentMayRun(mode("unlink"), "relative/probe", ""));
        assertFalse(A.intentMayRun(mode("rename"), SHARED, PRIVATE));
        assertFalse(A.intentMayRun(mode("rename"), PRIVATE, SHARED));
    }

    @Test
    public void escapedDotSegmentsAreRefused() {
        assertFalse(A.intentMayRun(mode("unlink"), "/storage/emulated/0/\\u002e\\u002e/\\u002e\\u002e/data/x", ""));
    }
}
