#include "HistoryManager.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTimer>

HistoryManager::HistoryManager(const QString &autosaveDir, QObject *parent)
    : QObject(parent),
      m_autosaveDir(autosaveDir),
      m_autosaveTimer(new QTimer(this)) {
    m_autosaveTimer->setInterval(kAutosaveIntervalMs);
    connect(m_autosaveTimer, &QTimer::timeout, this, [this]() {
        if (m_isDirty) writeRecoveryNow();
    });
}

QString HistoryManager::recoveryFilePath() const {
    return QDir(m_autosaveDir).filePath(QStringLiteral("recovery.json"));
}

QString HistoryManager::lockFilePath() const {
    return QDir(m_autosaveDir).filePath(QStringLiteral("session.lock"));
}

void HistoryManager::setAutosaveEnabled(bool enabled) {
    if (enabled) {
        if (!m_autosaveTimer->isActive()) m_autosaveTimer->start();
    } else {
        m_autosaveTimer->stop();
    }
}

void HistoryManager::reset(const QByteArray &initialSnapshot) {
    m_undoStack.clear();
    m_redoStack.clear();
    m_gestureActive = false;
    m_gestureBefore.clear();
    m_gestureLabel.clear();
    m_savedBaseline = initialSnapshot;
    m_current = initialSnapshot;
    updateDirtyFlag();
    emit changed();
}

void HistoryManager::pushSnapshot(const QString &label, const QByteArray &snapshot) {
    if (m_gestureActive) {
        updateGesture(snapshot);
        return;
    }
    if (snapshot == m_current) return;

    m_undoStack.push_back(Entry{ label, m_current });
    if (m_undoStack.size() > kMaxEntries) m_undoStack.removeFirst();
    m_redoStack.clear();
    m_current = snapshot;
    updateDirtyFlag();
    emit changed();
}

void HistoryManager::beginGesture(const QString &label, const QByteArray &beforeSnapshot) {
    if (m_gestureActive) return;
    m_gestureActive = true;
    m_gestureLabel = label;
    m_gestureBefore = beforeSnapshot.isEmpty() ? m_current : beforeSnapshot;
}

void HistoryManager::updateGesture(const QByteArray &latestSnapshot) {
    if (!m_gestureActive) return;
    m_current = latestSnapshot;
    updateDirtyFlag();
}

void HistoryManager::endGesture(const QByteArray &finalSnapshot) {
    if (!m_gestureActive) return;
    const QByteArray after = finalSnapshot.isEmpty() ? m_current : finalSnapshot;
    const QString label = m_gestureLabel;
    const QByteArray before = m_gestureBefore;
    m_gestureActive = false;
    m_gestureLabel.clear();
    m_gestureBefore.clear();

    if (after == before) {
        m_current = after;
        updateDirtyFlag();
        return;
    }
    m_undoStack.push_back(Entry{ label, before });
    if (m_undoStack.size() > kMaxEntries) m_undoStack.removeFirst();
    m_redoStack.clear();
    m_current = after;
    updateDirtyFlag();
    emit changed();
}

QByteArray HistoryManager::undo() {
    if (m_gestureActive) endGesture(m_current);
    if (m_undoStack.isEmpty()) return {};
    Entry prev = m_undoStack.takeLast();
    m_redoStack.push_back(Entry{ prev.label, m_current });
    m_current = prev.snapshot;
    updateDirtyFlag();
    emit changed();
    return m_current;
}

QByteArray HistoryManager::redo() {
    if (m_gestureActive) endGesture(m_current);
    if (m_redoStack.isEmpty()) return {};
    Entry next = m_redoStack.takeLast();
    m_undoStack.push_back(Entry{ next.label, m_current });
    m_current = next.snapshot;
    updateDirtyFlag();
    emit changed();
    return m_current;
}

void HistoryManager::markSaved(const QByteArray &savedSnapshot) {
    m_savedBaseline = savedSnapshot.isEmpty() ? m_current : savedSnapshot;
    m_current = m_savedBaseline;
    updateDirtyFlag();
    clearRecovery();
    emit changed();
}

void HistoryManager::updateDirtyFlag() {
    m_isDirty = (m_current != m_savedBaseline);
}

bool HistoryManager::hasRecoverySnapshot() const {
    return QFileInfo::exists(recoveryFilePath()) && QFileInfo(recoveryFilePath()).size() > 2;
}

QByteArray HistoryManager::loadRecoverySnapshot() const {
    QFile f(recoveryFilePath());
    if (!f.open(QIODevice::ReadOnly)) return {};
    return f.readAll();
}

QString HistoryManager::recoveryTimestamp() const {
    const QFileInfo fi(recoveryFilePath());
    return fi.exists() ? fi.lastModified().toString(QStringLiteral("yyyy-MM-dd HH:mm:ss")) : QString();
}

void HistoryManager::writeRecoveryNow() {
    if (m_autosaveDir.isEmpty() || m_current.isEmpty()) return;
    QDir().mkpath(m_autosaveDir);
    const QString tmp = recoveryFilePath() + QStringLiteral(".tmp");
    QFile f(tmp);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) return;
    f.write(m_current);
    f.close();
    QFile::remove(recoveryFilePath());
    QFile::rename(tmp, recoveryFilePath());
}

void HistoryManager::clearRecovery() {
    QFile::remove(recoveryFilePath());
}

void HistoryManager::startSession() {
    if (m_autosaveDir.isEmpty()) return;
    QDir().mkpath(m_autosaveDir);
    QFile lock(lockFilePath());
    if (lock.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        lock.write(QDateTime::currentDateTimeUtc().toString(Qt::ISODate).toUtf8());
    }
    m_autosaveTimer->start();
}

void HistoryManager::endCleanSession() {
    m_autosaveTimer->stop();
    QFile::remove(lockFilePath());
    clearRecovery();
}
