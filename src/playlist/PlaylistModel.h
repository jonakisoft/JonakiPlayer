#pragma once

#include "DplPlaylistParser.h"
#include <QAbstractListModel>
#include <vector>
#include <memory>

namespace Jonaki {

/**
 * @brief Qt Model representing items in the current playlist queue.
 */
class PlaylistModel : public QAbstractListModel {
    Q_OBJECT

public:
    enum PlaylistRoles {
        FilePathRole = Qt::UserRole + 1,
        TitleRole,
        DurationRole,
        StartPosRole
    };

    explicit PlaylistModel(QObject* parent = nullptr);

    int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;
    Qt::ItemFlags flags(const QModelIndex& index) const override;
    Qt::DropActions supportedDropActions() const override;
    QStringList mimeTypes() const override;
    QMimeData* mimeData(const QModelIndexList& indexes) const override;
    bool dropMimeData(const QMimeData* data, Qt::DropAction action, int row, int column, const QModelIndex& parent) override;

    void setItems(const std::vector<PlaylistItem>& items);
    const std::vector<PlaylistItem>& items() const { return m_items; }

    void addItem(const PlaylistItem& item);
    void addItems(const std::vector<PlaylistItem>& items);
    void insertItem(int row, const PlaylistItem& item);
    void removeItem(int row);
    bool removeRows(int row, int count, const QModelIndex& parent = QModelIndex()) override;
    void moveItem(int fromRow, int toRow);
    void updateDuration(int row, int64_t durationMs);
    void updateTitle(int row, const std::string& title);
    void clear();

    const PlaylistItem* getItem(int row) const;

private:
    std::vector<PlaylistItem> m_items;
};

} // namespace Jonaki
