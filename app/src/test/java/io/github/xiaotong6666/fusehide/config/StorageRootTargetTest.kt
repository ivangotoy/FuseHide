package io.github.xiaotong6666.fusehide.config

import io.github.xiaotong6666.fusehide.ui.adapter.updatedConfigForPackageRule
import org.junit.Assert.assertEquals
import org.junit.Test

// Targets are relative to the storage root. A line written as an absolute /sdcard/ or
// /storage/emulated/<user>/ path also hides the place it names, and still hides the literal path.
class StorageRootTargetTest {
    @Test
    fun sdcardPathAlsoTargetsThePathBelowTheRoot() {
        val parsed = parseHiddenTargetRules("/sdcard/Download/private")
        assertEquals(listOf("/sdcard/Download/private", "Download/private"), parsed.hiddenRelativePaths)
        assertEquals(emptyList<String>(), parsed.hiddenRootEntryNames)
    }

    @Test
    fun emulatedUserPathToARootEntryAlsoTargetsTheRootEntryName() {
        val parsed = parseHiddenTargetRules("/storage/emulated/0/Secret/")
        assertEquals(listOf("Secret"), parsed.hiddenRootEntryNames)
        assertEquals(listOf("/storage/emulated/0/Secret/"), parsed.hiddenRelativePaths)
    }

    @Test
    fun otherLinesAreUnchanged() {
        val parsed = parseHiddenTargetRules("sdcard/X\n/sdcard/\nDocuments/notes\nSecret")
        assertEquals(listOf("Secret"), parsed.hiddenRootEntryNames)
        assertEquals(listOf("sdcard/X", "/sdcard/", "Documents/notes"), parsed.hiddenRelativePaths)
    }

    @Test
    fun packageSectionsExpandToo() {
        val rule = parseHiddenTargetRules("[com.example.app]\n/sdcard/Secret").packageRules.single()
        assertEquals(listOf("Secret"), rule.hiddenRootEntryNames)
        assertEquals(listOf("/sdcard/Secret"), rule.hiddenRelativePaths)
    }

    @Test
    fun parsingTheSavedTargetsAgainGivesTheSameLists() {
        val first = parseHiddenTargetRules("/sdcard/Download/private\n/sdcard/Secret")
        val again = parseHiddenTargetRules((first.hiddenRootEntryNames + first.hiddenRelativePaths).joinToString("\n"))
        assertEquals(first.hiddenRootEntryNames, again.hiddenRootEntryNames)
        assertEquals(first.hiddenRelativePaths.sorted(), again.hiddenRelativePaths.sorted())
    }

    @Test
    fun packageRuleEditorExpandsButKeepsBarLinesAsWritten() {
        val config = updatedConfigForPackageRule(
            HideConfig(false, emptyList(), emptyList(), emptyList(), emptyList()),
            "com.example.app",
            true,
            "/storage/emulated/10/Download/x\n|/sdcard/y",
        )
        val rule = config.packageRules.single { it.packageName == "com.example.app" }
        assertEquals(emptyList<String>(), rule.hiddenRootEntryNames)
        assertEquals(listOf("/storage/emulated/10/Download/x", "Download/x", "/sdcard/y"), rule.hiddenRelativePaths)
    }
}
