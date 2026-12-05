package io.github.xiaotong6666.fusehide.config

import io.github.xiaotong6666.fusehide.config.CompanionPin.Decision
import io.github.xiaotong6666.fusehide.config.CompanionPin.Pin
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertNull
import org.junit.Assert.assertTrue
import org.junit.Rule
import org.junit.Test
import org.junit.rules.TemporaryFolder
import java.nio.file.Files
import java.nio.file.Path
import java.nio.file.attribute.PosixFilePermissions

class CompanionPinTest {
    @get:Rule
    val folder = TemporaryFolder()

    private val app = CompanionPin.digestOf(listOf("app key".toByteArray()))!!
    private val other = CompanionPin.digestOf(listOf("other key".toByteArray()))!!

    private fun pinFile(): Path = folder.root.toPath().resolve(CompanionTrust.PIN_FILE_NAME)

    @Test
    fun firstSightPinsAndTheSameCertIsTrusted() {
        assertEquals(Decision.PIN_THEN_TRUST, CompanionPin.decide(Pin.None, app))
        assertEquals(Decision.TRUST, CompanionPin.decide(Pin.Value(app), app))
    }

    @Test
    fun anotherCertNotInstalledOrUnreadablePinIsRefused() {
        assertEquals(Decision.REFUSE, CompanionPin.decide(Pin.Value(app), other))
        assertEquals(Decision.REFUSE, CompanionPin.decide(Pin.None, null))
        assertEquals(Decision.REFUSE, CompanionPin.decide(Pin.Value(app), null))
        assertEquals(Decision.REFUSE, CompanionPin.decide(Pin.Unreadable, app))
        assertEquals(Decision.REFUSE, CompanionPin.decide(Pin.None, ""))
    }

    @Test
    fun digestIsPerSignerSetAndNoneWithoutSigners() {
        assertNull(CompanionPin.digestOf(emptyList()))
        assertEquals(
            CompanionPin.digestOf(listOf("a".toByteArray(), "b".toByteArray())),
            CompanionPin.digestOf(listOf("b".toByteArray(), "a".toByteArray())),
        )
        assertTrue(CompanionPin.isDigest(app))
    }

    @Test
    fun firstContactWritesAnOwnerOnlyPinAndLaterContactsCompareWithIt() {
        val file = pinFile()
        assertTrue(CompanionPin.check(file, app))
        assertEquals("$app\n", String(Files.readAllBytes(file)))
        assertEquals("rw-------", PosixFilePermissions.toString(Files.getPosixFilePermissions(file)))
        assertFalse(Files.exists(file.resolveSibling(file.fileName.toString() + ".tmp")))
        assertTrue(CompanionPin.check(file, app))
        assertFalse(CompanionPin.check(file, other))
        assertEquals("$app\n", String(Files.readAllBytes(file)))
    }

    @Test
    fun anAbsentAppPinsNothing() {
        val file = pinFile()
        assertFalse(CompanionPin.check(file, null))
        assertFalse(Files.exists(file))
        assertTrue(CompanionPin.check(file, app))
    }

    @Test
    fun aCorruptPinRefusesAndIsKept() {
        val file = pinFile()
        Files.write(file, "not a digest".toByteArray())
        assertEquals(Pin.Unreadable, CompanionPin.readPin(file))
        assertFalse(CompanionPin.check(file, app))
        assertEquals("not a digest", String(Files.readAllBytes(file)))
    }

    @Test
    fun aPinThatCannotBeWrittenIsNotTrusted() {
        val file = folder.root.toPath().resolve("missing-dir").resolve(CompanionTrust.PIN_FILE_NAME)
        assertFalse(CompanionPin.check(file, app))
    }
}
