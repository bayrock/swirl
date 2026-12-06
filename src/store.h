#pragma once

#include <QDate>
#include <QDateTime>
#include <QJsonObject>
#include <QList>
#include <QString>

#include "markup.h"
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
        QString loadout;
        QJsonObject summary;
    };
    // One skill's gain on one day, for the skills-over-time view.
    struct SkillDay {
        QDate day;
        QString name;
        bool attribute = false;
        double amount = 0;
    };

    explicit Store(const QString &path = {});
    ~Store();

    bool isOpen() const { return m_open; }
    QString error() const { return m_error; }
    QString path() const { return m_path; }

    qint64 beginSession(const QString &name, const QString &logPath, double perShotPec, double perHealPec,
                        const QString &loadout = {});
    // Saves the totals. A session that recorded nothing is removed instead,
    // so starting and stopping doesn't litter the history.
    void endSession(qint64 id, const QJsonObject &summary, const QDateTime &ended = {});
    bool addEvents(qint64 session, const QList<Event> &events);
    QList<SessionRow> sessions() const;
    QList<Event> events(qint64 session) const;
    bool deleteSession(qint64 id);
    int eventCount(qint64 session) const;
    // Skill and attribute gains per day since `from`, across every session.
    QList<SkillDay> skillDays(const QDate &from) const;

    MarkupBook markup() const;
    bool setMarkup(const Markup &markup);
    bool removeMarkup(const QString &item);

    static QString defaultPath();

private:
    bool migrate();

    QString m_path;
    QString m_connection;
    QString m_error;
    bool m_open = false;
};
