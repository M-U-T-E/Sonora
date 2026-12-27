#pragma once

#include <QByteArray>
#include <QObject>
#include <QString>
#include <QVector>

class QTimer;

// Snapshot-based Undo/Redo history with:
// - Gesture coalescing (slider drags, XY pads, mask brush strokes -> 1 Undo step)
// - Baseline dirty tracking (undoing back to the saved snapshot clears isDirty)
// - Periodic autosave & crash recovery detection
class HistoryManager : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool canUndo READ canUndo NOTIFY changed)
    Q_PROPERTY(bool canRedo READ canRedo NOTIFY changed)
    Q_PROPERTY(QString undoLabel READ undoLabel NOTIFY changed)
    Q_PROPERTY(QString redoLabel READ redoLabel NOTIFY changed)
    Q_PROPERTY(bool isDirty READ isDirty NOTIFY changed)
    Q_PROPERTY(int undoCount READ undoCount NOTIFY changed)
    Q_PROPERTY(int redoCount READ redoCount NOTIFY changed)

public:
    static constexpr int kMaxEntries = 100;
    static constexpr int kAutosaveIntervalMs = 30000;

    explicit HistoryManager(const QString &autosaveDir, QObject *parent = nullptr);

    void reset(const QByteArray &initialSnapshot);
    void setAutosaveEnabled(bool enabled);

    // Commits a discrete edit (replaces redo stack).
    void pushSnapshot(const QString &label, const QByteArray &snapshot);

    // Coalesces continuous updates between beginGesture() and endGesture() into a single Undo step.
    void beginGesture(const QString &label, const QByteArray &beforeSnapshot);
    void updateGesture(const QByteArray &latestSnapshot);
    void endGesture(const QByteArray &finalSnapshot);
    bool gestureActive() const { return m_gestureActive; }

    bool canUndo() const { return !m_undoStack.isEmpty(); }
    bool canRedo() const { return !m_redoStack.isEmpty(); }
    int undoCount() const { return static_cast<int>(m_undoStack.size()); }
    int redoCount() const { return static_cast<int>(m_redoStack.size()); }
    QString undoLabel() const { return m_undoStack.isEmpty() ? QString() : m_undoStack.last().label; }
    QString redoLabel() const { return m_redoStack.isEmpty() ? QString() : m_redoStack.last().label; }
    bool isDirty() const { return m_isDirty; }
    QByteArray currentSnapshot() const { return m_current; }

    QByteArray undo();
    QByteArray redo();

    void markSaved(const QByteArray &savedSnapshot);

    // Autosave & crash recovery
    bool hasRecoverySnapshot() const;
    QByteArray loadRecoverySnapshot() const;
    QString recoveryTimestamp() const;
    void writeRecoveryNow();
    void clearRecovery();
    void startSession();
    void endCleanSession();

signals:
    void changed();

private:
    struct Entry {
        QString label;
        QByteArray snapshot;
    };

    void updateDirtyFlag();
    QString recoveryFilePath() const;
    QString lockFilePath() const;

    QString m_autosaveDir;
    QTimer *m_autosaveTimer = nullptr;

    QByteArray m_savedBaseline;
    QByteArray m_current;
    QVector<Entry> m_undoStack;
    QVector<Entry> m_redoStack;
    bool m_isDirty = false;

    bool m_gestureActive = false;
    QString m_gestureLabel;
    QByteArray m_gestureBefore;
};
