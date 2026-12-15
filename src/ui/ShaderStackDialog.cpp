#include "ShaderStackDialog.h"
#include "../playback/IPlaybackEngine.h"
#include "../theme/ThemeManager.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QPushButton>
#include <QLabel>
#include <QFileInfo>
#include <QDir>
#include <algorithm>

namespace Jonaki {

ShaderStackDialog::ShaderStackDialog(IPlaybackEngine* engine,
                                     const QString& shaderDir,
                                     const QStringList& availableShaders,
                                     int initialTab,
                                     QWidget* parent)
    : QDialog(parent)
    , m_engine(engine)
    , m_shaderDir(shaderDir)
    , m_availableShaders(availableShaders) {
    setupUi(initialTab);
    if (auto m = ThemeManager::instance().activeModel()) {
        const auto& p = m->palette;
        QString bg = p.windowBackground.isValid() ? p.windowBackground.name() : "#1e1e24";
        QString fg = p.primaryText.isValid() ? p.primaryText.name() : "#e2e2e8";
        QString listBg = p.playlistBackground.isValid() ? p.playlistBackground.name() : "#15151a";
        QString border = p.borderColor.isValid() ? p.borderColor.name() : "#383842";
        setStyleSheet(QString("QDialog { background: %1; color: %2; } "
                              "QLabel { color: %2; } "
                              "QListWidget { background: %3; color: %2; border: 1px solid %4; }")
                          .arg(bg, fg, listBg, border));
    }
}

void ShaderStackDialog::setupUi(int initialTab) {
    setWindowTitle("Pixel Shader Stack & Order (Pre-Resize / Post-Resize)");
    resize(660, 420);

    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(10, 10, 10, 10);
    root->setSpacing(8);

    auto* cols = new QHBoxLayout();
    auto* leftBox = new QVBoxLayout();
    leftBox->addWidget(new QLabel("Available GLSL Shaders:", this));
    m_lstAvailable = new QListWidget(this);
    populateAvailable();
    leftBox->addWidget(m_lstAvailable, 1);
    cols->addLayout(leftBox, 1);

    auto* midBtns = new QVBoxLayout();
    midBtns->addStretch();
    auto* btnAdd = new QPushButton("Add ->", this);
    auto* btnRemove = new QPushButton("<- Remove", this);
    auto* btnUp = new QPushButton("Move Up", this);
    auto* btnDown = new QPushButton("Move Down", this);
    auto* btnClear = new QPushButton("Clear All", this);
    for (auto* b : {btnAdd, btnRemove, btnUp, btnDown, btnClear}) {
        midBtns->addWidget(b);
    }
    midBtns->addStretch();
    cols->addLayout(midBtns);

    m_tabs = new QTabWidget(this);
    m_lstPre = new QListWidget(this);
    m_lstPost = new QListWidget(this);
    m_tabs->addTab(m_lstPre, "Pre-Resize Shaders (Shift+P)");
    m_tabs->addTab(m_lstPost, "Post-Resize Shaders (Ctrl+Alt+P)");
    m_tabs->setCurrentIndex(std::clamp(initialTab, 0, 1));
    cols->addWidget(m_tabs, 1);
    root->addLayout(cols, 1);

    if (m_engine) {
        for (const auto& s : m_engine->getPreResizeShaders()) {
            QString path = QString::fromStdString(s);
            auto* it = new QListWidgetItem(QFileInfo(path).fileName());
            it->setData(Qt::UserRole, path);
            m_lstPre->addItem(it);
        }
        for (const auto& s : m_engine->getPostResizeShaders()) {
            QString path = QString::fromStdString(s);
            auto* it = new QListWidgetItem(QFileInfo(path).fileName());
            it->setData(Qt::UserRole, path);
            m_lstPost->addItem(it);
        }
    }

    auto* bot = new QHBoxLayout();
    auto* btnApply = new QPushButton("Apply", this);
    auto* btnOk = new QPushButton("OK", this);
    auto* btnCancel = new QPushButton("Cancel", this);
    bot->addStretch();
    bot->addWidget(btnApply);
    bot->addWidget(btnOk);
    bot->addWidget(btnCancel);
    root->addLayout(bot);

    connect(btnAdd, &QPushButton::clicked, this, [this]() {
        auto* src = m_lstAvailable->currentItem();
        auto* dst = activeTargetList();
        if (!src || !dst) return;
        QString full = src->data(Qt::UserRole).toString();
        auto* item = new QListWidgetItem(src->text());
        item->setData(Qt::UserRole, full);
        dst->addItem(item);
    });
    connect(m_lstAvailable, &QListWidget::itemDoubleClicked, this, [btnAdd](QListWidgetItem*) { btnAdd->click(); });

    connect(btnRemove, &QPushButton::clicked, this, [this]() {
        auto* dst = activeTargetList();
        if (!dst) return;
        int row = dst->currentRow();
        if (row >= 0) delete dst->takeItem(row);
    });
    connect(btnUp, &QPushButton::clicked, this, [this]() {
        auto* dst = activeTargetList();
        if (!dst) return;
        int row = dst->currentRow();
        if (row > 0) {
            auto* it = dst->takeItem(row);
            dst->insertItem(row - 1, it);
            dst->setCurrentRow(row - 1);
        }
    });
    connect(btnDown, &QPushButton::clicked, this, [this]() {
        auto* dst = activeTargetList();
        if (!dst) return;
        int row = dst->currentRow();
        if (row >= 0 && row + 1 < dst->count()) {
            auto* it = dst->takeItem(row);
            dst->insertItem(row + 1, it);
            dst->setCurrentRow(row + 1);
        }
    });
    connect(btnClear, &QPushButton::clicked, this, [this]() {
        m_lstPre->clear();
        m_lstPost->clear();
    });
    connect(btnApply, &QPushButton::clicked, this, &ShaderStackDialog::applyStacks);
    connect(btnOk, &QPushButton::clicked, this, [this]() {
        applyStacks();
        accept();
    });
    connect(btnCancel, &QPushButton::clicked, this, &QDialog::reject);
}

void ShaderStackDialog::populateAvailable() {
    for (const QString& fn : m_availableShaders) {
        QString full = QDir(m_shaderDir).filePath(fn);
        auto* it = new QListWidgetItem(fn);
        it->setData(Qt::UserRole, full);
        m_lstAvailable->addItem(it);
    }
}

QListWidget* ShaderStackDialog::activeTargetList() const {
    return (m_tabs && m_tabs->currentIndex() == 0) ? m_lstPre : m_lstPost;
}

void ShaderStackDialog::applyStacks() {
    QStringList preList, postList;
    std::vector<std::string> preVec, postVec;
    for (int i = 0; i < m_lstPre->count(); ++i) {
        QString p = m_lstPre->item(i)->data(Qt::UserRole).toString();
        preList.append(p);
        preVec.push_back(p.toStdString());
    }
    for (int i = 0; i < m_lstPost->count(); ++i) {
        QString p = m_lstPost->item(i)->data(Qt::UserRole).toString();
        postList.append(p);
        postVec.push_back(p.toStdString());
    }
    if (m_engine) {
        m_engine->setGlslShaderStacks(preVec, postVec);
    }
    emit shaderStacksApplied(preList, postList);
}

} // namespace Jonaki
