package io.github.xiaotong6666.fusehide.runtime;

import static org.junit.Assert.assertEquals;
import static org.junit.Assert.assertNull;

import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.ContextWrapper;
import android.content.Intent;
import android.content.IntentFilter;
import android.os.Handler;
import java.util.ArrayList;
import java.util.List;
import org.junit.Test;

/**
 * MediaProvider's exported config receivers (reload, applied-config query, status) must only accept
 * broadcasts from senders holding FuseHide's signature permission: any app could otherwise send a
 * junk reload that supersedes a real one.
 */
public class ReceiverHelperTest {
    private static final String PERMISSION =
            io.github.xiaotong6666.fusehide.BuildConfig.APPLICATION_ID + ".permission.REFRESH_DEBUG_LOGGING";

    private static final class RecordingContext extends ContextWrapper {
        final List<String> permissions = new ArrayList<>();
        final List<Integer> flags = new ArrayList<>();

        RecordingContext() {
            super(null);
        }

        @Override
        public Intent registerReceiver(BroadcastReceiver receiver, IntentFilter filter, int f) {
            permissions.add(null);
            flags.add(f);
            return null;
        }

        @Override
        public Intent registerReceiver(
                BroadcastReceiver receiver, IntentFilter filter, String permission, Handler scheduler) {
            permissions.add(permission);
            flags.add(-1);
            return null;
        }

        @Override
        public Intent registerReceiver(
                BroadcastReceiver receiver, IntentFilter filter, String permission, Handler scheduler, int f) {
            permissions.add(permission);
            flags.add(f);
            return null;
        }
    }

    private static BroadcastReceiver receiver() {
        return new BroadcastReceiver() {
            @Override
            public void onReceive(Context context, Intent intent) {}
        };
    }

    @Test
    public void exportedReceiverRequiresSignaturePermissionOnApi33() {
        RecordingContext context = new RecordingContext();
        new ReceiverHelper(context, 33).register(receiver(), new IntentFilter("x"), true);
        assertEquals(1, context.permissions.size());
        assertEquals(PERMISSION, context.permissions.get(0));
        assertEquals(Context.RECEIVER_EXPORTED, (int) context.flags.get(0));
    }

    @Test
    public void exportedReceiverRequiresSignaturePermissionBeforeApi33() {
        RecordingContext context = new RecordingContext();
        new ReceiverHelper(context, 31).register(receiver(), new IntentFilter("x"), true);
        assertEquals(1, context.permissions.size());
        assertEquals(PERMISSION, context.permissions.get(0));
    }

    @Test
    public void exportedReceiverWithItsOwnPermissionRequiresThatPermission() {
        String control =
                io.github.xiaotong6666.fusehide.BuildConfig.APPLICATION_ID + ".permission.CONTROL_MEDIA_PROVIDER";
        for (int sdk : new int[] {31, 33}) {
            RecordingContext context = new RecordingContext();
            new ReceiverHelper(context, sdk).registerExported(receiver(), new IntentFilter("x"), control);
            assertEquals(1, context.permissions.size());
            assertEquals(control, context.permissions.get(0));
        }
    }

    @Test(expected = NullPointerException.class)
    public void exportedReceiverWithoutAPermissionIsRefused() {
        new ReceiverHelper(new RecordingContext(), 33).registerExported(receiver(), new IntentFilter("x"), null);
    }

    @Test
    public void notExportedReceiverHasNoSenderPermissionOnApi33() {
        RecordingContext context = new RecordingContext();
        new ReceiverHelper(context, 33).register(receiver(), new IntentFilter("x"), false);
        assertEquals(1, context.permissions.size());
        assertNull(context.permissions.get(0));
        assertEquals(Context.RECEIVER_NOT_EXPORTED, (int) context.flags.get(0));
    }
}
