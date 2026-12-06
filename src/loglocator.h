#pragma once

#include <QDateTime>
#include <QList>
#include <QString>
#include <QStringList>

// Finds Entropia Universe chat.log files on a Linux machine. The game runs
// under Steam's Proton, Wine or Lutris, each of which keeps a Windows
// Documents folder inside its own prefix, and the Unreal Edition installs
// beside Classic with its own Steam app id that is not known yet, so every
// prefix is searched rather than one hard-coded path.
class LogLocator {
public:
    struct Found {
        QString path;
        QDateTime modified;
        qint64 size = 0;
        QString source; // "steam", "wine", "lutris" or "flatpak-steam"
    };

    explicit LogLocator(const QString &home = {});

    // Newest first, so the log the game is writing right now comes first.
    QList<Found> find() const;

    // Steam libraries named in libraryfolders.vdf, besides the default one.
    static QStringList steamLibraries(const QString &steamRoot);

private:
    QString m_home;
};
