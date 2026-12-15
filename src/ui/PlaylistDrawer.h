#pragma once

#include <QWidget>
#include <QListView>
#include <QLineEdit>
#include <QPushButton>
#include <QLabel>
#include <QTabBar>
#include <QVBoxLayout>
#include <QSortFilterProxyModel>
#include <QSet>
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
    void setTooltipsEnabled(bool enabled);
    void setAutoHideEnabled(bool enabled);
    bool isAutoHideEnabled() const { return m_autoHide; }

signals:
    void closeRequested();
    void openUrlRequested();
    void autoHideChanged(bool enabled);
    void drawerHoveredLeave();

protected:
    void dragEnterEvent(QDragEnterEvent* event) override;
    void dropEvent(QDropEvent* event) override;
    void leaveEvent(QEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    enum class SortMode { NameAsc, NameDesc, FilePath, Duration, Extension, FileSize, ModifiedDate, Random, Reverse };

    void setupUi();
    void moveSelected(int delta);
    void moveSelectedToEdge(bool toTop);
    void editSelectedTitle();
    void invertSelection();
    void removeDuplicates();
    void removeSelectedItems();
    void removeUnselectedItems();
    void pushUndoSnapshot();
    void undoLastRemoval();
    void trashSelectedFiles();
    void renameSelectedFileOnDisk();
    void copySelectedPaths();
    void pastePathsFromClipboard();
    void removeNonexistentFiles();
    void renameAlbumTab(int tabIdx);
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
    QPushButton* m_btnAutoHide = nullptr;
    QWidget* m_tabHeader = nullptr;
    QPushButton* m_btnClose = nullptr;
    QPushButton* m_btnUp = nullptr;
    QPushButton* m_btnDown = nullptr;
    QPushButton* m_btnAdd = nullptr;
    QPushButton* m_btnRemove = nullptr;
    QPushButton* m_btnSort = nullptr;
    QPushButton* m_btnOrder = nullptr;
    bool m_sortAscending = true;
    bool m_tooltipsEnabled = true;
    bool m_autoHide = false;
    QSet<QString> m_playedPaths;
    QString m_activeTrackPath;
    std::vector<std::vector<PlaylistItem>> m_undoStack;

    ThemePalette m_palette;
};

} // namespace Jonaki
