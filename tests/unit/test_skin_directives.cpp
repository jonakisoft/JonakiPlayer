#include <QTest>
#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QImage>
#include <zlib.h>

#include "../TestPaths.h"
#include "../../src/ui/DsfArchiveExtractor.h"
#include "../../src/ui/PaletteSampler.h"
#include "../../src/ui/SkinParser.h"
#include "../../src/ui/PotPlayerSkinCompiler.h"

using namespace Jonaki;

class TestSkinDirectives : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanupTestCase();

    // Archive security tests
    void testArchiveExtractorValidArchive();
    void testArchiveExtractorZipSlipTraversalRejected();
    void testArchiveExtractorAbsoluteAndDrivePathRejected();
    void testArchiveExtractorDecompressionBombRejected();
    void testArchiveExtractorDuplicateEntriesRejected();
    void testArchiveExtractorMalformedArchive();

    // Parser expansion tests
    void testNewlySupportedDirectivesParsed();
    void testNestedLayoutAndImageReplaceScope();
    void testMacroPreprocessingConditions();
    void testMalformedXmlDiagnosticsNoCrash();
    void testUnsupportedAttributeAudit();

    // Palette sampling tests
    void testPaletteSamplerBasicLookupAndCache();
    void testPaletteSamplerStateColorVariants();
    void testPaletteSamplerOutOfBoundsAndTransparentFallback();

    // Alignment and responsive visibility
    void testAlignmentMapping();
    void testResponsiveVisibilityRules();

    // PotPlayerSkinCompiler integration with reference skin
    void testPotPlayerSkinCompilerReferenceSkin();

private:
    QString m_testWorkDir;

    struct TestZipEntry {
        QString name;
        QByteArray data;
        TestZipEntry() = default;
        TestZipEntry(QString n, QByteArray d) : name(std::move(n)), data(std::move(d)) {}
        TestZipEntry(QString n, const char* d) : name(std::move(n)), data(d) {}
    };

    // Helper to construct in-memory test zip archives
    QByteArray createTestZip(const QList<TestZipEntry>& files, int method = 8);
};

void TestSkinDirectives::initTestCase() {
    m_testWorkDir = QDir::currentPath() + "/build/test_skin_directives_tmp";
    QDir().mkpath(m_testWorkDir);
}

void TestSkinDirectives::cleanupTestCase() {
    QDir(m_testWorkDir).removeRecursively();
}

QByteArray TestSkinDirectives::createTestZip(const QList<TestZipEntry>& files, int method) {
    QByteArray zipBytes;
    QByteArray cdBytes;

    for (const auto& f : files) {
        QString name = f.name;
        QByteArray data = f.data;
        uint32_t uncompSize = static_cast<uint32_t>(data.size());

        QByteArray compData;
        uint16_t compMethod = static_cast<uint16_t>(method);
        uint32_t crc = crc32(0L, reinterpret_cast<const Bytef*>(data.constData()), data.size());

        if (compMethod == 0) {
            compData = data;
        } else {
            // Compress with raw deflate
            compData.resize(uncompSize + 128);
            z_stream strm{};
            strm.zalloc = Z_NULL;
            strm.zfree = Z_NULL;
            strm.opaque = Z_NULL;
            strm.avail_in = uncompSize;
            strm.next_in = reinterpret_cast<Bytef*>(data.data());
            strm.avail_out = compData.size();
            strm.next_out = reinterpret_cast<Bytef*>(compData.data());

            deflateInit2(&strm, Z_DEFAULT_COMPRESSION, Z_DEFLATED, -MAX_WBITS, 8, Z_DEFAULT_STRATEGY);
            deflate(&strm, Z_FINISH);
            deflateEnd(&strm);
            compData.resize(strm.total_out);
        }

        uint32_t compSize = static_cast<uint32_t>(compData.size());
        uint32_t localHeaderOffset = static_cast<uint32_t>(zipBytes.size());
        QByteArray nameBytes = name.toUtf8();
        uint16_t nameLen = static_cast<uint16_t>(nameBytes.size());

        // Local header (30 bytes)
        QByteArray localHdr(30, 0);
        localHdr[0] = 0x50; localHdr[1] = 0x4B; localHdr[2] = 0x03; localHdr[3] = 0x04; // PK\x03\x04
        localHdr[4] = 20; localHdr[5] = 0; // version needed
        localHdr[6] = 0; localHdr[7] = 0;  // flags
        localHdr[8] = static_cast<char>(compMethod & 0xFF);
        localHdr[9] = static_cast<char>((compMethod >> 8) & 0xFF);
        localHdr[14] = static_cast<char>(crc & 0xFF);
        localHdr[15] = static_cast<char>((crc >> 8) & 0xFF);
        localHdr[16] = static_cast<char>((crc >> 16) & 0xFF);
        localHdr[17] = static_cast<char>((crc >> 24) & 0xFF);
        localHdr[18] = static_cast<char>(compSize & 0xFF);
        localHdr[19] = static_cast<char>((compSize >> 8) & 0xFF);
        localHdr[20] = static_cast<char>((compSize >> 16) & 0xFF);
        localHdr[21] = static_cast<char>((compSize >> 24) & 0xFF);
        localHdr[22] = static_cast<char>(uncompSize & 0xFF);
        localHdr[23] = static_cast<char>((uncompSize >> 8) & 0xFF);
        localHdr[24] = static_cast<char>((uncompSize >> 16) & 0xFF);
        localHdr[25] = static_cast<char>((uncompSize >> 24) & 0xFF);
        localHdr[26] = static_cast<char>(nameLen & 0xFF);
        localHdr[27] = static_cast<char>((nameLen >> 8) & 0xFF);
        localHdr[28] = 0; localHdr[29] = 0; // extra length

        zipBytes.append(localHdr);
        zipBytes.append(nameBytes);
        zipBytes.append(compData);

        // Central Directory Header (46 bytes)
        QByteArray cdHdr(46, 0);
        cdHdr[0] = 0x50; cdHdr[1] = 0x4B; cdHdr[2] = 0x01; cdHdr[3] = 0x02; // PK\x01\x02
        cdHdr[4] = 20; cdHdr[5] = 0; // version made by
        cdHdr[6] = 20; cdHdr[7] = 0; // version needed
        cdHdr[8] = 0; cdHdr[9] = 0;  // flags
        cdHdr[10] = static_cast<char>(compMethod & 0xFF);
        cdHdr[11] = static_cast<char>((compMethod >> 8) & 0xFF);
        cdHdr[16] = static_cast<char>(crc & 0xFF);
        cdHdr[17] = static_cast<char>((crc >> 8) & 0xFF);
        cdHdr[18] = static_cast<char>((crc >> 16) & 0xFF);
        cdHdr[19] = static_cast<char>((crc >> 24) & 0xFF);
        cdHdr[20] = static_cast<char>(compSize & 0xFF);
        cdHdr[21] = static_cast<char>((compSize >> 8) & 0xFF);
        cdHdr[22] = static_cast<char>((compSize >> 16) & 0xFF);
        cdHdr[23] = static_cast<char>((compSize >> 24) & 0xFF);
        cdHdr[24] = static_cast<char>(uncompSize & 0xFF);
        cdHdr[25] = static_cast<char>((uncompSize >> 8) & 0xFF);
        cdHdr[26] = static_cast<char>((uncompSize >> 16) & 0xFF);
        cdHdr[27] = static_cast<char>((uncompSize >> 24) & 0xFF);
        cdHdr[28] = static_cast<char>(nameLen & 0xFF);
        cdHdr[29] = static_cast<char>((nameLen >> 8) & 0xFF);
        cdHdr[42] = static_cast<char>(localHeaderOffset & 0xFF);
        cdHdr[43] = static_cast<char>((localHeaderOffset >> 8) & 0xFF);
        cdHdr[44] = static_cast<char>((localHeaderOffset >> 16) & 0xFF);
        cdHdr[45] = static_cast<char>((localHeaderOffset >> 24) & 0xFF);

        cdBytes.append(cdHdr);
        cdBytes.append(nameBytes);
    }

    uint32_t cdOffset = static_cast<uint32_t>(zipBytes.size());
    uint32_t cdSize = static_cast<uint32_t>(cdBytes.size());
    uint16_t totalEntries = static_cast<uint16_t>(files.size());

    zipBytes.append(cdBytes);

    // End of Central Directory (22 bytes)
    QByteArray eocd(22, 0);
    eocd[0] = 0x50; eocd[1] = 0x4B; eocd[2] = 0x05; eocd[3] = 0x06; // PK\x05\x06
    eocd[8] = static_cast<char>(totalEntries & 0xFF);
    eocd[9] = static_cast<char>((totalEntries >> 8) & 0xFF);
    eocd[10] = static_cast<char>(totalEntries & 0xFF);
    eocd[11] = static_cast<char>((totalEntries >> 8) & 0xFF);
    eocd[12] = static_cast<char>(cdSize & 0xFF);
    eocd[13] = static_cast<char>((cdSize >> 8) & 0xFF);
    eocd[14] = static_cast<char>((cdSize >> 16) & 0xFF);
    eocd[15] = static_cast<char>((cdSize >> 24) & 0xFF);
    eocd[16] = static_cast<char>(cdOffset & 0xFF);
    eocd[17] = static_cast<char>((cdOffset >> 8) & 0xFF);
    eocd[18] = static_cast<char>((cdOffset >> 16) & 0xFF);
    eocd[19] = static_cast<char>((cdOffset >> 24) & 0xFF);

    zipBytes.append(eocd);
    return zipBytes;
}

void TestSkinDirectives::testArchiveExtractorValidArchive() {
    QList<TestZipEntry> files;
    files.append(TestZipEntry("theme.xml", "<Theme Name='TestSkin' />"));
    files.append(TestZipEntry("Common.txt", "<Static Width='100' Height='30' />"));
    files.append(TestZipEntry("sub/nested.txt", "<Button CmdID='TEST' />"));

    QByteArray zip = createTestZip(files);
    QString zipPath = m_testWorkDir + "/valid_skin.dsf";
    QFile f(zipPath);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write(zip);
    f.close();

    QString destDir = m_testWorkDir + "/extracted_valid";
    ExtractionResult res = DsfArchiveExtractor::extractArchive(zipPath, destDir);

    QVERIFY(res.success);
    QCOMPARE(res.fileCount, 3);
    QVERIFY(QFile::exists(destDir + "/theme.xml"));
    QVERIFY(QFile::exists(destDir + "/Common.txt"));
    QVERIFY(QFile::exists(destDir + "/sub/nested.txt"));
}

void TestSkinDirectives::testArchiveExtractorZipSlipTraversalRejected() {
    QList<TestZipEntry> files;
    files.append(TestZipEntry("../evil_escape.txt", "MALICIOUS CONTENT"));
    files.append(TestZipEntry("sub/../../evil2.txt", "MALICIOUS CONTENT 2"));

    QByteArray zip = createTestZip(files);
    QString zipPath = m_testWorkDir + "/zip_slip.dsf";
    QFile f(zipPath);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write(zip);
    f.close();

    QString destDir = m_testWorkDir + "/extracted_slip";
    ExtractionResult res = DsfArchiveExtractor::extractArchive(zipPath, destDir);

    QVERIFY(!res.success);
    QVERIFY(res.errorMessage.contains("Zip Slip") || res.errorMessage.contains("Path traversal"));
    // Ensure the evil file was never written anywhere outside or inside
    QVERIFY(!QFile::exists(m_testWorkDir + "/evil_escape.txt"));
    QVERIFY(!QFile::exists(m_testWorkDir + "/evil2.txt"));
}

void TestSkinDirectives::testArchiveExtractorAbsoluteAndDrivePathRejected() {
    // Test isPathSafe unit behavior
    QVERIFY(!DsfArchiveExtractor::isPathSafe("C:/Windows/system32/cmd.exe"));
    QVERIFY(!DsfArchiveExtractor::isPathSafe("D:\\Games\\mod.ini"));
    QVERIFY(!DsfArchiveExtractor::isPathSafe("/etc/passwd"));
    QVERIFY(!DsfArchiveExtractor::isPathSafe("//share/file.txt"));
    QVERIFY(!DsfArchiveExtractor::isPathSafe("../escape.txt"));
    QVERIFY(!DsfArchiveExtractor::isPathSafe("a/../../b.txt"));

    QString sanitized;
    QVERIFY(DsfArchiveExtractor::isPathSafe("skins/default/Main.png", &sanitized));
    QCOMPARE(sanitized, QString("skins/default/Main.png"));
}

void TestSkinDirectives::testArchiveExtractorDecompressionBombRejected() {
    // Generate a decompression bomb entry: 1MB of zeroes compressed into ~100 bytes (> 100:1 ratio)
    QByteArray bigZeroes(1024 * 1024, 0); // 1 MB
    QList<TestZipEntry> files;
    files.append(TestZipEntry("bomb.bin", bigZeroes));

    QByteArray zip = createTestZip(files, 8); // Deflated
    QString zipPath = m_testWorkDir + "/bomb.dsf";
    QFile f(zipPath);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write(zip);
    f.close();

    QString destDir = m_testWorkDir + "/extracted_bomb";
    ExtractionResult res = DsfArchiveExtractor::extractArchive(zipPath, destDir);

    QVERIFY(!res.success);
    QVERIFY(res.errorMessage.contains("Decompression bomb detected"));
}

void TestSkinDirectives::testArchiveExtractorDuplicateEntriesRejected() {
    QList<TestZipEntry> files;
    files.append(TestZipEntry("Main.png", "image_data_1"));
    files.append(TestZipEntry("main.png", "image_data_2")); // Duplicate case-insensitive collision

    QByteArray zip = createTestZip(files);
    QString zipPath = m_testWorkDir + "/duplicate.dsf";
    QFile f(zipPath);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write(zip);
    f.close();

    QString destDir = m_testWorkDir + "/extracted_duplicate";
    ExtractionResult res = DsfArchiveExtractor::extractArchive(zipPath, destDir);

    QVERIFY(!res.success);
    QVERIFY(res.errorMessage.contains("Duplicate archive entry detected"));
}

void TestSkinDirectives::testArchiveExtractorMalformedArchive() {
    QString zipPath = m_testWorkDir + "/corrupt.dsf";
    QFile f(zipPath);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write("THIS_IS_NOT_A_VALID_ZIP_ARCHIVE_DATA_1234567890");
    f.close();

    QString destDir = m_testWorkDir + "/extracted_corrupt";
    ExtractionResult res = DsfArchiveExtractor::extractArchive(zipPath, destDir);

    QVERIFY(!res.success);
    QVERIFY(res.errorMessage.contains("End of Central Directory record not found") ||
            res.errorMessage.contains("Malformed archive"));
}

void TestSkinDirectives::testNewlySupportedDirectivesParsed() {
    std::string xml =
        "<ImageReplace Image='TouchMain.png' AlphaMode='1'>"
        "  <Image CmdID='ID_LOGO' Align='Left' Alignment='5' ImageLeft='10' ImageTop='20' ImageWidth='30' ImageHeight='40' />"
        "  <SubImage CmdID='ID_OVERLAY' Align='Left' ImageLeft='5' ImageTop='5' ImageWidth='15' ImageHeight='15' />"
        "  <PlayPauseWidget Image='TouchMain.png' AlphaMode='1' "
        "                   PlayImageLeft='283' PlayImageTop='140' PlayImageWidth='131' PlayImageHeight='131' "
        "                   PauseImageLeft='283' PauseImageTop='271' PauseImageWidth='131' PauseImageHeight='131' />"
        "</ImageReplace>";

    SkinParser parser;
    std::shared_ptr<SkinElementNode> root;
    QVERIFY(parser.parseXmlString(xml, root));
    QVERIFY(root != nullptr);
    QCOMPARE(root->children.size(), static_cast<size_t>(1));

    auto imgReplace = root->children[0];
    QCOMPARE(imgReplace->type, SkinElementType::ImageReplace);
    QCOMPARE(imgReplace->activeAtlas, std::string("TouchMain.png"));
    QCOMPARE(imgReplace->alphaMode, 1);
    QCOMPARE(imgReplace->children.size(), static_cast<size_t>(3));

    // Verify <Image>
    auto imgNode = imgReplace->children[0];
    QCOMPARE(imgNode->type, SkinElementType::Image);
    QCOMPARE(imgNode->cmdId, std::string("ID_LOGO"));
    QCOMPARE(imgNode->alignment, 5);
    QCOMPARE(imgNode->contentAlignment(), Qt::AlignCenter);
    QCOMPARE(imgNode->imageLeft, 10);
    QCOMPARE(imgNode->imageTop, 20);
    QCOMPARE(imgNode->imageWidth, 30);
    QCOMPARE(imgNode->imageHeight, 40);
    QCOMPARE(imgNode->activeAtlas, std::string("TouchMain.png"));

    // Verify <SubImage>
    auto subNode = imgReplace->children[1];
    QCOMPARE(subNode->type, SkinElementType::SubImage);
    QCOMPARE(subNode->cmdId, std::string("ID_OVERLAY"));
    QCOMPARE(subNode->imageLeft, 5);
    QCOMPARE(subNode->imageTop, 5);
    QCOMPARE(subNode->imageWidth, 15);
    QCOMPARE(subNode->imageHeight, 15);

    // Verify <PlayPauseWidget>
    auto ppNode = imgReplace->children[2];
    QCOMPARE(ppNode->type, SkinElementType::PlayPauseWidget);
    QCOMPARE(ppNode->playImageLeft, 283);
    QCOMPARE(ppNode->playImageTop, 140);
    QCOMPARE(ppNode->playImageWidth, 131);
    QCOMPARE(ppNode->playImageHeight, 131);
    QCOMPARE(ppNode->pauseImageLeft, 283);
    QCOMPARE(ppNode->pauseImageTop, 271);
    QCOMPARE(ppNode->pauseImageWidth, 131);
    QCOMPARE(ppNode->pauseImageHeight, 131);
}

void TestSkinDirectives::testNestedLayoutAndImageReplaceScope() {
    std::string xml =
        "<Layout Align='Bottom'>"
        "  <Button CmdID='BTN_DEFAULT_ATLAS' ImageLeft='0' ImageTop='0' ImageWidth='40' ImageHeight='40' />"
        "  <ImageReplace Image='TouchMain.png' AlphaMode='1'>"
        "    <Button CmdID='BTN_TOUCH_ATLAS' ImageLeft='10' ImageTop='10' ImageWidth='40' ImageHeight='40' />"
        "  </ImageReplace>"
        "  <Button CmdID='BTN_RESTORED_ATLAS' ImageLeft='20' ImageTop='20' ImageWidth='40' ImageHeight='40' />"
        "</Layout>";

    SkinParser parser;
    std::shared_ptr<SkinElementNode> root;
    QVERIFY(parser.parseXmlString(xml, root));

    auto layoutNode = root->children[0];
    QCOMPARE(layoutNode->type, SkinElementType::Layout);
    QCOMPARE(layoutNode->children.size(), static_cast<size_t>(3));

    auto btnDefault = layoutNode->children[0];
    QCOMPARE(btnDefault->cmdId, std::string("BTN_DEFAULT_ATLAS"));
    QCOMPARE(btnDefault->activeAtlas, std::string("Main.png"));

    auto imgReplace = layoutNode->children[1];
    QCOMPARE(imgReplace->type, SkinElementType::ImageReplace);
    auto btnTouch = imgReplace->children[0];
    QCOMPARE(btnTouch->cmdId, std::string("BTN_TOUCH_ATLAS"));
    QCOMPARE(btnTouch->activeAtlas, std::string("TouchMain.png"));

    auto btnRestored = layoutNode->children[2];
    QCOMPARE(btnRestored->cmdId, std::string("BTN_RESTORED_ATLAS"));
    QCOMPARE(btnRestored->activeAtlas, std::string("Main.png"));
}

void TestSkinDirectives::testMacroPreprocessingConditions() {
    SkinParser parser;
    parser.setMacro("ThemeMode", "Dark");
    parser.setMacro("ShowExtra", "1");

    std::string xml =
        "#if <ThemeMode == Dark>\n"
        "  <Static CmdID='DARK_PANEL' />\n"
        "#else\n"
        "  <Static CmdID='LIGHT_PANEL' />\n"
        "#endif\n"
        "#if <ThemeMode != Dark>\n"
        "  <Static CmdID='NEVER_SHOWN' />\n"
        "#endif\n"
        "#if <ShowExtra>\n"
        "  <Button CmdID='EXTRA_BTN' />\n"
        "#endif\n";

    std::shared_ptr<SkinElementNode> root;
    QVERIFY(parser.parseXmlString(xml, root));

    bool hasDark = false;
    bool hasLight = false;
    bool hasNever = false;
    bool hasExtra = false;

    for (const auto& c : root->children) {
        if (c->cmdId == "DARK_PANEL") hasDark = true;
        if (c->cmdId == "LIGHT_PANEL") hasLight = true;
        if (c->cmdId == "NEVER_SHOWN") hasNever = true;
        if (c->cmdId == "EXTRA_BTN") hasExtra = true;
    }

    QVERIFY(hasDark);
    QVERIFY(!hasLight);
    QVERIFY(!hasNever);
    QVERIFY(hasExtra);
}

void TestSkinDirectives::testMalformedXmlDiagnosticsNoCrash() {
    SkinParser parser;
    std::shared_ptr<SkinElementNode> root;
    // Malformed XML with mismatched tags
    std::string badXml = "<Button CmdID='UNCLOSED'><Static></Button>";

    bool ok = parser.parseXmlString(badXml, root);
    QVERIFY(!ok); // Must fail cleanly
    QVERIFY(!parser.diagnostics().isEmpty());
    QVERIFY(parser.diagnostics().join(" ").contains("XML parsing error"));
}

void TestSkinDirectives::testUnsupportedAttributeAudit() {
    SkinParser parser;
    std::shared_ptr<SkinElementNode> root;
    std::string xml = "<Button CmdID='CMD_TEST' UnknownProp1='foo' MysteriousFlag='bar' />";

    QVERIFY(parser.parseXmlString(xml, root));
    auto btn = root->children[0];
    QCOMPARE(btn->unsupportedAttributes.size(), static_cast<size_t>(2));
    QVERIFY(std::find(btn->unsupportedAttributes.begin(), btn->unsupportedAttributes.end(), "UnknownProp1") != btn->unsupportedAttributes.end());
    QVERIFY(std::find(btn->unsupportedAttributes.begin(), btn->unsupportedAttributes.end(), "MysteriousFlag") != btn->unsupportedAttributes.end());

    QString diagStr = parser.diagnostics().join("\n");
    QVERIFY(diagStr.contains("Unsupported attribute 'UnknownProp1'"));
    QVERIFY(diagStr.contains("Unsupported attribute 'MysteriousFlag'"));
}

void TestSkinDirectives::testPaletteSamplerBasicLookupAndCache() {
    // Construct in-memory atlas with test colors
    QImage atlas(100, 100, QImage::Format_ARGB32);
    atlas.fill(Qt::black);
    atlas.setPixelColor(10, 10, QColor(255, 255, 255)); // White
    atlas.setPixelColor(20, 20, QColor(255, 50, 23));   // Orange accent (#FF3217)
    atlas.setPixelColor(30, 30, QColor(119, 119, 119)); // Gray (#777777)

    PaletteSampler sampler(atlas);
    QVERIFY(sampler.hasAtlas());
    QCOMPARE(sampler.cacheSize(), static_cast<size_t>(0));

    QColor c1 = sampler.sampleColor(10, 10);
    QCOMPARE(c1, QColor(255, 255, 255));
    QCOMPARE(sampler.cacheSize(), static_cast<size_t>(1));

    QColor c2 = sampler.sampleColor(20, 20);
    QCOMPARE(c2, QColor(255, 50, 23));
    QCOMPARE(sampler.cacheSize(), static_cast<size_t>(2));

    QColor c3 = sampler.sampleColor(30, 30);
    QCOMPARE(c3, QColor(119, 119, 119));
    QCOMPARE(sampler.cacheSize(), static_cast<size_t>(3));

    // Repeated lookup must hit cache
    QColor c1_repeat = sampler.sampleColor(10, 10);
    QCOMPARE(c1_repeat, c1);
    QCOMPARE(sampler.cacheSize(), static_cast<size_t>(3));
}

void TestSkinDirectives::testPaletteSamplerStateColorVariants() {
    QImage atlas(100, 100, QImage::Format_ARGB32);
    atlas.fill(Qt::black);
    atlas.setPixelColor(10, 10, QColor(200, 200, 200)); // Normal
    atlas.setPixelColor(15, 15, QColor(255, 255, 255)); // Hover
    atlas.setPixelColor(20, 20, QColor(100, 100, 100)); // Pressed
    atlas.setPixelColor(25, 25, QColor(50, 50, 50));     // Dim/Disabled

    PaletteSampler sampler(atlas);

    QColor normal = sampler.sampleStateColor(PaletteInteractionState::Normal, 10, 10);
    QCOMPARE(normal, QColor(200, 200, 200));

    QColor hover = sampler.sampleStateColor(PaletteInteractionState::Hover, 10, 10, 15, 15);
    QCOMPARE(hover, QColor(255, 255, 255));

    QColor pressed = sampler.sampleStateColor(PaletteInteractionState::Pressed, 10, 10, -1, -1, 20, 20);
    QCOMPARE(pressed, QColor(100, 100, 100));

    QColor disabled = sampler.sampleStateColor(PaletteInteractionState::Disabled, 10, 10, -1, -1, -1, -1, 25, 25);
    QCOMPARE(disabled, QColor(50, 50, 50));
}

void TestSkinDirectives::testPaletteSamplerOutOfBoundsAndTransparentFallback() {
    QImage atlas(50, 50, QImage::Format_ARGB32);
    atlas.fill(Qt::transparent); // All transparent black (0, 0, 0, 0)

    PaletteSampler sampler(atlas);

    // Negative coordinates
    QColor fallback(255, 0, 0);
    QColor c1 = sampler.sampleColor(-1, 10, fallback);
    QCOMPARE(c1, fallback);

    // Out of bounds coordinates
    QColor c2 = sampler.sampleColor(100, 100, fallback);
    QCOMPARE(c2, fallback);

    // Transparent pixel fallback
    QColor c3 = sampler.sampleColor(5, 5, fallback);
    QCOMPARE(c3, fallback);
}

void TestSkinDirectives::testAlignmentMapping() {
    SkinParser parser;
    std::shared_ptr<SkinElementNode> root;
    std::string xml =
        "<Label CmdID='LBL_CENTER' Alignment='5' Text='Time' />"
        "<Button CmdID='BTN_CENTER' Alignment='5' />"
        "<Image CmdID='IMG_CENTER' Alignment='5' />";

    QVERIFY(parser.parseXmlString(xml, root));
    QCOMPARE(root->children.size(), static_cast<size_t>(3));

    auto lbl = root->children[0];
    QCOMPARE(lbl->alignment, 5);
    QCOMPARE(lbl->contentAlignment(), Qt::AlignCenter);

    auto btn = root->children[1];
    QCOMPARE(btn->alignment, 5);

    auto img = root->children[2];
    QCOMPARE(img->alignment, 5);
}

void TestSkinDirectives::testResponsiveVisibilityRules() {
    SkinParser parser;
    std::shared_ptr<SkinElementNode> root;
    std::string xml =
        "<Button CmdID='ID_TEXT_V_CODEC' VisParentMinWidth='630' />"
        "<Button CmdID='ID_BTN_HW' VisParentMinWidth='460' />"
        "<Button CmdID='ID_BTN_RIGHT_AUX' VisMinLeft='380' />";

    QVERIFY(parser.parseXmlString(xml, root));

    auto codecBtn = root->children[0];
    auto hwBtn = root->children[1];
    auto auxBtn = root->children[2];

    // Width >= 630: codec button visible
    QVERIFY(codecBtn->isVisibleAt(723));
    QVERIFY(codecBtn->isVisibleAt(630));
    // Width < 630: codec button hidden
    QVERIFY(!codecBtn->isVisibleAt(629));
    QVERIFY(!codecBtn->isVisibleAt(500));

    // Width >= 460: hw button visible
    QVERIFY(hwBtn->isVisibleAt(500));
    // Width < 460: hw button hidden
    QVERIFY(!hwBtn->isVisibleAt(450));

    // VisMinLeft: offset >= 380 visible, < 380 hidden
    QVERIFY(auxBtn->isVisibleAt(800, 400));
    QVERIFY(!auxBtn->isVisibleAt(800, 350));
}

void TestSkinDirectives::testPotPlayerSkinCompilerReferenceSkin() {
    QString referenceSkinDir = JonakiTest::sourcePath("resources/reference/skin_unpacked");
    if (!QDir(referenceSkinDir).exists()) {
        QSKIP("Reference skin directory not available in environment");
    }

    PaletteSampler sampler;
    PotPlayerSkinCompiler compiler;

    bool ok = compiler.compileFromDirectory(referenceSkinDir, sampler);
    QVERIFY(ok);
    QVERIFY(compiler.rootNode() != nullptr);

    // Verify key controls indexed
    auto playBtn = compiler.findElementByCmdId("CMD_MEDIA_PLAY");
    QVERIFY(playBtn != nullptr);
    QCOMPARE(playBtn->width, 41);
    QCOMPARE(playBtn->imageHeight, 40);

    auto prevBtn = compiler.findElementByCmdId("ID_PROCESS_PREV");
    QVERIFY(prevBtn != nullptr);

    auto nextBtn = compiler.findElementByCmdId("ID_PROCESS_NEXT");
    QVERIFY(nextBtn != nullptr);

    // Verify palette sampler loaded Main.png and sampled real reference pixels
    QVERIFY(sampler.hasAtlas());
    QColor whiteColor = sampler.sampleColor(1052, 74);
    QCOMPARE(whiteColor, QColor(255, 255, 255));

    QColor orangeColor = sampler.sampleColor(864, 127);
    QCOMPARE(orangeColor, QColor(255, 50, 23));

    QColor grayColor = sampler.sampleColor(875, 528);
    QCOMPARE(grayColor, QColor(119, 119, 119));
}

QTEST_MAIN(TestSkinDirectives)
#include "test_skin_directives.moc"
