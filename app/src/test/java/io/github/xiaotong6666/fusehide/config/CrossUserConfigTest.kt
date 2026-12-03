package io.github.xiaotong6666.fusehide.config

import org.junit.Assert.assertEquals
import org.junit.Assert.assertNull
import org.junit.Test

class CrossUserConfigTest {
    private val auth = CrossUserConfig.AUTHORITY

    @Test
    fun userZeroReadsItsOwnProviderOnly() {
        assertEquals(listOf(auth), CrossUserConfig.providerAuthorities(0))
        assertNull(CrossUserConfig.observedChangeUri(0))
    }

    @Test
    fun otherUsersReadUserZerosRulesFirst() {
        assertEquals(listOf("0@$auth", auth), CrossUserConfig.providerAuthorities(10))
        assertEquals("content://0@$auth/changed", CrossUserConfig.observedChangeUri(10))
        assertEquals("content://$auth/changed", CrossUserConfig.CHANGE_URI)
    }

    @Test
    fun uidMapsToItsUser() {
        assertEquals(0, CrossUserConfig.userIdOfUid(10123))
        assertEquals(10, CrossUserConfig.userIdOfUid(10 * 100000 + 10123))
    }
}
