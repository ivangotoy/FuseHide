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

import java.nio.ByteBuffer
import java.nio.channels.FileChannel
import java.nio.file.Files
import java.nio.file.LinkOption
import java.nio.file.Path
import java.nio.file.StandardCopyOption
import java.nio.file.StandardOpenOption
import java.nio.file.attribute.PosixFilePermission
import java.nio.file.attribute.PosixFilePermissions
import java.security.MessageDigest

/**
 * The signing certificate MediaProvider trusts for the FuseHide app, pinned on first sight.
 *
 * MediaProvider reads FuseHide's rules from the app and reports status to it. A package carrying
 * the app's name but signed by another key (the app uninstalled, another app installed under its
 * name) must not be trusted. The digest of the first signer set seen is pinned in MediaProvider's
 * own storage; later contacts are trusted only with the same digest. No Android types here, so
 * the decision and the pin file are tested on the JVM.
 */
object CompanionPin {
    enum class Decision { TRUST, PIN_THEN_TRUST, REFUSE }

    sealed interface Pin {
        /** No pin file: nothing pinned yet. */
        data object None : Pin

        /** A pin file that cannot be read or does not hold a digest; never re-pinned over. */
        data object Unreadable : Pin

        data class Value(val digest: String) : Pin
    }

    private val DIGEST = Regex("[0-9a-f]{64}(,[0-9a-f]{64})*")

    fun isDigest(text: String?): Boolean = text != null && DIGEST.matches(text)

    /**
     * [current] is the app's signer digest, or null when no Android user has the app installed
     * (or its signers are unknown). Not installed is not a mismatch: it is refused and pins nothing.
     */
    @JvmStatic
    fun decide(pin: Pin, current: String?): Decision = when {
        current == null || !isDigest(current) -> Decision.REFUSE
        pin is Pin.None -> Decision.PIN_THEN_TRUST
        pin is Pin.Value && pin.digest == current -> Decision.TRUST
        else -> Decision.REFUSE
    }

    /** SHA-256 of each signer certificate (DER), lowercase hex, sorted, joined with ","; null for none. */
    @JvmStatic
    fun digestOf(certificates: List<ByteArray>): String? {
        if (certificates.isEmpty()) return null
        return certificates
            .map { cert -> MessageDigest.getInstance("SHA-256").digest(cert).joinToString("") { "%02x".format(it) } }
            .sorted()
            .joinToString(",")
    }

    fun parsePin(text: String?): Pin {
        if (text == null) return Pin.None
        val digest = text.trim()
        return if (isDigest(digest)) Pin.Value(digest) else Pin.Unreadable
    }

    fun readPin(file: Path): Pin = try {
        if (Files.notExists(file, LinkOption.NOFOLLOW_LINKS)) {
            Pin.None
        } else {
            parsePin(String(Files.readAllBytes(file), Charsets.UTF_8))
        }
    } catch (_: Exception) {
        Pin.Unreadable
    }

    /** Writes the pin owner-only (0600) to a temporary file, syncs it and renames it into place. */
    fun writePin(file: Path, digest: String): Boolean {
        val temp = file.resolveSibling(file.fileName.toString() + ".tmp")
        return try {
            Files.deleteIfExists(temp)
            Files.createFile(
                temp,
                PosixFilePermissions.asFileAttribute(setOf(PosixFilePermission.OWNER_READ, PosixFilePermission.OWNER_WRITE)),
            )
            FileChannel.open(temp, StandardOpenOption.WRITE).use { channel ->
                channel.write(ByteBuffer.wrap("$digest\n".toByteArray(Charsets.UTF_8)))
                channel.force(true)
            }
            Files.move(temp, file, StandardCopyOption.ATOMIC_MOVE, StandardCopyOption.REPLACE_EXISTING)
            true
        } catch (_: Exception) {
            try {
                Files.deleteIfExists(temp)
            } catch (_: Exception) {
            }
            false
        }
    }

    /**
     * Reads the pin, decides and pins under one lock, so two first contacts cannot race on the
     * temporary file. Trusted only when the pin matches, or when it was written first.
     */
    @JvmStatic
    @Synchronized
    fun check(pinFile: Path, current: String?): Boolean = when (decide(readPin(pinFile), current)) {
        Decision.TRUST -> true
        Decision.PIN_THEN_TRUST -> writePin(pinFile, current!!)
        Decision.REFUSE -> false
    }
}
