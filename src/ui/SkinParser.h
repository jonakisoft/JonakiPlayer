#pragma once

#include <string>
#include <vector>
#include <memory>
#include <unordered_map>
#include <QRect>
#include <QString>
#include <QStringList>
#include <QColor>

namespace Jonaki {

enum class SkinElementType {
    Unknown,
    Static,
    Button,
    Slider,
    Label,
    Layout,
    Image,
    SubImage,
    ImageReplace,
    PlayPauseWidget
};

struct SkinElementNode {
    SkinElementType type{SkinElementType::Unknown};
    std::string tag;
    std::string cmdId;
    std::string altCmdId;
    std::string tooltip;
    std::string align;     // Container docking: "Top", "Bottom", "Left", "Right", "Client", "Center"
    int alignment{0};      // Content alignment: e.g. 5 = Center (DT_CENTER | DT_VCENTER)
    std::string text;
    std::string fontName;
    int fontSize{11};

    int width{0};
    int height{0};
    int leftMargin{0};
    int rightMargin{0};
    int topMargin{0};
    int bottomMargin{0};

    // Spritesheet slice coordinates
    int imageLeft{0};
    int imageTop{0};
    int imageWidth{0};
    int imageHeight{0};

    int altImageLeft{0};
    int altImageTop{0};

    int backImageLeft{0};
    int backImageTop{0};

    int thumbImageLeft{0};
    int thumbImageTop{0};
    int thumbWidth{0};
    int thumbHeight{0};

    // Palette sampling coordinates (ColorX / ColorY)
    int colorX{-1};
    int colorY{-1};
    int overColorX{-1};
    int overColorY{-1};
    int pushColorX{-1};
    int pushColorY{-1};
    int dimColorX{-1};
    int dimColorY{-1};

    // Resolved palette colors
    QColor resolvedNormalColor{Qt::white};
    QColor resolvedHoverColor{Qt::white};
    QColor resolvedPressedColor{Qt::white};

    // Responsive layout thresholds
    int visParentMinWidth{0};
    int visMinLeft{0};

    // Interaction & Checkable state
    int downFlag{0};
    bool isTitleBar{false};
    bool autoSize{false};
    bool autoVisible{false};

    // Active atlas context (inherited from enclosing <ImageReplace> or default "Main.png")
    std::string activeAtlas{"Main.png"};
    int alphaMode{1};

    // PlayPauseWidget overlay coordinates
    int playImageLeft{0};
    int playImageTop{0};
    int playImageWidth{0};
    int playImageHeight{0};
    int pauseImageLeft{0};
    int pauseImageTop{0};
    int pauseImageWidth{0};
    int pauseImageHeight{0};

    // Source location & diagnostics
    int lineNumber{0};
    int columnNumber{0};
    std::unordered_map<std::string, std::string> attributes;
    std::vector<std::string> unsupportedAttributes;

    std::vector<std::shared_ptr<SkinElementNode>> children;

    // Responsive evaluation helper
    bool isVisibleAt(int parentWidth, int currentLeft = 0) const {
        if (visParentMinWidth > 0 && parentWidth < visParentMinWidth) {
            return false;
        }
        if (visMinLeft > 0 && currentLeft < visMinLeft) {
            return false;
        }
        return true;
    }

    // Content alignment mapping
    Qt::Alignment contentAlignment() const {
        if (alignment == 5) {
            return Qt::AlignCenter;
        }
        if (type == SkinElementType::Label) {
            return Qt::AlignLeft | Qt::AlignVCenter;
        }
        return Qt::AlignLeft;
    }
};

class SkinParser {
public:
    SkinParser();

    /**
     * @brief Parses a PotPlayer XML skin file (e.g. TopCommon.txt, BottomVideo.txt),
     * evaluating macro guards like #if<...>, #else, #endif and building an element tree.
     */
    bool parseFile(const std::string& filePath, std::shared_ptr<SkinElementNode>& rootOut);
    bool parseXmlString(const std::string& xmlContent, std::shared_ptr<SkinElementNode>& rootOut);

    // Context macro flags
    void setMacro(const std::string& key, const std::string& value);
    std::string getMacro(const std::string& key) const;

    // Diagnostics and warnings
    const QStringList& diagnostics() const { return m_diagnostics; }
    void clearDiagnostics() { m_diagnostics.clear(); }

private:
    std::string preprocessMacros(const std::string& input);

    std::unordered_map<std::string, std::string> m_macros;
    QStringList m_diagnostics;
};

} // namespace Jonaki
