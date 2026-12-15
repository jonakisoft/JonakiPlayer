#pragma once

#include <QDialog>
#include <QListWidget>
#include <QLineEdit>
#include <QCheckBox>
#include <QLabel>

namespace Jonaki {

/**
 * @brief PotPlayer-style File Navigator Overlay (F12) for fast keyboard/mouse media browsing.
 */
class FileNavigatorDialog : public QDialog {
    Q_OBJECT

public:
    explicit FileNavigatorDialog(const QStringList& favorites,
                                 const QStringList& recentFiles,
                                 const QString& initialDir = QString(),
                                 QWidget* parent = nullptr);

signals:
    void playPathRequested(const QString& path);
    void enqueuePathRequested(const QString& path);

private:
    void setupUi(const QString& initialDir);
    void navigateToFolder(const QString& dirPath);
    void showSpecialList(const QString& label, const QStringList& paths);
    void activateCurrentItem(bool enqueueOnly);
    void navigateUp();

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

    QStringList m_favorites;
    QStringList m_recentFiles;
    QString m_currentDir;
    bool m_specialMode = false;
    QStringList m_specialPaths;

    QListWidget* m_lstPlaces = nullptr;
    QListWidget* m_lstFiles = nullptr;
    QLineEdit* m_txtFilter = nullptr;
    QLabel* m_lblPath = nullptr;
    QCheckBox* m_chkKeepOpen = nullptr;
};

} // namespace Jonaki
