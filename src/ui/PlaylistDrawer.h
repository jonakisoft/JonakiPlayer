#pragma once

#include <QWidget>
#include <QListView>
#include <QLineEdit>
#include <QPushButton>
#include <QLabel>
#include <QTabBar>
#include <QVBoxLayout>
#include <QSortFilterProxyModel>
#include <vector>
#include "SkinThemeModel.h"
#include "../playlist/DplPlaylistParser.h"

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
    void saveActiveAlbum();

signals:
    void closeRequested();
    void openUrlRequested();

protected:
    void dragEnterEvent(QDragEnterEvent* event) override;
    void dropEvent(QDropEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    enum class SortMode { NameAsc, NameDesc, Duration, Random, Reverse };

    void setupUi();
    void moveSelected(int delta);
    void removeSelectedItems();
    void sortPlaylist(SortMode mode);
    void savePlaylistDialog();
    void initAlbums();
    void switchAlbumTab(int tabIdx);
    void addNewAlbumTab();

    struct AlbumTab {
        QString name;
        QString dplPath;
        std::vector<PlaylistItem> items;
        int currentIndex = -1;
    };
    std::vector<AlbumTab> m_albums;
    int m_activeAlbumIdx = 0;

    PlaylistController* m_controller = nullptr;
    QSortFilterProxyModel* m_proxyModel = nullptr;
    QListView* m_listView = nullptr;
    QLineEdit* m_searchBox = nullptr;
    QTabBar* m_albumTabs = nullptr;
    QPushButton* m_btnNewTab = nullptr;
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
