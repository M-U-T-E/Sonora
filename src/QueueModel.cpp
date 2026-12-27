#include "QueueModel.h"
#include "DatabaseManager.h"
#include "TimeFormat.h"

#include <algorithm>

UpcomingQueueModel::UpcomingQueueModel(const QVector<TrackItem> *queue,
                                       const QVector<int> *playOrder,
                                       const int *orderCursor,
                                       const DatabaseManager *db,
                                       QObject *parent)
    : QAbstractListModel(parent),
      m_queue(queue),
      m_playOrder(playOrder),
      m_orderCursor(orderCursor),
      m_db(db) {}

int UpcomingQueueModel::rowCount(const QModelIndex &parent) const {
    if (parent.isValid() || !m_playOrder || !m_orderCursor) return 0;
    return std::max(0, static_cast<int>(m_playOrder->size()) - *m_orderCursor - 1);
}

QVariant UpcomingQueueModel::data(const QModelIndex &index, int role) const {
    if (!index.isValid() || !m_queue || !m_playOrder || !m_orderCursor) return {};
    const int orderIdx = *m_orderCursor + 1 + index.row();
    if (orderIdx < 0 || orderIdx >= m_playOrder->size()) return {};
    const int trackIdx = (*m_playOrder)[orderIdx];
    if (trackIdx < 0 || trackIdx >= m_queue->size()) return {};
    const TrackItem &t = (*m_queue)[trackIdx];

    switch (role) {
    case OrderIndexRole:   return orderIdx;
    case TrackIdRole:      return t.id;
    case TitleRole:        return t.title;
    case ArtistRole:       return t.artist;
    case DurationTextRole: return TimeFormat::format(t.durationMs);
    case HasArtworkRole:   return m_db ? m_db->hasArtwork(t.id) : t.hasArtwork;
    default:               return {};
    }
}

QHash<int, QByteArray> UpcomingQueueModel::roleNames() const {
    return {
        { OrderIndexRole,   "orderIndex" },
        { TrackIdRole,      "trackId" },
        { TitleRole,        "title" },
        { ArtistRole,       "artist" },
        { DurationTextRole, "durationText" },
        { HasArtworkRole,   "hasArtwork" }
    };
}

void UpcomingQueueModel::resetView() {
    beginResetModel();
    endResetModel();
    emit countChanged();
}

void UpcomingQueueModel::beginInsertUpcoming(int upcomingOffset) {
    beginInsertRows(QModelIndex(), upcomingOffset, upcomingOffset);
}

void UpcomingQueueModel::endInsertUpcoming() {
    endInsertRows();
    emit countChanged();
}

void UpcomingQueueModel::beginRemoveUpcoming(int upcomingOffset) {
    beginRemoveRows(QModelIndex(), upcomingOffset, upcomingOffset);
}

void UpcomingQueueModel::endRemoveUpcoming() {
    endRemoveRows();
    emit countChanged();
}

void UpcomingQueueModel::notifyTrackUpdated(int trackId) {
    if (!m_queue || !m_playOrder || !m_orderCursor) return;
    const int startOrder = *m_orderCursor + 1;
    for (int orderIdx = startOrder; orderIdx < m_playOrder->size(); ++orderIdx) {
        const int trackIdx = (*m_playOrder)[orderIdx];
        if (trackIdx >= 0 && trackIdx < m_queue->size() && (*m_queue)[trackIdx].id == trackId) {
            const QModelIndex idx = index(orderIdx - startOrder);
            emit dataChanged(idx, idx, { TitleRole, ArtistRole, HasArtworkRole });
        }
    }
}
