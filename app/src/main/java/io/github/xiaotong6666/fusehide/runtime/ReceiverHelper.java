/*
 * Copyright (C) 2026 XiaoTong6666
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

package io.github.xiaotong6666.fusehide.runtime;

import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.IntentFilter;
import android.os.Build;
import androidx.core.content.ContextCompat;
import io.github.xiaotong6666.fusehide.util.Logger;
import java.util.ArrayList;
import java.util.List;
import java.util.Objects;

/** Tracks receiver registrations owned by one runtime start attempt. Main thread only. */
final class ReceiverHelper {
    private static final Logger LOGGER = new Logger("Runtime");

    static final String SENDER_PERMISSION =
            io.github.xiaotong6666.fusehide.BuildConfig.APPLICATION_ID + ".permission.REFRESH_DEBUG_LOGGING";

    private final Context context;
    private final int sdkInt;
    private final List<BroadcastReceiver> registered = new ArrayList<>();

    ReceiverHelper(Context context) {
        this(context, Build.VERSION.SDK_INT);
    }

    ReceiverHelper(Context context, int sdkInt) {
        this.context = context;
        this.sdkInt = sdkInt;
    }

    void register(BroadcastReceiver receiver, IntentFilter filter, boolean exported) {
        // Exported receivers (config reload, applied-config query, status) accept only senders
        // holding FuseHide's signature permission: the FuseHide app itself.
        register(receiver, filter, exported, exported ? SENDER_PERMISSION : null);
    }

    /** An exported receiver whose senders must hold senderPermission, a FuseHide signature permission. */
    void registerExported(BroadcastReceiver receiver, IntentFilter filter, String senderPermission) {
        register(receiver, filter, true, Objects.requireNonNull(senderPermission));
    }

    private void register(BroadcastReceiver receiver, IntentFilter filter, boolean exported, String senderPermission) {
        // Track the attempt before entering Android: registration may throw after
        // the local receiver dispatcher has already been allocated.
        registered.add(receiver);
        if (sdkInt >= 33) {
            context.registerReceiver(
                    receiver,
                    filter,
                    senderPermission,
                    null,
                    exported ? Context.RECEIVER_EXPORTED : Context.RECEIVER_NOT_EXPORTED);
        } else {
            ContextCompat.registerReceiver(
                    context,
                    receiver,
                    filter,
                    senderPermission,
                    null,
                    exported ? ContextCompat.RECEIVER_EXPORTED : ContextCompat.RECEIVER_NOT_EXPORTED);
        }
    }

    boolean rollback() {
        for (int i = registered.size() - 1; i >= 0; i--) {
            try {
                context.unregisterReceiver(registered.get(i));
                registered.remove(i);
            } catch (IllegalArgumentException notRegistered) {
                registered.remove(i);
            } catch (Throwable th) {
                LOGGER.e("receiver rollback failed", th);
            }
        }
        return registered.isEmpty();
    }
}
