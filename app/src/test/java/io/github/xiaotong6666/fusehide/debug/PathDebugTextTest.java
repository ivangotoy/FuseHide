package io.github.xiaotong6666.fusehide.debug;

import static org.junit.Assert.assertEquals;

import org.junit.Test;

/** \\uXXXX in a debug path stands for that character, including '$' and '\' themselves. */
public class PathDebugTextTest {
    @Test
    public void unescapesToTheLiteralCharacter() {
        assertEquals("/a/é", PathDebugText.INSTANCE.unescapeUnicodeLiterals("/a/\\u00e9"));
        assertEquals("/a/$1", PathDebugText.INSTANCE.unescapeUnicodeLiterals("/a/\\u00241"));
        assertEquals("/a/\\b", PathDebugText.INSTANCE.unescapeUnicodeLiterals("/a/\\u005cb"));
    }
}
