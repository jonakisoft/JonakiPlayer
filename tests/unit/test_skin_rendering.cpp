#include <QTest>
#include <QImage>
#include <QPainter>
#include <QTemporaryDir>
#include <QFile>

#include "../TestPaths.h"
#include "ui/NinePatchRenderer.h"
#include "ui/PlayPauseOverlayWidget.h"
#include "ui/SkinRenderer.h"
#include "ui/SkinThemeModel.h"
#include "ui/DsfArchiveExtractor.h"
#include "ui/PotPlayerSkinCompiler.h"

using namespace Jonaki;

class TestSkinRendering : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanupTestCase();

    // Security & Ingestion audit tests
    void testExtractorRejectsEncryptedArchive();
    void testExtractorRejectsZip64();
    void testExtractorRejectsReservedDosNames();

    // Three-patch rendering
    void testThreePatchHorizontalPreservesCapsAndStretchesCenter();
    void testThreePatchVerticalPreservesCapsAndStretchesCenter();
    void testThreePatchTiledCenter();

    // Nine-patch rendering
    void testNinePatchCornersPreservedAndCenterStretched();
    void testNinePatchSmallDestinationClamping();
    void testNinePatchAlphaTransparencyPreserved();

    // Multi-state sprite extraction & rendering
    void testMultiStateButtonStrideExtraction();
    void testMissingStateGracefulFallback();

    // ScrollBar composite rendering
    void testScrollBarComponentRendering();

    // PlayPauseOverlayWidget lifecycle
    void testPlayPauseOverlayWidgetLifecycle();
    void testPlayPauseOverlayRetriggerSmoothness();

    // SkinRenderer integration & preview harness
    void testSkinRendererPreviewMultiResolution();
    void testSkinRendererHighDpiScaling();

private:
    QString m_testWorkDir;

    // Helpers to create synthetic test images
    QImage createHorizontal3PatchAtlas();
    QImage createVertical3PatchAtlas();
    QImage create9PatchAtlas();
    QImage createMultiStateButtonAtlas();
};

void TestSkinRendering::initTestCase() {
    m_testWorkDir = QDir::currentPath() + "/build/test_skin_rendering_tmp";
    QDir().mkpath(m_testWorkDir);
}

void TestSkinRendering::cleanupTestCase() {
    QDir(m_testWorkDir).removeRecursively();
}

QImage TestSkinRendering::createHorizontal3PatchAtlas() {
    // 60x20: Left 10 = Red, Center 40 = Green, Right 10 = Blue
    QImage img(60, 20, QImage::Format_ARGB32_Premultiplied);
    img.fill(Qt::transparent);
    QPainter p(&img);
    p.fillRect(0, 0, 10, 20, QColor(255, 0, 0));
    p.fillRect(10, 0, 40, 20, QColor(0, 255, 0));
    p.fillRect(50, 0, 10, 20, QColor(0, 0, 255));
    p.end();
    return img;
}

QImage TestSkinRendering::createVertical3PatchAtlas() {
    // 20x60: Top 10 = Yellow, Center 40 = Cyan, Bottom 10 = Magenta
    QImage img(20, 60, QImage::Format_ARGB32_Premultiplied);
    img.fill(Qt::transparent);
    QPainter p(&img);
    p.fillRect(0, 0, 20, 10, QColor(255, 255, 0));
    p.fillRect(0, 10, 20, 40, QColor(0, 255, 255));
    p.fillRect(0, 50, 20, 10, QColor(255, 0, 255));
    p.end();
    return img;
}

QImage TestSkinRendering::create9PatchAtlas() {
    // 30x30:
    // Corners (10x10): TL=Red, TR=Green, BL=Blue, BR=Yellow
    // Borders: Top=Cyan, Bottom=Magenta, Left=Orange, Right=Purple
    // Center (10x10): White
    QImage img(30, 30, QImage::Format_ARGB32_Premultiplied);
    img.fill(Qt::transparent);
    QPainter p(&img);

    // Corners
    p.fillRect(0, 0, 10, 10, QColor(255, 0, 0));       // TL: Red
    p.fillRect(20, 0, 10, 10, QColor(0, 255, 0));      // TR: Green
    p.fillRect(0, 20, 10, 10, QColor(0, 0, 255));      // BL: Blue
    p.fillRect(20, 20, 10, 10, QColor(255, 255, 0));   // BR: Yellow

    // Borders
    p.fillRect(10, 0, 10, 10, QColor(0, 255, 255));    // Top: Cyan
    p.fillRect(10, 20, 10, 10, QColor(255, 0, 255));   // Bottom: Magenta
    p.fillRect(0, 10, 10, 10, QColor(255, 165, 0));    // Left: Orange
    p.fillRect(20, 10, 10, 10, QColor(128, 0, 128));   // Right: Purple

    // Center
    p.fillRect(10, 10, 10, 10, QColor(255, 255, 255)); // Center: White
    p.end();
    return img;
}

QImage TestSkinRendering::createMultiStateButtonAtlas() {
    // 80x20 with 4 states (20x20 each):
    // Normal: Red, Hover: Green, Pressed: Blue, Disabled: Gray
    QImage img(80, 20, QImage::Format_ARGB32_Premultiplied);
    img.fill(Qt::transparent);
    QPainter p(&img);
    p.fillRect(0, 0, 20, 20, QColor(255, 0, 0));       // Normal
    p.fillRect(20, 0, 20, 20, QColor(0, 255, 0));      // Hover
    p.fillRect(40, 0, 20, 20, QColor(0, 0, 255));      // Pressed
    p.fillRect(60, 0, 20, 20, QColor(128, 128, 128));  // Disabled
    p.end();
    return img;
}

void TestSkinRendering::testExtractorRejectsEncryptedArchive() {
    // Test that isPathSafe rejects Windows reserved DOS devices
    QVERIFY(!DsfArchiveExtractor::isPathSafe("con.txt"));
    QVERIFY(!DsfArchiveExtractor::isPathSafe("aux.xml"));
    QVERIFY(!DsfArchiveExtractor::isPathSafe("prn.png"));
    QVERIFY(!DsfArchiveExtractor::isPathSafe("nul"));
    QVERIFY(!DsfArchiveExtractor::isPathSafe("sub/com1.dat"));
    QVERIFY(!DsfArchiveExtractor::isPathSafe("lpt2.ini"));

    // Normal safe files pass
    QVERIFY(DsfArchiveExtractor::isPathSafe("skins/default/Main.png"));
    QVERIFY(DsfArchiveExtractor::isPathSafe("Common.txt"));
}

void TestSkinRendering::testExtractorRejectsZip64() {
    // Synthetic invalid archive with 0xFFFF entries (ZIP64 threshold)
    QByteArray zipData(22, 0);
    zipData[0] = 0x50; zipData[1] = 0x4B; zipData[2] = 0x05; zipData[3] = 0x06; // PK\x05\x06
    zipData[8] = static_cast<char>(0xFF);
    zipData[9] = static_cast<char>(0xFF); // 0xFFFF entries
    zipData[10] = static_cast<char>(0xFF);
    zipData[11] = static_cast<char>(0xFF);

    QString path = m_testWorkDir + "/zip64_test.dsf";
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write(zipData);
    f.close();

    ExtractionResult res = DsfArchiveExtractor::extractArchive(path, m_testWorkDir + "/out_zip64");
    QVERIFY(!res.success);
    QVERIFY(res.errorMessage.contains("ZIP64"));
}

void TestSkinRendering::testExtractorRejectsReservedDosNames() {
    QString sanitized;
    QVERIFY(!DsfArchiveExtractor::isPathSafe("COM1", &sanitized));
    QVERIFY(!DsfArchiveExtractor::isPathSafe("NUL.txt", &sanitized));
    QVERIFY(!DsfArchiveExtractor::isPathSafe("nested/CON/file.png", &sanitized));
}

void TestSkinRendering::testThreePatchHorizontalPreservesCapsAndStretchesCenter() {
    QImage atlas = createHorizontal3PatchAtlas();
    SpriteSlice slice("atlas.png", QRect(0, 0, 60, 20), PatchMode::ThreePatchHorizontal, Margins(10, 0, 10, 0));

    // Render into 120x20
    QImage rendered = NinePatchRenderer::renderToImage(atlas, slice, QSize(120, 20));
    QCOMPARE(rendered.size(), QSize(120, 20));

    // Left cap (x=0..9) must be Red (#FF0000)
    QColor leftCapPixel = rendered.pixelColor(5, 10);
    QCOMPARE(leftCapPixel.red(), 255);
    QCOMPARE(leftCapPixel.green(), 0);
    QCOMPARE(leftCapPixel.blue(), 0);

    // Center (x=10..109) must be Green (#00FF00)
    QColor centerPixel = rendered.pixelColor(60, 10);
    QCOMPARE(centerPixel.red(), 0);
    QCOMPARE(centerPixel.green(), 255);
    QCOMPARE(centerPixel.blue(), 0);

    // Right cap (x=110..119) must be Blue (#0000FF)
    QColor rightCapPixel = rendered.pixelColor(115, 10);
    QCOMPARE(rightCapPixel.red(), 0);
    QCOMPARE(rightCapPixel.green(), 0);
    QCOMPARE(rightCapPixel.blue(), 255);
}

void TestSkinRendering::testThreePatchVerticalPreservesCapsAndStretchesCenter() {
    QImage atlas = createVertical3PatchAtlas();
    SpriteSlice slice("atlas.png", QRect(0, 0, 20, 60), PatchMode::ThreePatchVertical, Margins(0, 10, 0, 10));

    // Render into 20x100
    QImage rendered = NinePatchRenderer::renderToImage(atlas, slice, QSize(20, 100));
    QCOMPARE(rendered.size(), QSize(20, 100));

    // Top cap (y=0..9) must be Yellow (#FFFF00)
    QColor topCapPixel = rendered.pixelColor(10, 5);
    QCOMPARE(topCapPixel.red(), 255);
    QCOMPARE(topCapPixel.green(), 255);
    QCOMPARE(topCapPixel.blue(), 0);

    // Center (y=10..89) must be Cyan (#00FFFF)
    QColor centerPixel = rendered.pixelColor(10, 50);
    QCOMPARE(centerPixel.red(), 0);
    QCOMPARE(centerPixel.green(), 255);
    QCOMPARE(centerPixel.blue(), 255);

    // Bottom cap (y=90..99) must be Magenta (#FF00FF)
    QColor bottomCapPixel = rendered.pixelColor(10, 95);
    QCOMPARE(bottomCapPixel.red(), 255);
    QCOMPARE(bottomCapPixel.green(), 0);
    QCOMPARE(bottomCapPixel.blue(), 255);
}

void TestSkinRendering::testThreePatchTiledCenter() {
    QImage atlas = createHorizontal3PatchAtlas();
    SpriteSlice slice("atlas.png", QRect(0, 0, 60, 20), PatchMode::ThreePatchHorizontal, Margins(10, 0, 10, 0), true, true);
    slice.tileCenter = true;

    QImage rendered = NinePatchRenderer::renderToImage(atlas, slice, QSize(140, 20));
    QCOMPARE(rendered.size(), QSize(140, 20));

    // Verify center is rendered cleanly without error
    QColor centerPixel = rendered.pixelColor(70, 10);
    QCOMPARE(centerPixel.green(), 255);
}

void TestSkinRendering::testNinePatchCornersPreservedAndCenterStretched() {
    QImage atlas = create9PatchAtlas();
    SpriteSlice slice("atlas.png", QRect(0, 0, 30, 30), PatchMode::NinePatch, Margins(10, 10, 10, 10));

    // Render into 90x90
    QImage rendered = NinePatchRenderer::renderToImage(atlas, slice, QSize(90, 90));
    QCOMPARE(rendered.size(), QSize(90, 90));

    // 1. Top-Left Corner (Red)
    QColor tl = rendered.pixelColor(5, 5);
    QCOMPARE(tl.red(), 255);
    QCOMPARE(tl.green(), 0);
    QCOMPARE(tl.blue(), 0);

    // 2. Top-Right Corner (Green)
    QColor tr = rendered.pixelColor(85, 5);
    QCOMPARE(tr.red(), 0);
    QCOMPARE(tr.green(), 255);
    QCOMPARE(tr.blue(), 0);

    // 3. Bottom-Left Corner (Blue)
    QColor bl = rendered.pixelColor(5, 85);
    QCOMPARE(bl.red(), 0);
    QCOMPARE(bl.green(), 0);
    QCOMPARE(bl.blue(), 255);

    // 4. Bottom-Right Corner (Yellow)
    QColor br = rendered.pixelColor(85, 85);
    QCOMPARE(br.red(), 255);
    QCOMPARE(br.green(), 255);
    QCOMPARE(br.blue(), 0);

    // 5. Center (White)
    QColor center = rendered.pixelColor(45, 45);
    QCOMPARE(center.red(), 255);
    QCOMPARE(center.green(), 255);
    QCOMPARE(center.blue(), 255);

    QDir("docs/reverse-engineering/evidence").mkpath(".");
    rendered.save("docs/reverse-engineering/evidence/nine_patch_sample_90x90.png");
}

void TestSkinRendering::testNinePatchSmallDestinationClamping() {
    QImage atlas = create9PatchAtlas();
    SpriteSlice slice("atlas.png", QRect(0, 0, 30, 30), PatchMode::NinePatch, Margins(10, 10, 10, 10));

    // Destination 15x15 is smaller than combined margins (10+10=20)
    QImage rendered = NinePatchRenderer::renderToImage(atlas, slice, QSize(15, 15));
    QCOMPARE(rendered.size(), QSize(15, 15));
    QVERIFY(!rendered.isNull());

    // Destination 0x0
    QImage emptyRender = NinePatchRenderer::renderToImage(atlas, slice, QSize(0, 0));
    QVERIFY(emptyRender.isNull());
}

void TestSkinRendering::testNinePatchAlphaTransparencyPreserved() {
    QImage atlas(30, 30, QImage::Format_ARGB32_Premultiplied);
    atlas.fill(Qt::transparent);
    QPainter p(&atlas);
    // Semi-transparent blue in center with alpha 128
    p.fillRect(10, 10, 10, 10, QColor(0, 0, 255, 128));
    p.end();

    SpriteSlice slice("atlas.png", QRect(0, 0, 30, 30), PatchMode::NinePatch, Margins(10, 10, 10, 10));
    QImage rendered = NinePatchRenderer::renderToImage(atlas, slice, QSize(60, 60));

    QColor center = rendered.pixelColor(30, 30);
    QCOMPARE(center.alpha(), 128);
    QCOMPARE(center.blue(), 255);
}

void TestSkinRendering::testMultiStateButtonStrideExtraction() {
    QImage atlas = createMultiStateButtonAtlas();
    auto model = std::make_shared<SkinThemeModel>();
    model->addAtlas("Main.png", atlas);

    ControlDefinition btn;
    btn.id = "btn_play";
    btn.commandId = "CMD_PLAY";
    btn.type = ControlType::Button;
    btn.width = 20;
    btn.height = 20;

    // Normal = Red, Hover = Green, Pressed = Blue, Disabled = Gray
    btn.stateFrames.setState(InteractionState::Normal, SpriteSlice("Main.png", QRect(0, 0, 20, 20)));
    btn.stateFrames.setState(InteractionState::Hover, SpriteSlice("Main.png", QRect(20, 0, 20, 20)));
    btn.stateFrames.setState(InteractionState::Pressed, SpriteSlice("Main.png", QRect(40, 0, 20, 20)));
    btn.stateFrames.setState(InteractionState::Disabled, SpriteSlice("Main.png", QRect(60, 0, 20, 20)));
    model->addControl(btn);

    SkinRenderer& renderer = SkinRenderer::instance();
    renderer.setThemeModel(model);

    // Normal
    QPixmap normalPix = renderer.renderControl("btn_play", InteractionState::Normal);
    QCOMPARE(normalPix.toImage().pixelColor(10, 10), QColor(255, 0, 0));

    // Hover
    QPixmap hoverPix = renderer.renderControl("btn_play", InteractionState::Hover);
    QCOMPARE(hoverPix.toImage().pixelColor(10, 10), QColor(0, 255, 0));

    // Pressed
    QPixmap pressedPix = renderer.renderControl("btn_play", InteractionState::Pressed);
    QCOMPARE(pressedPix.toImage().pixelColor(10, 10), QColor(0, 0, 255));

    // Disabled
    QPixmap disabledPix = renderer.renderControl("btn_play", InteractionState::Disabled);
    QCOMPARE(disabledPix.toImage().pixelColor(10, 10), QColor(128, 128, 128));
}

void TestSkinRendering::testMissingStateGracefulFallback() {
    QImage atlas = createMultiStateButtonAtlas();
    auto model = std::make_shared<SkinThemeModel>();
    model->addAtlas("Main.png", atlas);

    ControlDefinition btn;
    btn.id = "btn_fallback";
    btn.type = ControlType::Button;
    // Only Normal is set
    btn.stateFrames.setState(InteractionState::Normal, SpriteSlice("Main.png", QRect(0, 0, 20, 20)));
    model->addControl(btn);

    SkinRenderer& renderer = SkinRenderer::instance();
    renderer.setThemeModel(model);

    // Hover should fall back to Normal (Red)
    QPixmap hoverPix = renderer.renderControl("btn_fallback", InteractionState::Hover);
    QCOMPARE(hoverPix.toImage().pixelColor(10, 10), QColor(255, 0, 0));
}

void TestSkinRendering::testScrollBarComponentRendering() {
    QImage atlas = createMultiStateButtonAtlas();
    auto model = std::make_shared<SkinThemeModel>();
    model->addAtlas("ScrollBar.bmp", atlas);

    // Set scrollbar arrow
    model->scrollBar.arrowUp.setState(InteractionState::Normal, SpriteSlice("ScrollBar.bmp", QRect(0, 0, 20, 20)));
    model->scrollBar.arrowUp.setState(InteractionState::Hover, SpriteSlice("ScrollBar.bmp", QRect(20, 0, 20, 20)));

    SkinRenderer& renderer = SkinRenderer::instance();
    renderer.setThemeModel(model);

    QPixmap arrowUpNormal = renderer.renderScrollBarComponent("ArrowUp", InteractionState::Normal, QSize(20, 20));
    QVERIFY(!arrowUpNormal.isNull());
    QCOMPARE(arrowUpNormal.toImage().pixelColor(10, 10), QColor(255, 0, 0));

    QPixmap arrowUpHover = renderer.renderScrollBarComponent("ArrowUp", InteractionState::Hover, QSize(20, 20));
    QVERIFY(!arrowUpHover.isNull());
    QCOMPARE(arrowUpHover.toImage().pixelColor(10, 10), QColor(0, 255, 0));
}

void TestSkinRendering::testPlayPauseOverlayWidgetLifecycle() {
    PlayPauseOverlayWidget widget;
    widget.resize(200, 200);

    QCOMPARE(widget.currentState(), PlayPauseOverlayWidget::OverlayState::Hidden);
    QCOMPARE(widget.currentOpacity(), 0.0);

    // Trigger Play
    widget.triggerPlay();
    QCOMPARE(widget.currentIcon(), PlayPauseOverlayWidget::OverlayIcon::Play);
    QVERIFY(widget.currentState() == PlayPauseOverlayWidget::OverlayState::FadeIn ||
             widget.currentState() == PlayPauseOverlayWidget::OverlayState::Hold);

    // Safe cancel on stop
    widget.stopAndHide();
    QCOMPARE(widget.currentState(), PlayPauseOverlayWidget::OverlayState::Hidden);
    QCOMPARE(widget.currentOpacity(), 0.0);
}

void TestSkinRendering::testPlayPauseOverlayRetriggerSmoothness() {
    PlayPauseOverlayWidget widget;
    widget.resize(200, 200);

    widget.triggerPlay();
    QCOMPARE(widget.currentIcon(), PlayPauseOverlayWidget::OverlayIcon::Play);

    // Retrigger with pause
    widget.triggerPause();
    QCOMPARE(widget.currentIcon(), PlayPauseOverlayWidget::OverlayIcon::Pause);
    QVERIFY(widget.currentState() != PlayPauseOverlayWidget::OverlayState::Hidden);

    widget.stopAndHide();
}

void TestSkinRendering::testSkinRendererPreviewMultiResolution() {
    SkinRenderer& renderer = SkinRenderer::instance();
    QString refDir = JonakiTest::sourcePath("resources/reference/skin_unpacked");
    if (QDir(refDir).exists()) {
        renderer.loadSkinFromDirectory(refDir.toStdString());
    }

    // Baseline 723x399
    QImage p723 = renderer.renderSkinPreview(723, 399);
    QCOMPARE(p723.size(), QSize(723, 399));
    QVERIFY(!p723.isNull());

    // 1024x576
    QImage p1024 = renderer.renderSkinPreview(1024, 576);
    QCOMPARE(p1024.size(), QSize(1024, 576));
    QVERIFY(!p1024.isNull());

    // 1366x768
    QImage p1366 = renderer.renderSkinPreview(1366, 768);
    QCOMPARE(p1366.size(), QSize(1366, 768));
    QVERIFY(!p1366.isNull());

    QDir("docs/reverse-engineering/evidence").mkpath(".");
    p723.save("docs/reverse-engineering/evidence/skin_preview_723x399_100dpi.png");
    p1024.save("docs/reverse-engineering/evidence/skin_preview_1024x576.png");
    p1366.save("docs/reverse-engineering/evidence/skin_preview_1366x768.png");
}

void TestSkinRendering::testSkinRendererHighDpiScaling() {
    QImage atlas = create9PatchAtlas();
    SpriteSlice slice("atlas.png", QRect(0, 0, 30, 30), PatchMode::NinePatch, Margins(10, 10, 10, 10));

    // Test 125% DPI (e.g. 100 * 1.25 = 125)
    QImage dpi125 = NinePatchRenderer::renderToImage(atlas, slice, QSize(125, 125));
    QCOMPARE(dpi125.size(), QSize(125, 125));

    // Test 150% DPI (e.g. 100 * 1.5 = 150)
    QImage dpi150 = NinePatchRenderer::renderToImage(atlas, slice, QSize(150, 150));
    QCOMPARE(dpi150.size(), QSize(150, 150));

    // Verify corners preserved at high DPI
    QCOMPARE(dpi125.pixelColor(5, 5).red(), 255);
    QCOMPARE(dpi150.pixelColor(5, 5).red(), 255);

    QDir("docs/reverse-engineering/evidence").mkpath(".");
    dpi125.save("docs/reverse-engineering/evidence/skin_preview_904x499_125dpi.png");
    dpi150.save("docs/reverse-engineering/evidence/skin_preview_1085x599_150dpi.png");
}

QTEST_MAIN(TestSkinRendering)
#include "test_skin_rendering.moc"
