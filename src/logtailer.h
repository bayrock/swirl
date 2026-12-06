#pragma once

#include <QFileSystemWatcher>
#include <QObject>
#include <QTimer>

// Follows a growing chat.log and emits each complete new line. Wine and
// Proton write through a compatibility layer whose writes inotify can miss,
// so a short poll backs up the file watcher. A file that shrinks (the client
// starting a fresh log) or is replaced is read again from the start.
class LogTailer : public QObject {
    Q_OBJECT

public:
    explicit LogTailer(QObject *parent = nullptr);

    // Starts following `path`. With fromStart false, only lines written after
    // this call are emitted; otherwise the whole file is read first.
    bool start(const QString &path, bool fromStart = false, qint64 offset = -1);
    void stop();

    bool isRunning() const { return !m_path.isEmpty(); }
    QString path() const { return m_path; }
    qint64 offset() const { return m_offset; }
    void setPollInterval(int ms) { m_poll.setInterval(ms); }

    // Reads whatever is new right now; the timers call this too.
    void poll();

signals:
    void lines(const QStringList &lines);
    void restarted();

private:
    void watch();

    QString m_path;
    qint64 m_offset = 0;
    quint64 m_inode = 0;
    QByteArray m_partial;
    QFileSystemWatcher m_watcher;
    QTimer m_poll;
};
