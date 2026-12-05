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

import android.content.Context
import android.content.pm.PackageInfo
import android.content.pm.PackageManager
import java.io.File

/**
 * MediaProvider-side check of the FuseHide app's signing certificate (CompanionPin).
 *
 * Android keeps one APK, and so one signer set, per package name for every user, so the digest
 * read here holds for user 0's install that a profile's MediaProvider reads rules from as well as
 * for the own user's. The pin lives in MediaProvider's device-protected files directory, which the
 * app cannot write. A refused app is treated as an absent one: nothing is read from it or sent to
 * it. This check logs nothing; callers log only what they log for an absent app.
 */
object CompanionTrust {
    const val PIN_FILE_NAME: String = "fusehide_companion_cert"

    // PackageManager.MATCH_ANY_USER (hidden constant); needs INTERACT_ACROSS_USERS, which
    // MediaProvider holds. Finds the app when it is installed only in another user (user 0).
    private const val MATCH_ANY_USER = 0x00400000

    /** Whether MediaProvider may read from and report to the installed FuseHide app. */
    @JvmStatic
    fun isTrusted(context: Context): Boolean = try {
        val pinDir = context.createDeviceProtectedStorageContext().filesDir
        CompanionPin.check(File(pinDir, PIN_FILE_NAME).toPath(), currentDigest(context.packageManager))
    } catch (_: Throwable) {
        false
    }

    private fun currentDigest(packageManager: PackageManager): String? {
        val info = packageInfo(packageManager, 0) ?: packageInfo(packageManager, MATCH_ANY_USER) ?: return null
        val signers = info.signingInfo?.apkContentsSigners ?: return null
        return CompanionPin.digestOf(signers.map { it.toByteArray() })
    }

    @Suppress("DEPRECATION")
    private fun packageInfo(packageManager: PackageManager, extraFlags: Int): PackageInfo? = try {
        packageManager.getPackageInfo(HideConfigStore.APP_PACKAGE, PackageManager.GET_SIGNING_CERTIFICATES or extraFlags)
    } catch (_: PackageManager.NameNotFoundException) {
        null
    }
}
