package io.github.xiaotong6666.fusehide.config;

import static org.junit.Assert.assertFalse;
import static org.junit.Assert.assertTrue;

import android.content.pm.ApplicationInfo;
import org.junit.Test;

/**
 * A device's MediaProvider uses one of the two names; any app can install under the other one. The
 * hide config, reload tokens and status replies must only go to (and be taken from) a system
 * package: an APEX-delivered or updated MediaProvider is one, a sideloaded app is not.
 */
public class MediaPackagesTest {
    private static final String GOOGLE = HideConfigStore.PACKAGE_MEDIA_GOOGLE;
    private static final String AOSP = HideConfigStore.PACKAGE_MEDIA;

    @Test
    public void systemMediaProviderIsTrusted() {
        assertTrue(MediaPackages.isTrusted(AOSP, ApplicationInfo.FLAG_SYSTEM));
        assertTrue(MediaPackages.isTrusted(
                GOOGLE, ApplicationInfo.FLAG_SYSTEM | ApplicationInfo.FLAG_UPDATED_SYSTEM_APP));
    }

    @Test
    public void userAppUnderMediaProviderNameIsNotTrusted() {
        assertFalse(MediaPackages.isTrusted(GOOGLE, 0));
        assertFalse(MediaPackages.isTrusted(AOSP, ApplicationInfo.FLAG_UPDATED_SYSTEM_APP));
    }

    @Test
    public void missingOrOtherPackageIsNotTrusted() {
        assertFalse(MediaPackages.isTrusted(AOSP, null));
        assertFalse(MediaPackages.isTrusted(null, ApplicationInfo.FLAG_SYSTEM));
        assertFalse(MediaPackages.isTrusted("com.example.other", ApplicationInfo.FLAG_SYSTEM));
    }
}
