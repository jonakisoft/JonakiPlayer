#include "FilterManagerDialog.h"
#include "../playback/IPlaybackEngine.h"
#include "../theme/ThemeManager.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFormLayout>
#include <QGroupBox>

namespace Jonaki {

FilterManagerDialog::FilterManagerDialog(IPlaybackEngine* engine,
                                         const QStringList& activeShaders,
                                         QWidget* parent)
    : QDialog(parent)
    , m_engine(engine)
    , m_activeShaders(activeShaders) {
    setWindowTitle("Manage Active Filters (Ctrl+F)");
    resize(480, 400);
    setupUi();
    refreshState();
    if (auto model = ThemeManager::instance().activeModel()) {
        applyTheme(*model);
    }
}

void FilterManagerDialog::setupUi() {
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(10, 10, 10, 10);
    root->setSpacing(8);

    auto* grpPipe = new QGroupBox("Active Playback Pipeline", this);
    auto* form = new QFormLayout(grpPipe);
    m_lblDemuxer = new QLabel(grpPipe);
    m_lblVideoDec = new QLabel(grpPipe);
    m_lblAudioDec = new QLabel(grpPipe);
    m_lblAudioFilters = new QLabel(grpPipe);
    m_lblAudioFilters->setWordWrap(true);
    m_lblVideoFilters = new QLabel(grpPipe);
    m_lblVideoFilters->setWordWrap(true);
    form->addRow("Demuxer / Splitter:", m_lblDemuxer);
    form->addRow("Video Decoder:", m_lblVideoDec);
    form->addRow("Audio Decoder:", m_lblAudioDec);
    form->addRow("Audio Filter Graph:", m_lblAudioFilters);
    form->addRow("Video Filter Graph:", m_lblVideoFilters);
    root->addWidget(grpPipe);

    auto* grpShaders = new QGroupBox("Active GLSL Pixel Shader Stack", this);
    auto* vSh = new QVBoxLayout(grpShaders);
    m_shaderList = new QListWidget(grpShaders);
    vSh->addWidget(m_shaderList);
    root->addWidget(grpShaders, 1);

    auto* btnRow = new QHBoxLayout();
    auto* btnClearAudio = new QPushButton("Clear Audio Filters", this);
    auto* btnClearVideo = new QPushButton("Clear Video Filters", this);
    auto* btnClearShaders = new QPushButton("Clear Shaders", this);
    auto* btnClose = new QPushButton("Close", this);

    connect(btnClearAudio, &QPushButton::clicked, this, [this]() {
        emit clearAudioFiltersRequested();
        refreshState();
    });
    connect(btnClearVideo, &QPushButton::clicked, this, [this]() {
        emit clearVideoFiltersRequested();
        refreshState();
    });
    connect(btnClearShaders, &QPushButton::clicked, this, [this]() {
        emit clearShadersRequested();
        m_activeShaders.clear();
        refreshState();
    });
    connect(btnClose, &QPushButton::clicked, this, &QDialog::accept);

    btnRow->addWidget(btnClearAudio);
    btnRow->addWidget(btnClearVideo);
    btnRow->addWidget(btnClearShaders);
    btnRow->addStretch();
    btnRow->addWidget(btnClose);
    root->addLayout(btnRow);
}

void FilterManagerDialog::refreshState() {
    if (!m_engine) return;
    MediaDetailedInfo info = m_engine->getDetailedMediaInfo();
    m_lblDemuxer->setText(info.demuxer.empty() ? "(None / Idle)" : QString::fromStdString(info.demuxer));

    QString vDec = info.videoCodec.empty() ? "(None)" : QString::fromStdString(info.videoCodec);
    if (!info.hwdecCurrent.empty() && info.hwdecCurrent != "no") {
        vDec += QString(" [HW: %1]").arg(QString::fromStdString(info.hwdecCurrent));
    } else if (!info.videoCodec.empty()) {
        vDec += " [Software]";
    }
    m_lblVideoDec->setText(vDec);
    m_lblAudioDec->setText(info.audioCodec.empty() ? "(None)" : QString::fromStdString(info.audioCodec));

    std::string af = m_engine->getActiveAudioFilterString();
    std::string vf = m_engine->getActiveVideoFilterString();
    m_lblAudioFilters->setText(af.empty() ? "(None)" : QString::fromStdString(af));
    m_lblVideoFilters->setText(vf.empty() ? "(None)" : QString::fromStdString(vf));

    m_shaderList->clear();
    if (m_activeShaders.isEmpty()) {
        m_shaderList->addItem("(No Active Pixel Shaders)");
    } else {
        for (const QString& s : m_activeShaders) {
            m_shaderList->addItem(s);
        }
    }
}

void FilterManagerDialog::applyTheme(const SkinThemeModel& model) {
    const auto& p = model.palette;
    QString bg = p.windowBackground.isValid() ? p.windowBackground.name() : "#1e1e24";
    QString fg = p.primaryText.isValid() ? p.primaryText.name() : "#e2e2e8";
    QString border = p.borderColor.isValid() ? p.borderColor.name() : "#383842";
    QString listBg = p.playlistBackground.isValid() ? p.playlistBackground.name() : "#15151a";
    QString btnBg = p.buttonHoverBackground.isValid() ? p.buttonHoverBackground.name() : "#2a2a32";
    QString accent = p.accentColor.isValid() ? p.accentColor.name() : "#f0b414";

    setStyleSheet(QString(
        "QDialog { background: %1; color: %2; font-family: 'Segoe UI', sans-serif; font-size: 9pt; } "
        "QGroupBox { border: 1px solid %3; border-radius: 4px; margin-top: 8px; padding-top: 10px; font-weight: bold; } "
        "QGroupBox::title { subcontrol-origin: margin; left: 8px; padding: 0 4px; color: %6; } "
        "QLabel { color: %2; font-weight: normal; } "
        "QListWidget { background: %4; color: %2; border: 1px solid %3; } "
        "QPushButton { background: %5; color: %2; border: 1px solid %3; border-radius: 3px; padding: 4px 10px; } "
        "QPushButton:hover { border-color: %6; }"
    ).arg(bg, fg, border, listBg, btnBg, accent));
}

} // namespace Jonaki
