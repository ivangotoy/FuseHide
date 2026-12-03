package io.github.xiaotong6666.fusehide.config

import java.io.File
import javax.xml.parsers.DocumentBuilderFactory
import org.junit.Assert.assertTrue
import org.junit.Test
import org.w3c.dom.Element

class BackupRulesTest {
    private fun excludes(section: String): List<String> {
        val doc = DocumentBuilderFactory.newInstance().newDocumentBuilder()
            .parse(File("src/main/res/xml/data_extraction_rules.xml"))
        val sections = doc.getElementsByTagName(section)
        if (sections.length == 0) return emptyList()
        val nodes = (sections.item(0) as Element).getElementsByTagName("exclude")
        return (0 until nodes.length).map { nodes.item(it) as Element }
            .map { "${it.getAttribute("domain")}:${it.getAttribute("path")}" }
    }

    @Test
    fun hideRulesStayOutOfCloudBackup() {
        assertTrue(excludes("cloud-backup").toString(), "sharedpref:hide_config.xml" in excludes("cloud-backup"))
    }
}
