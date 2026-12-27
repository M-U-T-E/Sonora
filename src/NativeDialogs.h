#pragma once

#include <QList>
#include <QObject>
#include <QString>
#include <QUrl>

class QWindow;

// Lightweight native OS file/folder/color dialogs (Win32 IFileOpenDialog &
// ChooseColorW) so Sonora never loads QtQuick.Dialogs (~4.5 MB) or Qt6Widgets (~7.2 MB).
class NativeDialogs : public QObject {
    Q_OBJECT

public:
    explicit NativeDialogs(QObject *parent = nullptr);

    Q_INVOKABLE QUrl pickFolder(const QString &title = QStringLiteral("Choose a folder")) const;
    Q_INVOKABLE QList<QUrl> pickAudioFiles(const QString &title = QStringLiteral("Import audio files")) const;
    Q_INVOKABLE QUrl pickImageFile(const QString &title = QStringLiteral("Select image")) const;
    Q_INVOKABLE QUrl pickShaderFile(const QString &title = QStringLiteral("Import shader preset (.qsb)")) const;
    Q_INVOKABLE QUrl pickAssetFile(const QString &kind = QStringLiteral("any"),
                                   const QString &title = QStringLiteral("Select asset file")) const;
    Q_INVOKABLE QString pickColor(const QString &currentHex) const;

private:
    static QWindow *activeParentWindow();
};
