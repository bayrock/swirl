#include "loglocator.h"

#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QSet>
#include <algorithm>

LogLocator::LogLocator(const QString &home) : m_home(home.isEmpty() ? QDir::homePath() : home) {}

QStringList LogLocator::steamLibraries(const QString &steamRoot) {
    QStringList libraries;
    QFile vdf(steamRoot + "/steamapps/libraryfolders.vdf");
    if (!vdf.open(QIODevice::ReadOnly))
        return libraries;
    static const QRegularExpression path(R"re("path"\s+"([^"]+)")re");
    auto it = path.globalMatch(QString::fromUtf8(vdf.readAll()));
    while (it.hasNext())
        libraries << it.next().captured(1).replace("\\\\", "\\");
    return libraries;
}

// Looks for "<Documents>/Entropia*/chat.log" under every Windows user in a
// prefix: Proton names the user steamuser, Wine and Lutris use the login name.
static void searchPrefix(const QString &prefix, const QString &source, QList<LogLocator::Found> &out,
                         QSet<QString> &seen) {
    const QDir users(prefix + "/drive_c/users");
    if (!users.exists())
        return;
    for (const QString &user : users.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
        const QDir documents(users.filePath(user) + "/Documents");
        for (const QString &folder : documents.entryList({"Entropia*"}, QDir::Dirs | QDir::NoDotAndDotDot)) {
            const QFileInfo log(documents.filePath(folder) + "/chat.log");
            if (!log.isFile())
                continue;
            const QString canonical = log.canonicalFilePath();
            if (seen.contains(canonical))
                continue;
            seen.insert(canonical);
            out << LogLocator::Found{log.absoluteFilePath(), log.lastModified(), log.size(), source};
        }
    }
}

QList<LogLocator::Found> LogLocator::find() const {
    QList<Found> found;
    QSet<QString> seen;

    const QStringList steamRoots{m_home + "/.local/share/Steam", m_home + "/.steam/steam",
                                 m_home + "/.var/app/com.valvesoftware.Steam/.local/share/Steam"};
    QStringList libraries;
    for (const QString &root : steamRoots) {
        if (!QFileInfo::exists(root))
            continue;
        libraries << root;
        libraries << steamLibraries(root);
    }
    QSet<QString> librariesSeen;
    for (const QString &library : libraries) {
        const QString canonical = QFileInfo(library).canonicalFilePath();
        if (canonical.isEmpty() || librariesSeen.contains(canonical))
            continue;
        librariesSeen.insert(canonical);
        const QString source = library.contains("/.var/app/") ? "flatpak-steam" : "steam";
        const QDir compat(library + "/steamapps/compatdata");
        for (const QString &app : compat.entryList(QDir::Dirs | QDir::NoDotAndDotDot))
            searchPrefix(compat.filePath(app) + "/pfx", source, found, seen);
    }

    searchPrefix(m_home + "/.wine", "wine", found, seen);
    const QDir games(m_home + "/Games");
    for (const QString &game : games.entryList(QDir::Dirs | QDir::NoDotAndDotDot))
        searchPrefix(games.filePath(game), "lutris", found, seen);

    std::sort(found.begin(), found.end(), [](const Found &a, const Found &b) { return a.modified > b.modified; });
    return found;
}
