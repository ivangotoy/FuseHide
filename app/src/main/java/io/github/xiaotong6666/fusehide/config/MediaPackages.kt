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

package io.github.xiaotong6666.fusehide.config

import android.content.pm.ApplicationInfo
import android.content.pm.PackageManager

/**
 * MediaProvider's package names, and which installed package FuseHide talks to under them. A device's
 * MediaProvider uses one name and any app can install under the other, so a name is trusted only for a
 * system package (PackageManager scans APEX and updated system packages as system).
 */
object MediaPackages {
    @JvmField
    val NAMES: List<String> = listOf(HideConfigStore.PACKAGE_MEDIA_GOOGLE, HideConfigStore.PACKAGE_MEDIA)

    /** applicationFlags: the installed package's ApplicationInfo.flags, null when it is not installed. */
    @JvmStatic
    fun isTrusted(packageName: String?, applicationFlags: Int?): Boolean = packageName in NAMES &&
        applicationFlags != null &&
        (applicationFlags and ApplicationInfo.FLAG_SYSTEM) != 0

    @JvmStatic
    fun isTrusted(packageManager: PackageManager, packageName: String?): Boolean {
        if (packageName == null || packageName !in NAMES) return false
        val flags = try {
            packageManager.getApplicationInfo(packageName, 0).flags
        } catch (_: PackageManager.NameNotFoundException) {
            null
        }
        return isTrusted(packageName, flags)
    }

    /** The names FuseHide sends MediaProvider broadcasts to. */
    @JvmStatic
    fun broadcastTargets(packageManager: PackageManager): List<String> = NAMES.filter { isTrusted(packageManager, it) }
}
