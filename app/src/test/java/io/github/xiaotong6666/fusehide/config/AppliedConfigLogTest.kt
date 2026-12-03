package io.github.xiaotong6666.fusehide.config

import org.junit.Assert.assertFalse
import org.junit.Assert.assertTrue
import org.junit.Test

class AppliedConfigLogTest {
    private val config = HideConfig(
        enableHideAllRootEntries = false,
        hideAllRootEntriesExemptions = emptyList(),
        hiddenRootEntryNames = listOf("PrivateRootName"),
        hiddenRelativePaths = listOf("Download/PrivateRelative"),
        hiddenPackages = listOf("com.example.watcher"),
        packageRules = listOf(PackageHideRule("com.example.other", listOf("PerAppName"), emptyList())),
    )

    @Test
    fun ruleContentsStayOutOfLogcatWithoutDebugLogging() {
        val message = appliedConfigLogMessage(config, detailedDebugLogging = false)
        listOf("PrivateRootName", "Download/PrivateRelative", "com.example.watcher", "com.example.other", "PerAppName")
            .forEach { assertFalse("$it leaked: $message", message.contains(it)) }
    }

    @Test
    fun debugLoggingKeepsTheFullSnapshot() {
        assertTrue(appliedConfigLogMessage(config, detailedDebugLogging = true) == buildAppliedConfigSnapshot(config))
    }
}
