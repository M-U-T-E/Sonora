#pragma once

#include <QObject>
#include <QAbstractNativeEventFilter>

class MediaKeysFilter : public QObject, public QAbstractNativeEventFilter {
    Q_OBJECT
    Q_PROPERTY(bool active READ isActive CONSTANT)

public:
    explicit MediaKeysFilter(QObject *parent = nullptr);
    ~MediaKeysFilter() override;

    bool isActive() const { return m_active; }
    bool nativeEventFilter(const QByteArray &eventType, void *message, qintptr *result) override;

signals:
    void playPausePressed();
    void nextPressed();
    void previousPressed();
    void stopPressed();

private:
    bool m_active = false;
};
