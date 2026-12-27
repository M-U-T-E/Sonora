#pragma once

#include <QAbstractListModel>
#include <QVector>

#include "Track.h"

class DatabaseManager;

// Lightweight QAbstractListModel projecting the upcoming slice of AudioEngine's
// playback queue directly (zero TrackItem duplication and zero QVariantMap boxing).
class UpcomingQueueModel : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(int count READ rowCount NOTIFY countChanged)

public:
    enum Roles {
        OrderIndexRole = Qt::UserRole + 1,
        TrackIdRole,
        TitleRole,
        ArtistRole,
        DurationTextRole,
        HasArtworkRole
    };

    UpcomingQueueModel(const QVector<TrackItem> *queue,
                       const QVector<int> *playOrder,
                       const int *orderCursor,
                       const DatabaseManager *db,
                       QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    // Reset projection after queue reorder, cursor move, or bulk replacement.
    void resetView();
    // Notify single-row insert/remove/update without resetting the whole ListView.
    void beginInsertUpcoming(int upcomingOffset);
    void endInsertUpcoming();
    void beginRemoveUpcoming(int upcomingOffset);
    void endRemoveUpcoming();
    void notifyTrackUpdated(int trackId);

signals:
    void countChanged();

private:
    const QVector<TrackItem> *m_queue;
    const QVector<int> *m_playOrder;
    const int *m_orderCursor;
    const DatabaseManager *m_db;
};
