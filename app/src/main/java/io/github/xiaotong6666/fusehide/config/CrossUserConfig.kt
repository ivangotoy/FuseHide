package io.github.xiaotong6666.fusehide.config

import io.github.xiaotong6666.fusehide.BuildConfig

/**
 * Every Android user runs its own MediaProvider (one FUSE daemon per user). The rules live in the
 * FuseHide app of user 0, so a MediaProvider serving another user (a work profile) reads them from
 * user 0's provider through a `0@authority` URI and follows its changes with a content observer;
 * both need only INTERACT_ACROSS_USERS, which MediaProvider holds. The app's own broadcasts never
 * reach another user.
 */
object CrossUserConfig {
    const val AUTHORITY = "${BuildConfig.APPLICATION_ID}.hideconfig"
    private const val PER_USER_RANGE = 100000 // android.os.UserHandle.PER_USER_RANGE

    @JvmStatic
    fun userIdOfUid(uid: Int): Int = uid / PER_USER_RANGE

    /**
     * Provider authorities in the order a process of [userId] reads them: user 0's rules first,
     * then a FuseHide installed in that user itself.
     */
    @JvmStatic
    fun providerAuthorities(userId: Int): List<String> = if (userId == 0) listOf(AUTHORITY) else listOf("0@$AUTHORITY", AUTHORITY)

    /** The URI a process of [userId] observes for rule and debug-setting changes; null in user 0. */
    @JvmStatic
    fun observedChangeUri(userId: Int): String? = if (userId == 0) null else "content://0@$AUTHORITY/changed"

    /** The URI the app notifies after it saved rules or the debug setting. */
    const val CHANGE_URI = "content://$AUTHORITY/changed"
}
