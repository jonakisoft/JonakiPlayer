#include "AbRepeatListDialog.h"
#include "../playback/IPlaybackEngine.h"
#include "../theme/ThemeManager.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFormLayout>
#include <QGroupBox>
#include <QHeaderView>
#include <QPushButton>

namespace Jonaki {

static QString fmtAbMs(int64_t ms) {
    if (ms < 0) ms = 0;
    int sec = static_cast<int>(ms / 1000);
    return QString::asprintf("%02d:%02d:%02d.%01d", sec / 3600, (sec % 3600) / 60, sec % 60, static_cast<int>((ms % 1000) / 100));
}

AbRepeatListDialog::AbRepeatListDialog(IPlaybackEngine* engine,
                                       const QString& mediaPath,
                                       QWidget* parent)
    : QDialog(parent)
    , m_engine(engine)
    , m_mediaPath(mediaPath) {
    setupUi();
    if (auto m = ThemeManager::instance().activeModel()) {
        const auto& p = m->palette;
        QString bg = p.windowBackground.isValid() ? p.windowBackground.name() : "#1e1e24";
        QString fg = p.primaryText.isValid() ? p.primaryText.name() : "#e2e2e8";
        QString listBg = p.playlistBackground.isValid() ? p.playlistBackground.name() : "#15151a";
        QString border = p.borderColor.isValid() ? p.borderColor.name() : "#383842";
        setStyleSheet(QString("QDialog { background: %1; color: %2; } "
                              "QGroupBox { border: 1px solid %4; margin-top: 8px; padding-top: 8px; font-weight: 600; color: %2; } "
                              "QLabel { color: %2; } "
                              "QTableWidget { background: %3; color: %2; gridline-color: %4; border: 1px solid %4; }")
                          .arg(bg, fg, listBg, border));
    }
    reloadSections();
}

void AbRepeatListDialog::setupUi() {
    setWindowTitle("A-B Repeat Sections & Loop Count (Shift+\\)");
    resize(560, 400);

    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(10, 10, 10, 10);
    root->setSpacing(8);

    auto* grpCur = new QGroupBox("Active A-B Repeat Configuration", this);
    auto* fCur = new QFormLayout(grpCur);
    m_lblActiveRange = new QLabel("-", grpCur);
    if (m_engine) {
        double a = m_engine->getLoopPointA();
        double b = m_engine->getLoopPointB();
        if (a >= 0.0 && b > a) {
            m_lblActiveRange->setText(QString("%1  ->  %2 (%3)")
                                          .arg(fmtAbMs(static_cast<int64_t>(a * 1000)),
                                               fmtAbMs(static_cast<int64_t>(b * 1000)),
                                               m_engine->isLoopActive() ? "Active" : "Paused"));
        } else {
            m_lblActiveRange->setText("No A-B range set (press [ and ] first)");
        }
    }

    m_spnLoopCount = new QSpinBox(grpCur);
    m_spnLoopCount->setRange(0, 99);
    m_spnLoopCount->setSpecialValueText("Infinite");
    if (m_engine) m_spnLoopCount->setValue(m_engine->getLoopRepeatCount());

    m_spnEndDelayMs = new QSpinBox(grpCur);
    m_spnEndDelayMs->setRange(0, 10000);
    m_spnEndDelayMs->setSingleStep(100);
    m_spnEndDelayMs->setSuffix(" ms");

    fCur->addRow("Current Range:", m_lblActiveRange);
    fCur->addRow("No. of Loops:", m_spnLoopCount);
    fCur->addRow("End Delay (saved sections):", m_spnEndDelayMs);
    root->addWidget(grpCur);

    auto* actRow = new QHBoxLayout();
    auto* btnSaveCur = new QPushButton("Save Current A-B to List", this);
    auto* btnApplyCount = new QPushButton("Apply Loop Count", this);
    auto* btnShiftLeft = new QPushButton("Shift -1s", this);
    auto* btnShiftRight = new QPushButton("Shift +1s", this);
    actRow->addWidget(btnSaveCur);
    actRow->addWidget(btnApplyCount);
    actRow->addWidget(btnShiftLeft);
    actRow->addWidget(btnShiftRight);
    root->addLayout(actRow);

    m_table = new QTableWidget(0, 5, this);
    m_table->setHorizontalHeaderLabels({"Start (A)", "End (B)", "Loops", "End Delay", "Section Title"});
    m_table->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    m_table->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    m_table->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    m_table->horizontalHeader()->setSectionResizeMode(3, QHeaderView::ResizeToContents);
    m_table->horizontalHeader()->setStretchLastSection(true);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    root->addWidget(m_table, 1);

    auto* bot = new QHBoxLayout();
    auto* btnActivate = new QPushButton("Activate & Seek", this);
    auto* btnDelete = new QPushButton("Remove Selected", this);
    auto* btnClose = new QPushButton("Close", this);
    bot->addWidget(btnActivate);
    bot->addWidget(btnDelete);
    bot->addStretch();
    bot->addWidget(btnClose);
    root->addLayout(bot);

    connect(btnApplyCount, &QPushButton::clicked, this, [this]() {
        if (m_engine) {
            m_engine->setLoopRepeatCount(m_spnLoopCount->value());
            m_engine->showOsdMessage(m_spnLoopCount->value() == 0
                                         ? "A-B Loops: Infinite"
                                         : "A-B Loops: " + std::to_string(m_spnLoopCount->value()));
        }
    });
    connect(btnShiftLeft, &QPushButton::clicked, this, [this]() {
        if (m_engine) m_engine->shiftLoopRange(-1.0);
    });
    connect(btnShiftRight, &QPushButton::clicked, this, [this]() {
        if (m_engine) m_engine->shiftLoopRange(+1.0);
    });
    connect(btnSaveCur, &QPushButton::clicked, this, [this]() {
        if (!m_engine || m_mediaPath.isEmpty()) return;
        double a = m_engine->getLoopPointA();
        double b = m_engine->getLoopPointB();
        if (a < 0.0 || b <= a) return;
        MediaRepeatSection sec;
        sec.startMs = static_cast<int64_t>(a * 1000.0);
        sec.endMs = static_cast<int64_t>(b * 1000.0);
        sec.loopCount = m_spnLoopCount->value();
        sec.delayMs = m_spnEndDelayMs->value();
        BookmarkManager::addRepeatSection(m_mediaPath, sec);
        reloadSections();
        emit sectionsModified();
    });
    connect(btnActivate, &QPushButton::clicked, this, [this]() {
        int r = m_table->currentRow();
        if (m_engine && r >= 0 && r < static_cast<int>(m_sections.size())) {
            const auto& sec = m_sections[r];
            m_engine->setLoopRange(sec.startMs / 1000.0, sec.endMs / 1000.0, sec.loopCount);
            m_engine->seek(sec.startMs / 1000.0, true);
            emit sectionsModified();
        }
    });
    connect(m_table, &QTableWidget::cellDoubleClicked, this, [btnActivate](int, int) { btnActivate->click(); });
    connect(btnDelete, &QPushButton::clicked, this, [this]() {
        int r = m_table->currentRow();
        if (r >= 0 && r < static_cast<int>(m_sections.size())) {
            BookmarkManager::removeRepeatSection(m_mediaPath, r);
            reloadSections();
            emit sectionsModified();
        }
    });
    connect(btnClose, &QPushButton::clicked, this, &QDialog::accept);
}

void AbRepeatListDialog::reloadSections() {
    m_sections = BookmarkManager::loadRepeatSections(m_mediaPath);
    m_table->setRowCount(0);
    for (const auto& s : m_sections) {
        int r = m_table->rowCount();
        m_table->insertRow(r);
        m_table->setItem(r, 0, new QTableWidgetItem(fmtAbMs(s.startMs)));
        m_table->setItem(r, 1, new QTableWidgetItem(fmtAbMs(s.endMs)));
        m_table->setItem(r, 2, new QTableWidgetItem(s.loopCount == 0 ? "Inf" : QString::number(s.loopCount)));
        m_table->setItem(r, 3, new QTableWidgetItem(QString("%1 ms").arg(s.delayMs)));
        m_table->setItem(r, 4, new QTableWidgetItem(s.title));
    }
}

} // namespace Jonaki
