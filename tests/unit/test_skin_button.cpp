#include <QTest>
#include <QImage>
#include <QPainter>
#include <QSignalSpy>
#include <memory>

#include "ui/SkinButton.h"
#include "ui/TitleBarWidget.h"
#include "ui/BottomControlBar.h"
#include "ui/SkinRenderer.h"
#include "theme/ThemeManager.h"
#include "settings/SettingsManager.h"

using namespace Jonaki;

class SkinButtonTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void testFallbackTextWhenNoSprites();
    void testCommandMappingAndAliasResolution();
    void testFourStateSpriteResolution();
    void testStateTransitions();
    void testLiveTitleBarButtonsHaveSprites();
    void testLiveBottomControlBarButtonsHaveSprites();
    void testThemeSwitchingUpdatesButtonSprites();
    void testPotPlayerDsfAliasBinding();
    void testMousePressAndReleaseTransitions();
    void testKeyboardActivation();
    void testHighDpiPixelScalePreservation();
};

void SkinButtonTest::initTestCase() {
    SettingsManager::instance().resetToDefaults();
    ThemeManager::instance().initialize("default_dark");
}

void SkinButtonTest::testFallbackTextWhenNoSprites() {
    SkinButton btn("Fallback ▶");
    btn.setCommandMapping("NONEXISTENT_COMMAND");

    const auto& model = *ThemeManager::instance().activeModel();
    btn.applyTheme(model);

    QCOMPARE(btn.hasSprites(), false);
    QCOMPARE(btn.text(), QString("Fallback ▶"));

    // Verify paintEvent executes cleanly without crashing in fallback mode
    QImage img(41, 36, QImage::Format_ARGB32_Premultiplied);
    img.fill(Qt::transparent);
    btn.resize(41, 36);
    btn.render(&img);
    QVERIFY(!img.isNull());
}

void SkinButtonTest::testCommandMappingAndAliasResolution() {
    const auto& model = *ThemeManager::instance().activeModel();

    // 1. Primary command resolution
    SkinButton btnPlay;
    btnPlay.setCommandMapping("CMD_PLAY");
    btnPlay.applyTheme(model);
    QVERIFY2(btnPlay.hasSprites(), "Primary command CMD_PLAY should resolve sprites");

    // 2. Alias resolution
    SkinButton btnAlias;
    btnAlias.setCommandMapping("CUSTOM_ID", {"CMD_PLAY"});
    btnAlias.applyTheme(model);
    QVERIFY2(btnAlias.hasSprites(), "Alias CMD_PLAY should resolve sprites when primary doesn't match");

    // 3. PotPlayer alias mapping (e.g. CMD_MEDIA_PLAY -> CMD_PLAY in native themes)
    SkinButton btnPotPlay;
    btnPotPlay.setCommandMapping("CMD_MEDIA_PLAY", {"CMD_PLAY"});
    btnPotPlay.applyTheme(model);
    QVERIFY2(btnPotPlay.hasSprites(), "Alias fallback should resolve sprites for PotPlayer command mapping");
}

void SkinButtonTest::testFourStateSpriteResolution() {
    const auto& model = *ThemeManager::instance().activeModel();

    SkinButton btnPlay;
    btnPlay.setCommandMapping("CMD_PLAY", {"CMD_MEDIA_PLAY"});
    btnPlay.setFixedSize(41, 36);
    btnPlay.applyTheme(model);
    QVERIFY(btnPlay.hasSprites());

    // Retrieve the 4 distinct state pixmaps
    QPixmap pixNormal = btnPlay.spriteForState(InteractionState::Normal);
    QPixmap pixHover = btnPlay.spriteForState(InteractionState::Hover);
    QPixmap pixPressed = btnPlay.spriteForState(InteractionState::Pressed);
    QPixmap pixDisabled = btnPlay.spriteForState(InteractionState::Disabled);

    QVERIFY2(!pixNormal.isNull(), "Normal sprite must not be null");
    QVERIFY2(!pixHover.isNull(), "Hover sprite must not be null");
    QVERIFY2(!pixPressed.isNull(), "Pressed sprite must not be null");
    QVERIFY2(!pixDisabled.isNull(), "Disabled sprite must not be null");

    QImage imgNormal = pixNormal.toImage();
    QImage imgHover = pixHover.toImage();
    QImage imgPressed = pixPressed.toImage();
    QImage imgDisabled = pixDisabled.toImage();

    // Center pixel of each 41x36 sprite in default_dark
    // Normal: silver (~210, 210, 215)
    // Hover: white (255, 255, 255)
    // Pressed: gold/amber (240, 180, 20)
    // Disabled: muted gray (~90, 90, 95)
    QColor cNormal = imgNormal.pixelColor(20, 18);
    QColor cHover = imgHover.pixelColor(20, 18);
    QColor cPressed = imgPressed.pixelColor(20, 18);
    QColor cDisabled = imgDisabled.pixelColor(20, 18);

    QVERIFY(cNormal.alpha() > 200);
    QVERIFY(cHover.alpha() > 200);
    QVERIFY(cPressed.alpha() > 200);
    QVERIFY(cDisabled.alpha() > 200);

    // Verify distinct states
    QVERIFY2(cHover.red() > cNormal.red(), "Hover state must be brighter than normal");
    QVERIFY2(cPressed.green() < cNormal.green() && cPressed.blue() < 100, "Pressed state must exhibit amber tint");
    QVERIFY2(cDisabled.red() < cNormal.red(), "Disabled state must be darker than normal");
}

void SkinButtonTest::testStateTransitions() {
    SkinButton btn;
    btn.setCommandMapping("CMD_PLAY");
    btn.setFixedSize(41, 36);
    btn.applyTheme(*ThemeManager::instance().activeModel());

    // 1. Initial enabled state
    QCOMPARE(btn.currentInteractionState(), InteractionState::Normal);

    // 2. Disabled state
    btn.setEnabled(false);
    QCOMPARE(btn.currentInteractionState(), InteractionState::Disabled);
    btn.setEnabled(true);

    // 3. Pressed state (simulate mouse down)
    btn.setDown(true);
    QCOMPARE(btn.currentInteractionState(), InteractionState::Pressed);
    btn.setDown(false);

    // 4. Checkable button states
    btn.setCheckable(true);
    btn.setChecked(true);
    QCOMPARE(btn.currentInteractionState(), InteractionState::CheckedNormal);

    btn.setDown(true);
    QCOMPARE(btn.currentInteractionState(), InteractionState::CheckedPressed);
    btn.setDown(false);
}

void SkinButtonTest::testLiveTitleBarButtonsHaveSprites() {
    TitleBarWidget bar;
    bar.applyTheme(*ThemeManager::instance().activeModel());

    QVERIFY2(bar.minButton() != nullptr, "Title bar must have minButton");
    QVERIFY2(bar.maxButton() != nullptr, "Title bar must have maxButton");
    QVERIFY2(bar.closeButton() != nullptr, "Title bar must have closeButton");
    QVERIFY2(bar.pinButton() != nullptr, "Title bar must have pinButton");

    QVERIFY2(bar.minButton()->hasSprites(), "minButton must bind sprites in native theme");
    QVERIFY2(bar.maxButton()->hasSprites(), "maxButton must bind sprites in native theme");
    QVERIFY2(bar.closeButton()->hasSprites(), "closeButton must bind sprites in native theme");
    QVERIFY2(bar.pinButton()->hasSprites(), "pinButton must bind sprites in native theme");

    // Main menu button in native theme does not define sprite in theme.json; must use fallback
    QVERIFY2(bar.menuButton() != nullptr, "Title bar must have menuButton");
    QVERIFY2(bar.fullscreenButton() != nullptr, "Title bar must have fullscreenButton");
    QCOMPARE(bar.menuButton()->text(), QString("Jonaki  ⌄"));
}

void SkinButtonTest::testLiveBottomControlBarButtonsHaveSprites() {
    BottomControlBar bar;
    bar.applyTheme(*ThemeManager::instance().activeModel());

    QVERIFY(bar.playButton()->hasSprites());
    QVERIFY(bar.pauseButton()->hasSprites());
    QVERIFY(bar.stopButton()->hasSprites());
    QVERIFY(bar.prevButton()->hasSprites());
    QVERIFY(bar.nextButton()->hasSprites());
    QVERIFY(bar.openButton()->hasSprites());
    QVERIFY(bar.playlistButton()->hasSprites());
}

void SkinButtonTest::testThemeSwitchingUpdatesButtonSprites() {
    BottomControlBar bar;
    TitleBarWidget titleBar;

    QStringList themes = {"default_dark", "classic_navy", "clean_light"};
    for (const auto& themeId : themes) {
        QString err;
        QVERIFY2(ThemeManager::instance().applyTheme(themeId, &err), qPrintable(err));

        const auto& model = *ThemeManager::instance().activeModel();
        bar.applyTheme(model);
        titleBar.applyTheme(model);

        QVERIFY2(bar.playButton()->hasSprites(), qPrintable(QString("Play button has sprites in %1").arg(themeId)));
        QVERIFY2(titleBar.closeButton()->hasSprites(), qPrintable(QString("Close button has sprites in %1").arg(themeId)));

        QPixmap pix = bar.playButton()->spriteForState(InteractionState::Normal);
        QVERIFY(!pix.isNull());
        QCOMPARE(pix.size(), QSize(41, 36));
    }
}

void SkinButtonTest::testPotPlayerDsfAliasBinding() {
    // Construct a synthetic SkinThemeModel representing compiled PotPlayer skin
    SkinThemeModel potModel;
    potModel.id = "potplayer_test_skin";

    // Create a 100x100 dummy atlas containing a 4-frame button stride for CMD_MEDIA_PLAY
    QImage dummyAtlas(164, 36, QImage::Format_ARGB32_Premultiplied);
    dummyAtlas.fill(Qt::black);
    QPainter p(&dummyAtlas);
    // Draw 4 distinct colored frames for Normal, Hover, Pressed, Disabled
    p.fillRect(0, 0, 41, 36, QColor(10, 20, 30));     // Normal
    p.fillRect(41, 0, 41, 36, QColor(50, 60, 70));    // Hover
    p.fillRect(82, 0, 41, 36, QColor(150, 160, 170)); // Pressed
    p.fillRect(123, 0, 41, 36, QColor(5, 5, 5));      // Disabled
    p.end();

    potModel.addAtlas("Main.png", dummyAtlas);

    ControlDefinition potBtn;
    potBtn.id = "btn_pot_play";
    potBtn.commandId = "CMD_MEDIA_PLAY";
    potBtn.type = ControlType::Button;
    potBtn.width = 41;
    potBtn.height = 36;
    potBtn.stateFrames.setState(InteractionState::Normal, SpriteSlice("Main.png", QRect(0, 0, 41, 36)));
    potBtn.stateFrames.setState(InteractionState::Hover, SpriteSlice("Main.png", QRect(41, 0, 41, 36)));
    potBtn.stateFrames.setState(InteractionState::Pressed, SpriteSlice("Main.png", QRect(82, 0, 41, 36)));
    potBtn.stateFrames.setState(InteractionState::Disabled, SpriteSlice("Main.png", QRect(123, 0, 41, 36)));
    potModel.addControl(potBtn);

    // Now test a SkinButton configured with CMD_PLAY and alias CMD_MEDIA_PLAY
    SkinButton btn;
    btn.setCommandMapping("CMD_PLAY", {"CMD_MEDIA_PLAY"});
    btn.applyTheme(potModel);

    QVERIFY2(btn.hasSprites(), "SkinButton with alias CMD_MEDIA_PLAY must resolve PotPlayer skin sprites");
    QPixmap pNorm = btn.spriteForState(InteractionState::Normal);
    QCOMPARE(pNorm.toImage().pixelColor(10, 10), QColor(10, 20, 30));
    QPixmap pHov = btn.spriteForState(InteractionState::Hover);
    QCOMPARE(pHov.toImage().pixelColor(10, 10), QColor(50, 60, 70));
}

void SkinButtonTest::testMousePressAndReleaseTransitions() {
    SkinButton btn;
    btn.setCommandMapping("CMD_PLAY");
    btn.setFixedSize(41, 36);
    btn.applyTheme(*ThemeManager::instance().activeModel());
    btn.show();
    QCoreApplication::processEvents();

    // 1. Initial Normal rendered pixel
    QImage imgNorm = btn.grab().toImage();
    QColor cNorm = imgNorm.pixelColor(20, 18);
    QVERIFY(cNorm.alpha() > 200);

    // 2. Mouse Press via QTest
    QTest::mousePress(&btn, Qt::LeftButton, Qt::NoModifier, QPoint(20, 18));
    QVERIFY(btn.isDown());
    QCOMPARE(btn.currentInteractionState(), InteractionState::Pressed);

    QImage imgPress = btn.grab().toImage();
    QColor cPress = imgPress.pixelColor(20, 18);
    QCOMPARE(cPress, btn.spriteForState(InteractionState::Pressed).toImage().pixelColor(20, 18));

    // 3. Mouse Release via QTest
    QTest::mouseRelease(&btn, Qt::LeftButton, Qt::NoModifier, QPoint(20, 18));
    QVERIFY(!btn.isDown());
    QVERIFY(btn.currentInteractionState() != InteractionState::Pressed);

    QImage imgRel = btn.grab().toImage();
    QColor cRel = imgRel.pixelColor(20, 18);
    QVERIFY(cRel != cPress);
    btn.hide();
}

void SkinButtonTest::testKeyboardActivation() {
    SkinButton btn("Test");
    btn.setCommandMapping("CMD_PLAY");
    btn.setFixedSize(41, 36);
    btn.setAutoDefault(true);
    btn.applyTheme(*ThemeManager::instance().activeModel());
    btn.show();
    btn.setFocus();
    QCoreApplication::processEvents();

    QSignalSpy spy(&btn, &QPushButton::clicked);
    QTest::keyClick(&btn, Qt::Key_Space);
    QCOMPARE(spy.count(), 1);

    QTest::keyClick(&btn, Qt::Key_Return);
    QCOMPARE(spy.count(), 2);
    btn.hide();
}

void SkinButtonTest::testHighDpiPixelScalePreservation() {
    SkinButton btn;
    btn.setCommandMapping("CMD_PLAY");
    btn.setFixedSize(41, 36);
    btn.applyTheme(*ThemeManager::instance().activeModel());

    // Render at 2x DPI into an 82x72 surface
    QImage highDpiImg(82, 72, QImage::Format_ARGB32_Premultiplied);
    highDpiImg.fill(Qt::transparent);
    highDpiImg.setDevicePixelRatio(2.0);

    QPainter p(&highDpiImg);
    btn.render(&p);
    p.end();

    // Verify pixels at center
    QColor centerCol = highDpiImg.pixelColor(41, 36);
    QVERIFY2(centerCol.alpha() > 180, "High-DPI 2x rendered image must paint opaque sprite");
}

QTEST_MAIN(SkinButtonTest)
#include "test_skin_button.moc"
