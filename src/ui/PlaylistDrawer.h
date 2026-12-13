#pragma once

#include <QWidget>
#include <QListView>
#include <QLineEdit>
#include <QPushButton>
#include <QLabel>
#include <QVBoxLayout>
#include <QSortFilterProxyModel>
#include "SkinThemeModel.h"

namespace Jonaki {

class PlaylistController;

/**
 * @brief PotPlayer-style dockable / collapsible right-side playlist panel.
 * Default width 280px, toggled via F8.
 */
class PlaylistDrawer : public QWidget {
    Q_OBJECT

public:
    explicit PlaylistDrawer(PlaylistController* controller, QWidget* parent = nullptr);
    ~PlaylistDrawer() override = default;

    void applyTheme(const SkinThemeModel& model);

signals:
    void closeRequested();

protected:
    void dragEnterEvent(QDragEnterEvent* event) override;
    void dropEvent(QDropEvent* event) override;

private:
    void setupUi();
    void moveSelected(int delta);
    void sortPlaylist();

    PlaylistController* m_controller = nullptr;
    QSortFilterProxyModel* m_proxyModel = nullptr;
    QListView* m_listView = nullptr;
    QLineEdit* m_searchBox = nullptr;
    QLabel* m_lblTitle = nullptr;
    QWidget* m_tabHeader = nullptr;
    QPushButton* m_btnClose = nullptr;
    QPushButton* m_btnUp = nullptr;
    QPushButton* m_btnDown = nullptr;
    QPushButton* m_btnAdd = nullptr;
    QPushButton* m_btnRemove = nullptr;
    QPushButton* m_btnSort = nullptr;
    QPushButton* m_btnOrder = nullptr;
    bool m_sortAscending = true;

    ThemePalette m_palette;
};

} // namespace Jonaki
