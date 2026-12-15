#pragma once

#include <string>
#include <vector>
#include <unordered_map>
#include <memory>
#include <QRect>
#include <QColor>
#include <QImage>
#include <QPoint>
#include <QString>
#include <Qt>

namespace Jonaki {

enum class ControlType {
    Container,
    Button,
    Slider,
    Label,
    Image,
    SubImage,
    PlayPauseOverlay,
    ScrollBar,
    Spacer,
    Unknown
};

enum class DockAlignment {
    Left,
    Right,
    Top,
    Bottom,
    Client,
    Center,
    Floating
};

enum class PatchMode {
    SingleSlice,            // Exact 1:1 blit (no border stretching)
    ThreePatchHorizontal,   // Fixed left & right caps, stretched/tiled center
    ThreePatchVertical,     // Fixed top & bottom caps, stretched/tiled center
    NinePatch               // 4 fixed corners, 4 stretched edges, 1 stretched center
};

struct Margins {
    int left{0};
    int top{0};
    int right{0};
    int bottom{0};

    Margins() = default;
    Margins(int l, int t, int r, int b) : left(l), top(t), right(r), bottom(b) {}

    bool isZero() const { return left == 0 && top == 0 && right == 0 && bottom == 0; }
};

struct SpriteSlice {
    std::string assetId{"Main.png"}; // e.g. "Main.png", "TouchMain.png", "ScrollBar.bmp"
    QRect sourceRect;                // Coordinates in atlas
    PatchMode patchMode{PatchMode::SingleSlice};
    Margins sliceMargins;            // Margins for 3-patch or 9-patch borders
    bool alphaMode{true};
    bool tileCenter{false};          // true = tile center region, false = stretch

    SpriteSlice() = default;
    SpriteSlice(std::string asset, const QRect& src, PatchMode mode = PatchMode::SingleSlice,
                const Margins& m = Margins(), bool alpha = true, bool tile = false)
        : assetId(std::move(asset)), sourceRect(src), patchMode(mode), sliceMargins(m),
          alphaMode(alpha), tileCenter(tile) {}

    bool isValid() const { return !sourceRect.isEmpty(); }
};

enum class InteractionState {
    Normal,
    Hover,
    Pressed,
    Disabled,
    CheckedNormal,
    CheckedHover,
    CheckedPressed
};

struct StateFrameMap {
    std::unordered_map<InteractionState, SpriteSlice> states;

    void setState(InteractionState state, const SpriteSlice& slice) {
        states[state] = slice;
    }

    bool hasState(InteractionState state) const {
        return states.find(state) != states.end();
    }

    SpriteSlice getSlice(InteractionState state) const {
        auto it = states.find(state);
        if (it != states.end() && it->second.isValid()) {
            return it->second;
        }
        // Fallback chain: CheckedHover/CheckedPressed -> CheckedNormal -> Normal
        if (state == InteractionState::CheckedHover || state == InteractionState::CheckedPressed) {
            auto itChk = states.find(InteractionState::CheckedNormal);
            if (itChk != states.end() && itChk->second.isValid()) {
                return itChk->second;
            }
        }
        auto itNormal = states.find(InteractionState::Normal);
        if (itNormal != states.end()) {
            return itNormal->second;
        }
        return {};
    }
};

struct VisibilityRule {
    int minParentWidth{0};    // VisParentMinWidth
    int minLeftOffset{0};     // VisMinLeft

    bool evaluate(int parentWidth, int currentLeft = 0) const {
        if (minParentWidth > 0 && parentWidth < minParentWidth) return false;
        if (minLeftOffset > 0 && currentLeft < minLeftOffset) return false;
        return true;
    }
};

struct TypographyDefinition {
    QString fontFamily{"Tahoma"};
    int fontSizePt{9};
    int fontWeight{400};
    Qt::Alignment alignment{Qt::AlignLeft | Qt::AlignVCenter};
};

struct ControlDefinition {
    std::string id;
    std::string commandId;
    std::string altCommandId;
    ControlType type{ControlType::Container};
    DockAlignment dock{DockAlignment::Left};

    int x{0};
    int y{0};
    int width{0};
    int height{0};
    int leftMargin{0};
    int rightMargin{0};
    int topMargin{0};
    int bottomMargin{0};

    StateFrameMap stateFrames;
    SpriteSlice backgroundSlice;
    SpriteSlice thumbSlice;

    std::string tooltipKey;
    bool isCheckable{false};
    bool isChecked{false};
    bool autoSize{false};
    bool isTitleBar{false};

    std::string text;
    TypographyDefinition typography;
    QColor normalTextColor{Qt::white};
    QColor hoverTextColor{Qt::white};
    QColor pressedTextColor{Qt::white};
    QColor disabledTextColor{QColor(128, 128, 128)};

    VisibilityRule visibilityRule;
    std::vector<std::string> childControlIds;

    const SpriteSlice& getBackgroundSlice() const { return backgroundSlice; }
};

struct ScrollBarDefinition {
    StateFrameMap arrowUp;
    StateFrameMap arrowDown;
    StateFrameMap arrowLeft;
    StateFrameMap arrowRight;

    SpriteSlice trackSliceVertical;
    SpriteSlice trackSliceHorizontal;

    SpriteSlice thumbCapStartVertical;
    SpriteSlice thumbCapEndVertical;
    SpriteSlice thumbMiddleVertical;

    SpriteSlice thumbCapStartHorizontal;
    SpriteSlice thumbCapEndHorizontal;
    SpriteSlice thumbMiddleHorizontal;
};

struct OverlayAnimationSpec {
    std::string widgetId{"PlayPauseWidget"};
    int fadeInDurationMs{150};
    int holdDurationMs{350};
    int fadeOutDurationMs{250};
    qreal maxOpacity{0.85};

    SpriteSlice playSprite;
    SpriteSlice pauseSprite;

    int totalDurationMs() const {
        return fadeInDurationMs + holdDurationMs + fadeOutDurationMs;
    }
};

struct WindowChromeSpec {
    int defaultWidth{723};
    int defaultHeight{399};
    int titleBarHeight{31};
    int bottomControlHeight{62};
    int minWidth{300};
    int minHeight{160};
    int resizeBorderWidth{4};
    bool frameless{true};
};

/**
 * @brief Semantic theme color tokens for entire application UI.
 */
struct ThemePalette {
    QColor windowBackground{QColor(24, 24, 28)};
    QColor titleBarBackground{QColor(38, 38, 42)};
    QColor titleBarText{QColor(208, 208, 208)};
    QColor bottomBarBackground{QColor(24, 24, 28)};
    QColor primaryText{QColor(220, 220, 220)};
    QColor secondaryText{QColor(144, 144, 144)};
    QColor accentColor{QColor(240, 180, 20)}; // Amber/Gold or theme-specific
    QColor seekbarTrack{QColor(45, 45, 48)};
    QColor seekbarProgress{QColor(240, 180, 20)};
    QColor seekbarHandle{QColor(208, 208, 213)};
    QColor buttonBackground{Qt::transparent};
    QColor buttonHoverBackground{QColor(50, 50, 54)};
    QColor buttonPressedBackground{QColor(24, 24, 26)};
    QColor buttonText{QColor(208, 208, 208)};
    QColor buttonHoverText{Qt::white};
    QColor borderColor{QColor(60, 60, 64)};
    QColor playlistBackground{QColor(28, 28, 32)};
    QColor playlistItemHover{QColor(40, 40, 46)};
    QColor playlistItemSelected{QColor(50, 50, 60)};
    QColor osdBackground{QColor(0, 0, 0, 180)};
    QColor osdText{Qt::white};
};

/**
 * @brief Platform-neutral common intermediate representation for skin & theme layout.
 *
 * Decouples source skin formats (PotPlayer DSF/XML vs Native JSON) from the Qt SkinRenderer.
 */
class SkinThemeModel {
public:
    SkinThemeModel() = default;

    std::string id{"default_dark"};
    std::string name{"Default Dark"};
    std::string author{"Jonaki Team"};
    std::string version{"1.0"};
    std::string description{"Default high-contrast dark theme"};
    std::string schemaVersion{"1.0"};
    std::string minAppVersion{"0.8.0"};
    std::string themeDirectory;
    std::string rootControlId;

    ThemePalette palette;
    std::unordered_map<std::string, ControlDefinition> controls;
    std::unordered_map<std::string, std::string> commandIndex; // commandId -> controlId
    std::unordered_map<std::string, QImage> atlases;           // assetId -> QImage

    OverlayAnimationSpec overlayAnimation;
    ScrollBarDefinition scrollBar;
    WindowChromeSpec windowChrome;
    bool hasAudioSkin{false};
    QSize audioWindowSize{420, 96};
    QColor audioBarBackground;
    bool hasTouchSkin{false};
    int touchBarHeight{68};

    void addControl(const ControlDefinition& ctrl) {
        controls[ctrl.id] = ctrl;
        if (!ctrl.commandId.empty()) {
            commandIndex[ctrl.commandId] = ctrl.id;
        }
        if (!ctrl.altCommandId.empty()) {
            if (commandIndex.find(ctrl.altCommandId) == commandIndex.end()) {
                commandIndex[ctrl.altCommandId] = ctrl.id;
            }
        }
    }

    const ControlDefinition* findControl(const std::string& id) const {
        auto it = controls.find(id);
        return it != controls.end() ? &it->second : nullptr;
    }

    ControlDefinition* findControl(const std::string& id) {
        auto it = controls.find(id);
        return it != controls.end() ? &it->second : nullptr;
    }

    const ControlDefinition* findControlByCommand(const std::string& cmdId) const {
        auto itCmd = commandIndex.find(cmdId);
        if (itCmd != commandIndex.end()) {
            return findControl(itCmd->second);
        }
        return nullptr;
    }

    const QImage* getAtlas(const std::string& assetId) const {
        auto it = atlases.find(assetId);
        return it != atlases.end() ? &it->second : nullptr;
    }

    void addAtlas(const std::string& assetId, const QImage& img) {
        atlases[assetId] = img;
    }

    bool hasAtlas(const std::string& assetId) const {
        auto it = atlases.find(assetId);
        return it != atlases.end() && !it->second.isNull();
    }

    void clear() {
        controls.clear();
        commandIndex.clear();
        atlases.clear();
        rootControlId.clear();
    }
};

} // namespace Jonaki
