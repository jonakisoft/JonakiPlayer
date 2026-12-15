#pragma once

#include <QDialog>
#include <QListWidget>
#include <QTabWidget>
#include <QStringList>

namespace Jonaki {

class IPlaybackEngine;

/**
 * @brief Clean-room Pre-Resize / Post-Resize GLSL Pixel Shader Stack Editor (Shift+P / Ctrl+Alt+P).
 */
class ShaderStackDialog : public QDialog {
    Q_OBJECT

public:
    explicit ShaderStackDialog(IPlaybackEngine* engine,
                               const QString& shaderDir,
                               const QStringList& availableShaders,
                               int initialTab = 0,
                               QWidget* parent = nullptr);

signals:
    void shaderStacksApplied(const QStringList& preResize, const QStringList& postResize);

private:
    void setupUi(int initialTab);
    void populateAvailable();
    void applyStacks();
    QListWidget* activeTargetList() const;

    IPlaybackEngine* m_engine = nullptr;
    QString m_shaderDir;
    QStringList m_availableShaders;
    QTabWidget* m_tabs = nullptr;
    QListWidget* m_lstAvailable = nullptr;
    QListWidget* m_lstPre = nullptr;
    QListWidget* m_lstPost = nullptr;
};

} // namespace Jonaki
