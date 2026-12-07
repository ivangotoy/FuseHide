package io.github.xiaotong6666.fusehide.config

import org.junit.Assert.assertEquals
import org.junit.Test
import java.util.concurrent.CountDownLatch
import java.util.concurrent.TimeUnit

class DebugRefreshOrderTest {
    @Test
    fun a_refresh_that_read_first_is_not_applied_after_a_later_one() {
        var setting = false
        var applied: Boolean? = null
        val firstRead = CountDownLatch(1)
        val releaseFirst = CountDownLatch(1)
        val secondApplied = CountDownLatch(1)
        val first = Thread {
            DebugLogSettings.applyInOrder(
                read = {
                    val value = setting
                    firstRead.countDown()
                    releaseFirst.await()
                    value
                },
                apply = {
                    applied = it
                    true
                },
            )
        }
        first.start()
        firstRead.await()
        setting = true
        val second = Thread {
            DebugLogSettings.applyInOrder(read = { setting }, apply = {
                applied = it
                secondApplied.countDown()
                true
            })
        }
        second.start()
        secondApplied.await(300, TimeUnit.MILLISECONDS)
        releaseFirst.countDown()
        first.join()
        second.join()
        assertEquals(true, applied)
    }
}
