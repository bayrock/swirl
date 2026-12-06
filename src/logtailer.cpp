#include "logtailer.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <sys/stat.h>

static quint64 inodeOf(const QString &path) {
    struct stat info;
    if (::stat(QFile::encodeName(path).constData(), &info) != 0)
        return 0;
    return static_cast<quint64>(info.st_ino);
}

LogTailer::LogTailer(QObject *parent) : QObject(parent) {
    m_poll.setInterval(500);
    connect(&m_poll, &QTimer::timeout, this, &LogTailer::poll);
    connect(&m_watcher, &QFileSystemWatcher::fileChanged, this, [this] { poll(); watch(); });
    connect(&m_watcher, &QFileSystemWatcher::directoryChanged, this, [this] { poll(); watch(); });
}

bool LogTailer::start(const QString &path, bool fromStart, qint64 offset) {
    stop();
    QFileInfo info(path);
    if (!info.exists() && !info.dir().exists())
        return false;
    m_path = path;
    m_inode = inodeOf(path);
    m_partial.clear();
    if (offset >= 0 && offset <= info.size())
        m_offset = offset;
    else
        m_offset = fromStart ? 0 : info.size();
    watch();
    m_poll.start();
    if (m_offset < info.size())
        poll();
    return true;
}

void LogTailer::stop() {
    m_poll.stop();
    const auto paths = m_watcher.files() + m_watcher.directories();
    if (!paths.isEmpty())
        m_watcher.removePaths(paths);
    m_path.clear();
    m_partial.clear();
}

// The client may delete and recreate the file, which drops it from the
// watcher, so watch the folder too and re-arm after every change.
void LogTailer::watch() {
    if (m_path.isEmpty())
        return;
    const QString directory = QFileInfo(m_path).absolutePath();
    if (!m_watcher.directories().contains(directory) && QFileInfo::exists(directory))
        m_watcher.addPath(directory);
    if (!m_watcher.files().contains(m_path) && QFileInfo::exists(m_path))
        m_watcher.addPath(m_path);
}

void LogTailer::poll() {
    if (m_path.isEmpty())
        return;
    QFile file(m_path);
    if (!file.exists())
        return;

    const quint64 inode = inodeOf(m_path);
    if (inode != m_inode || file.size() < m_offset) {
        m_inode = inode;
        m_offset = 0;
        m_partial.clear();
        emit restarted();
    }
    if (file.size() == m_offset || !file.open(QIODevice::ReadOnly))
        return;

    file.seek(m_offset);
    const QByteArray chunk = file.readAll();
    m_offset += chunk.size();

    // Keep a line that has no newline yet until the rest of it arrives.
    QByteArray data = m_partial + chunk;
    const qsizetype end = data.lastIndexOf('\n');
    if (end < 0) {
        m_partial = data;
        return;
    }
    m_partial = data.mid(end + 1);
    data.truncate(end);

    QStringList out;
    for (const QByteArray &bytes : data.split('\n')) {
        QString line = QString::fromUtf8(bytes);
        if (line.endsWith('\r'))
            line.chop(1);
        if (!line.isEmpty())
            out << line;
    }
    if (!out.isEmpty())
        emit lines(out);
}
