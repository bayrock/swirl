#pragma once

#include <QDateTime>
#include <QJsonObject>
#include <QList>
#include <QString>

#include "parser.h"

// The local history: one SQLite file with every session and the events in
// it, kept in the user's data folder (~/.local/share/swirl/swirl.db). Events
// are stored as parsed, so a later version can recount old sessions with
// better math or new costs.
class Store {
public:
    struct SessionRow {
        qint64 id = 0;
        QString name;
        QDateTime started;
        QDateTime ended;
        QString logPath;
        double perShotPec = 0;
        double perHealPec = 0;
        QJsonObject summary;
    };

    explicit Store(const QString &path = {});
    ~Store();

    bool isOpen() const { return m_open; }
    QString error() const { return m_error; }
    QString path() const { return m_path; }

    qint64 beginSession(const QString &name, const QString &logPath, double perShotPec, double perHealPec);
    void endSession(qint64 id, const QJsonObject &summary);
    bool addEvents(qint64 session, const QList<Event> &events);
    QList<SessionRow> sessions() const;
    QList<Event> events(qint64 session) const;

    static QString defaultPath();

private:
    bool migrate();

    QString m_path;
    QString m_connection;
    QString m_error;
    bool m_open = false;
};
