#include "SkinParser.h"
#include "../core/Logger.h"

#include <QFile>
#include <QXmlStreamReader>
#include <QSet>
#include <sstream>
#include <regex>
#include <algorithm>
#include <cctype>

namespace Jonaki {

SkinParser::SkinParser() {
    m_macros["CodePage"] = "1252";
    m_macros["SkinName"] = "VideoSkin";
    m_macros["PlayerType"] = "0";
}

void SkinParser::setMacro(const std::string& key, const std::string& value) {
    m_macros[key] = value;
}

std::string SkinParser::getMacro(const std::string& key) const {
    auto it = m_macros.find(key);
    if (it != m_macros.end()) {
        return it->second;
    }
    return "";
}

std::string SkinParser::preprocessMacros(const std::string& input) {
    std::istringstream stream(input);
    std::string line;
    std::ostringstream output;

    std::vector<bool> conditionStack;
    std::vector<bool> elseStack;
    conditionStack.push_back(true);
    elseStack.push_back(false);

    std::regex ifEqRegex(R"(#if\s*<\s*([A-Za-z0-9_]+)\s*==\s*([A-Za-z0-9_]+)\s*>)");
    std::regex ifNeqRegex(R"(#if\s*<\s*([A-Za-z0-9_]+)\s*!=\s*([A-Za-z0-9_]+)\s*>)");
    std::regex ifDefinedRegex(R"(#if\s*<\s*([A-Za-z0-9_]+)\s*>)");
    std::regex ifNotDefinedRegex(R"(#if\s*!\s*<\s*([A-Za-z0-9_]+)\s*>)");
    std::smatch match;

    while (std::getline(stream, line)) {
        std::string trimmed = line;
        trimmed.erase(0, trimmed.find_first_not_of(" \t\r\n"));
        trimmed.erase(trimmed.find_last_not_of(" \t\r\n") + 1);

        if (std::regex_search(trimmed, match, ifEqRegex)) {
            std::string varName = match[1].str();
            std::string expectedVal = match[2].str();
            auto it = m_macros.find(varName);
            bool cond = (it != m_macros.end() && it->second == expectedVal);
            bool parentActive = conditionStack.back();
            conditionStack.push_back(parentActive && cond);
            elseStack.push_back(false);
            continue;
        } else if (std::regex_search(trimmed, match, ifNeqRegex)) {
            std::string varName = match[1].str();
            std::string notVal = match[2].str();
            auto it = m_macros.find(varName);
            bool cond = (it != m_macros.end() && it->second != notVal);
            bool parentActive = conditionStack.back();
            conditionStack.push_back(parentActive && cond);
            elseStack.push_back(false);
            continue;
        } else if (std::regex_search(trimmed, match, ifNotDefinedRegex)) {
            std::string varName = match[1].str();
            auto it = m_macros.find(varName);
            bool cond = (it == m_macros.end() || it->second.empty() || it->second == "0");
            bool parentActive = conditionStack.back();
            conditionStack.push_back(parentActive && cond);
            elseStack.push_back(false);
            continue;
        } else if (std::regex_search(trimmed, match, ifDefinedRegex)) {
            std::string varName = match[1].str();
            auto it = m_macros.find(varName);
            bool cond = (it != m_macros.end() && !it->second.empty() && it->second != "0");
            bool parentActive = conditionStack.back();
            conditionStack.push_back(parentActive && cond);
            elseStack.push_back(false);
            continue;
        } else if (trimmed.rfind("#else", 0) == 0) {
            if (conditionStack.size() > 1 && !elseStack.back()) {
                bool current = conditionStack.back();
                conditionStack.pop_back();
                bool parentActive = conditionStack.back();
                conditionStack.push_back(parentActive && !current);
                elseStack.back() = true;
            }
            continue;
        } else if (trimmed.rfind("#endif", 0) == 0) {
            if (conditionStack.size() > 1) {
                conditionStack.pop_back();
                elseStack.pop_back();
            }
            continue;
        }

        if (conditionStack.back()) {
            output << line << "\n";
        }
    }

    return output.str();
}

static SkinElementType parseType(const QString& tag) {
    if (tag == "Static") return SkinElementType::Static;
    if (tag == "Button") return SkinElementType::Button;
    if (tag == "Slider") return SkinElementType::Slider;
    if (tag == "Label") return SkinElementType::Label;
    if (tag == "Layout") return SkinElementType::Layout;
    if (tag == "Image") return SkinElementType::Image;
    if (tag == "SubImage") return SkinElementType::SubImage;
    if (tag == "ImageReplace") return SkinElementType::ImageReplace;
    if (tag == "PlayPauseWidget") return SkinElementType::PlayPauseWidget;
    return SkinElementType::Unknown;
}

static void addAttrs(QSet<QString>& set, std::initializer_list<QString> list) {
    for (const auto& item : list) {
        set.insert(item);
    }
}

static QSet<QString> getRecognizedAttributes(SkinElementType type) {
    static const QSet<QString> commonAttrs = {
        "CmdID", "AltCmdID", "Tooltip", "Align", "Alignment", "Width", "Height",
        "LeftMargin", "RightMargin", "TopMargin", "BottomMargin",
        "ImageLeft", "ImageTop", "ImageWidth", "ImageHeight",
        "VisParentMinWidth", "VisMinLeft", "AutoVisible", "AutoSize",
        "Image", "AlphaMode"
    };

    QSet<QString> attrs = commonAttrs;
    switch (type) {
        case SkinElementType::Button:
            addAttrs(attrs, {"DownFlag", "AltImageLeft", "AltImageTop", "BackImageLeft", "BackImageTop"});
            break;
        case SkinElementType::Static:
            addAttrs(attrs, {"IsTitleBar", "BackImageLeft", "BackImageTop"});
            break;
        case SkinElementType::Slider:
            addAttrs(attrs, {"ThumbImageLeft", "ThumbImageTop", "ThumbWidth", "ThumbHeight", "BackImageLeft", "BackImageTop"});
            break;
        case SkinElementType::Label:
            addAttrs(attrs, {
                "Text", "FontName", "FontSize", "ColorX", "ColorY",
                "OverColorX", "OverColorY", "PushColorX", "PushColorY",
                "DimTextColorX", "DimTextColorY", "FontColorLeft", "FontColorTop",
                "VertAlignment", "HorzAlignment"
            });
            break;
        case SkinElementType::PlayPauseWidget:
            addAttrs(attrs, {
                "PlayImageLeft", "PlayImageTop", "PlayImageWidth", "PlayImageHeight",
                "PauseImageLeft", "PauseImageTop", "PauseImageWidth", "PauseImageHeight"
            });
            break;
        default:
            break;
    }
    return attrs;
}

bool SkinParser::parseFile(const std::string& filePath, std::shared_ptr<SkinElementNode>& rootOut) {
    QFile file(QString::fromStdString(filePath));
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        Logger::error("Failed to open skin file: " + filePath);
        m_diagnostics.append(QString("Cannot open file: %1").arg(QString::fromStdString(filePath)));
        return false;
    }
    QByteArray data = file.readAll();
    file.close();

    return parseXmlString(data.toStdString(), rootOut);
}

bool SkinParser::parseXmlString(const std::string& xmlContent, std::shared_ptr<SkinElementNode>& rootOut) {
    std::string processed = preprocessMacros(xmlContent);

    // Strip any <?xml ... ?> or <?XML ... ?> declaration before wrapping with <SkinRoot>
    std::string lowerProcessed = processed;
    std::transform(lowerProcessed.begin(), lowerProcessed.end(), lowerProcessed.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    size_t xmlDeclStart = lowerProcessed.find("<?xml");
    if (xmlDeclStart != std::string::npos) {
        size_t xmlDeclEnd = processed.find("?>", xmlDeclStart);
        if (xmlDeclEnd != std::string::npos) {
            processed.erase(xmlDeclStart, (xmlDeclEnd + 2) - xmlDeclStart);
        }
    }

    // Wrap with root tag to ensure valid XML stream
    std::string wrappedXml = "<SkinRoot>" + processed + "</SkinRoot>";

    QXmlStreamReader xml(QString::fromUtf8(wrappedXml.c_str()));
    // Prohibit external entity fetching (XXE security requirement)
    xml.setEntityResolver(nullptr);

    struct AtlasScope {
        std::string atlas{"Main.png"};
        int alphaMode{1};
    };
    std::vector<AtlasScope> atlasStack;
    atlasStack.push_back({"Main.png", 1});

    std::vector<std::shared_ptr<SkinElementNode>> nodeStack;

    rootOut = std::make_shared<SkinElementNode>();
    rootOut->tag = "SkinRoot";
    nodeStack.push_back(rootOut);

    while (!xml.atEnd()) {
        QXmlStreamReader::TokenType token = xml.readNext();

        if (token == QXmlStreamReader::StartElement) {
            QString name = xml.name().toString();
            if (name == "SkinRoot") continue;

            auto node = std::make_shared<SkinElementNode>();
            node->tag = name.toStdString();
            node->type = parseType(name);
            node->lineNumber = static_cast<int>(xml.lineNumber());
            node->columnNumber = static_cast<int>(xml.columnNumber());

            // Inherit active atlas and alpha mode from scoped stack
            node->activeAtlas = atlasStack.back().atlas;
            node->alphaMode = atlasStack.back().alphaMode;

            QXmlStreamAttributes attrs = xml.attributes();
            QSet<QString> recognized = getRecognizedAttributes(node->type);

            // Record all attributes and audit unrecognized attributes
            for (const auto& attr : attrs) {
                QString aName = attr.name().toString();
                QString aVal = attr.value().toString();
                node->attributes[aName.toStdString()] = aVal.toStdString();

                if (!recognized.contains(aName)) {
                    node->unsupportedAttributes.push_back(aName.toStdString());
                    m_diagnostics.append(QString("[Line %1, Col %2] Unsupported attribute '%3' on <%4>")
                                             .arg(node->lineNumber)
                                             .arg(node->columnNumber)
                                             .arg(aName)
                                             .arg(name));
                }
            }

            // Atlas overrides for <ImageReplace>
            if (node->type == SkinElementType::ImageReplace) {
                AtlasScope newScope = atlasStack.back();
                if (attrs.hasAttribute("Image")) {
                    newScope.atlas = attrs.value("Image").toString().toStdString();
                }
                if (attrs.hasAttribute("AlphaMode")) {
                    newScope.alphaMode = attrs.value("AlphaMode").toInt();
                }
                atlasStack.push_back(newScope);
                node->activeAtlas = newScope.atlas;
                node->alphaMode = newScope.alphaMode;
            }

            if (attrs.hasAttribute("CmdID")) node->cmdId = attrs.value("CmdID").toString().toStdString();
            if (attrs.hasAttribute("AltCmdID")) node->altCmdId = attrs.value("AltCmdID").toString().toStdString();
            if (attrs.hasAttribute("Tooltip")) node->tooltip = attrs.value("Tooltip").toString().toStdString();
            if (attrs.hasAttribute("Align")) node->align = attrs.value("Align").toString().toStdString();
            if (attrs.hasAttribute("Alignment")) node->alignment = attrs.value("Alignment").toInt();

            if (attrs.hasAttribute("Text")) node->text = attrs.value("Text").toString().toStdString();
            if (attrs.hasAttribute("FontName")) node->fontName = attrs.value("FontName").toString().toStdString();
            if (attrs.hasAttribute("FontSize")) node->fontSize = attrs.value("FontSize").toInt();

            if (attrs.hasAttribute("Width")) node->width = attrs.value("Width").toInt();
            if (attrs.hasAttribute("Height")) node->height = attrs.value("Height").toInt();
            if (attrs.hasAttribute("LeftMargin")) node->leftMargin = attrs.value("LeftMargin").toInt();
            if (attrs.hasAttribute("RightMargin")) node->rightMargin = attrs.value("RightMargin").toInt();
            if (attrs.hasAttribute("TopMargin")) node->topMargin = attrs.value("TopMargin").toInt();
            if (attrs.hasAttribute("BottomMargin")) node->bottomMargin = attrs.value("BottomMargin").toInt();

            if (attrs.hasAttribute("ImageLeft")) node->imageLeft = attrs.value("ImageLeft").toInt();
            if (attrs.hasAttribute("ImageTop")) node->imageTop = attrs.value("ImageTop").toInt();
            if (attrs.hasAttribute("ImageWidth")) node->imageWidth = attrs.value("ImageWidth").toInt();
            if (attrs.hasAttribute("ImageHeight")) node->imageHeight = attrs.value("ImageHeight").toInt();

            if (attrs.hasAttribute("AltImageLeft")) node->altImageLeft = attrs.value("AltImageLeft").toInt();
            if (attrs.hasAttribute("AltImageTop")) node->altImageTop = attrs.value("AltImageTop").toInt();

            if (attrs.hasAttribute("BackImageLeft")) node->backImageLeft = attrs.value("BackImageLeft").toInt();
            if (attrs.hasAttribute("BackImageTop")) node->backImageTop = attrs.value("BackImageTop").toInt();

            if (attrs.hasAttribute("ThumbImageLeft")) node->thumbImageLeft = attrs.value("ThumbImageLeft").toInt();
            if (attrs.hasAttribute("ThumbImageTop")) node->thumbImageTop = attrs.value("ThumbImageTop").toInt();
            if (attrs.hasAttribute("ThumbWidth")) node->thumbWidth = attrs.value("ThumbWidth").toInt();
            if (attrs.hasAttribute("ThumbHeight")) node->thumbHeight = attrs.value("ThumbHeight").toInt();

            // Palette sampling coordinates
            if (attrs.hasAttribute("ColorX")) node->colorX = attrs.value("ColorX").toInt();
            if (attrs.hasAttribute("ColorY")) node->colorY = attrs.value("ColorY").toInt();
            if (attrs.hasAttribute("OverColorX")) node->overColorX = attrs.value("OverColorX").toInt();
            if (attrs.hasAttribute("OverColorY")) node->overColorY = attrs.value("OverColorY").toInt();
            if (attrs.hasAttribute("PushColorX")) node->pushColorX = attrs.value("PushColorX").toInt();
            if (attrs.hasAttribute("PushColorY")) node->pushColorY = attrs.value("PushColorY").toInt();
            if (attrs.hasAttribute("DimTextColorX")) node->dimColorX = attrs.value("DimTextColorX").toInt();
            if (attrs.hasAttribute("DimTextColorY")) node->dimColorY = attrs.value("DimTextColorY").toInt();
            if (attrs.hasAttribute("FontColorLeft")) node->colorX = attrs.value("FontColorLeft").toInt();
            if (attrs.hasAttribute("FontColorTop")) node->colorY = attrs.value("FontColorTop").toInt();

            // Responsive layout thresholds
            if (attrs.hasAttribute("VisParentMinWidth")) node->visParentMinWidth = attrs.value("VisParentMinWidth").toInt();
            if (attrs.hasAttribute("VisMinLeft")) node->visMinLeft = attrs.value("VisMinLeft").toInt();

            // Checkable state and flags
            if (attrs.hasAttribute("DownFlag")) node->downFlag = attrs.value("DownFlag").toInt();
            if (attrs.hasAttribute("IsTitleBar")) node->isTitleBar = (attrs.value("IsTitleBar").toInt() == 1);
            if (attrs.hasAttribute("AutoSize")) node->autoSize = (attrs.value("AutoSize").toInt() == 1);
            if (attrs.hasAttribute("AutoVisible")) node->autoVisible = true;

            // PlayPauseWidget specific coordinates
            if (node->type == SkinElementType::PlayPauseWidget) {
                if (attrs.hasAttribute("PlayImageLeft")) node->playImageLeft = attrs.value("PlayImageLeft").toInt();
                if (attrs.hasAttribute("PlayImageTop")) node->playImageTop = attrs.value("PlayImageTop").toInt();
                if (attrs.hasAttribute("PlayImageWidth")) node->playImageWidth = attrs.value("PlayImageWidth").toInt();
                if (attrs.hasAttribute("PlayImageHeight")) node->playImageHeight = attrs.value("PlayImageHeight").toInt();
                if (attrs.hasAttribute("PauseImageLeft")) node->pauseImageLeft = attrs.value("PauseImageLeft").toInt();
                if (attrs.hasAttribute("PauseImageTop")) node->pauseImageTop = attrs.value("PauseImageTop").toInt();
                if (attrs.hasAttribute("PauseImageWidth")) node->pauseImageWidth = attrs.value("PauseImageWidth").toInt();
                if (attrs.hasAttribute("PauseImageHeight")) node->pauseImageHeight = attrs.value("PauseImageHeight").toInt();
            }

            nodeStack.back()->children.push_back(node);
            nodeStack.push_back(node);
        } else if (token == QXmlStreamReader::EndElement) {
            QString name = xml.name().toString();
            if (name == "SkinRoot") continue;

            if (name == "ImageReplace" && atlasStack.size() > 1) {
                atlasStack.pop_back();
            }

            if (!nodeStack.empty()) {
                nodeStack.pop_back();
            }
        }
    }

    if (xml.hasError()) {
        QString err = QString("XML parsing error at line %1, col %2: %3")
                          .arg(xml.lineNumber())
                          .arg(xml.columnNumber())
                          .arg(xml.errorString());
        m_diagnostics.append(err);
        Logger::warning(err.toStdString());
        return false;
    }

    return true;
}

} // namespace Jonaki
