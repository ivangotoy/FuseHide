package io.github.xiaotong6666.fusehide.runtime;

import static org.junit.Assert.assertEquals;

import io.github.xiaotong6666.fusehide.config.HideConfigStore;
import java.util.Arrays;
import java.util.Collections;
import java.util.List;
import org.junit.Test;

/**
 * The app sends a restart request, which carries its acknowledgement, only to MediaProvider names
 * held by a system package (MediaPackages.broadcastTargets), never to an app installed under the
 * name the device's MediaProvider does not use.
 */
public class RestartTargetsTest {
    private static final String AOSP = HideConfigStore.PACKAGE_MEDIA;
    private static final String GOOGLE = HideConfigStore.PACKAGE_MEDIA_GOOGLE;

    @Test
    public void theHookedTrustedMediaProviderAloneIsTargeted() {
        assertEquals(List.of(GOOGLE), RestartRequest.targets(GOOGLE, Arrays.asList(GOOGLE, AOSP)));
    }

    @Test
    public void anUntrustedPackageUnderAMediaProviderNameIsNotTargeted() {
        assertEquals(List.of(AOSP), RestartRequest.targets(GOOGLE, List.of(AOSP)));
        assertEquals(Collections.emptyList(), RestartRequest.targets(AOSP, Collections.emptyList()));
    }

    @Test
    public void withoutAKnownHookedPackageEveryTrustedNameIsTargeted() {
        assertEquals(Arrays.asList(GOOGLE, AOSP), RestartRequest.targets(null, Arrays.asList(GOOGLE, AOSP)));
        assertEquals(List.of(AOSP), RestartRequest.targets("com.example.other", List.of(AOSP)));
    }
}
