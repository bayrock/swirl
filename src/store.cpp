#include "store.h"

#include <QDir>
#include <QFileInfo>
#include <QJsonDocument>
#include <QMap>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QStandardPaths>
#include <QUuid>

QString Store::defaultPath() {
    return QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + "/swirl/swirl.db";
}

Store::Store(const QString &path)
    : m_path(path.isEmpty() ? defaultPath() : path),
      m_connection("swirl-" + QUuid::createUuid().toString(QUuid::WithoutBraces)) {
    QDir().mkpath(QFileInfo(m_path).absolutePath());
    QSqlDatabase db = QSqlDatabase::addDatabase("QSQLITE", m_connection);
    db.setDatabaseName(m_path);
    if (!db.open()) {
        m_error = db.lastError().text();
        return;
    }
    m_open = migrate();
}

Store::~Store() {
    {
        QSqlDatabase db = QSqlDatabase::database(m_connection, false);
        if (db.isOpen())
            db.close();
    }
    QSqlDatabase::removeDatabase(m_connection);
}

bool Store::migrate() {
    QSqlDatabase db = QSqlDatabase::database(m_connection);
    QSqlQuery query(db);
    const QStringList statements{
        "PRAGMA journal_mode=WAL",
        "CREATE TABLE IF NOT EXISTS sessions ("
        " id INTEGER PRIMARY KEY, name TEXT, started TEXT, ended TEXT, log_path TEXT,"
        " per_shot_pec REAL, per_heal_pec REAL, summary TEXT)",
        "CREATE TABLE IF NOT EXISTS events ("
        " id INTEGER PRIMARY KEY, session_id INTEGER REFERENCES sessions(id) ON DELETE CASCADE,"
        " time TEXT, type TEXT, fields TEXT, raw TEXT)",
        "CREATE INDEX IF NOT EXISTS events_session ON events(session_id, type)",
        "CREATE INDEX IF NOT EXISTS events_type_time ON events(type, time)",
        "CREATE TABLE IF NOT EXISTS markup ("
        " item TEXT PRIMARY KEY COLLATE NOCASE, value REAL, absolute INTEGER, updated TEXT)",
    };
    for (const QString &statement : statements) {
        if (!query.exec(statement)) {
            m_error = query.lastError().text();
            return false;
        }
    }
    // Columns added after 0.1.0: older files get them on first open.
    QStringList columns;
    query.exec("PRAGMA table_info(sessions)");
    while (query.next())
        columns << query.value(1).toString();
    if (!columns.contains("loadout") && !query.exec("ALTER TABLE sessions ADD COLUMN loadout TEXT")) {
        m_error = query.lastError().text();
        return false;
    }
    return true;
}

qint64 Store::beginSession(const QString &name, const QString &logPath, double perShotPec, double perHealPec,
                           const QString &loadout) {
    QSqlQuery query(QSqlDatabase::database(m_connection));
    query.prepare("INSERT INTO sessions (name, started, log_path, per_shot_pec, per_heal_pec, loadout)"
                  " VALUES (?, ?, ?, ?, ?, ?)");
    query.addBindValue(name);
    query.addBindValue(QDateTime::currentDateTime().toString(Qt::ISODate));
    query.addBindValue(logPath);
    query.addBindValue(perShotPec);
    query.addBindValue(perHealPec);
    query.addBindValue(loadout);
    if (!query.exec()) {
        m_error = query.lastError().text();
        return 0;
    }
    return query.lastInsertId().toLongLong();
}

void Store::endSession(qint64 id, const QJsonObject &summary, const QDateTime &ended) {
    if (eventCount(id) == 0) {
        deleteSession(id);
        return;
    }
    QSqlQuery query(QSqlDatabase::database(m_connection));
    query.prepare("UPDATE sessions SET ended = ?, summary = ? WHERE id = ?");
    query.addBindValue((ended.isValid() ? ended : QDateTime::currentDateTime()).toString(Qt::ISODate));
    query.addBindValue(QString::fromUtf8(QJsonDocument(summary).toJson(QJsonDocument::Compact)));
    query.addBindValue(id);
    if (!query.exec())
        m_error = query.lastError().text();
}

bool Store::addEvents(qint64 session, const QList<Event> &events) {
    if (events.isEmpty())
        return true;
    QSqlDatabase db = QSqlDatabase::database(m_connection);
    db.transaction();
    QSqlQuery query(db);
    query.prepare("INSERT INTO events (session_id, time, type, fields, raw) VALUES (?, ?, ?, ?, ?)");
    for (const Event &event : events) {
        query.addBindValue(session);
        query.addBindValue(event.time.toString(Qt::ISODate));
        query.addBindValue(event.type);
        query.addBindValue(QString::fromUtf8(
            QJsonDocument(event.toJson().value("fields").toObject()).toJson(QJsonDocument::Compact)));
        query.addBindValue(event.raw);
        if (!query.exec()) {
            m_error = query.lastError().text();
            db.rollback();
            return false;
        }
    }
    return db.commit();
}

QList<Store::SessionRow> Store::sessions() const {
    QList<SessionRow> rows;
    QSqlQuery query(QSqlDatabase::database(m_connection));
    query.exec("SELECT id, name, started, ended, log_path, per_shot_pec, per_heal_pec, summary, loadout"
               " FROM sessions ORDER BY id DESC");
    while (query.next()) {
        SessionRow row;
        row.id = query.value(0).toLongLong();
        row.name = query.value(1).toString();
        row.started = QDateTime::fromString(query.value(2).toString(), Qt::ISODate);
        row.ended = QDateTime::fromString(query.value(3).toString(), Qt::ISODate);
        row.logPath = query.value(4).toString();
        row.perShotPec = query.value(5).toDouble();
        row.perHealPec = query.value(6).toDouble();
        row.summary = QJsonDocument::fromJson(query.value(7).toString().toUtf8()).object();
        row.loadout = query.value(8).toString();
        rows << row;
    }
    return rows;
}

QList<Event> Store::events(qint64 session) const {
    QList<Event> out;
    QSqlQuery query(QSqlDatabase::database(m_connection));
    query.prepare("SELECT time, type, fields, raw FROM events WHERE session_id = ? ORDER BY id");
    query.addBindValue(session);
    query.exec();
    while (query.next()) {
        Event event;
        event.time = QDateTime::fromString(query.value(0).toString(), Qt::ISODate);
        event.type = query.value(1).toString();
        const QJsonObject fields = QJsonDocument::fromJson(query.value(2).toString().toUtf8()).object();
        for (auto it = fields.begin(); it != fields.end(); ++it)
            event.fields.insert(it.key(), it.value().toString());
        event.raw = query.value(3).toString();
        out << event;
    }
    return out;
}

bool Store::deleteSession(qint64 id) {
    QSqlDatabase db = QSqlDatabase::database(m_connection);
    db.transaction();
    QSqlQuery query(db);
    query.prepare("DELETE FROM events WHERE session_id = ?");
    query.addBindValue(id);
    bool ok = query.exec();
    query.prepare("DELETE FROM sessions WHERE id = ?");
    query.addBindValue(id);
    ok = ok && query.exec();
    if (!ok) {
        m_error = query.lastError().text();
        db.rollback();
        return false;
    }
    return db.commit();
}

int Store::eventCount(qint64 session) const {
    QSqlQuery query(QSqlDatabase::database(m_connection));
    query.prepare("SELECT COUNT(*) FROM events WHERE session_id = ?");
    query.addBindValue(session);
    if (!query.exec() || !query.next())
        return 0;
    return query.value(0).toInt();
}

QList<Store::SkillDay> Store::skillDays(const QDate &from) const {
    // Summed here rather than in SQL: the fields are JSON text, and the
    // amounts are few enough per day that this stays quick.
    QMap<QPair<QDate, QString>, SkillDay> days;
    QSqlQuery query(QSqlDatabase::database(m_connection));
    query.prepare("SELECT substr(time, 1, 10), type, fields FROM events"
                  " WHERE type IN ('skill', 'attribute') AND time >= ?");
    query.addBindValue(from.toString(Qt::ISODate));
    query.exec();
    while (query.next()) {
        const QDate day = QDate::fromString(query.value(0).toString(), Qt::ISODate);
        const bool attribute = query.value(1).toString() == "attribute";
        const QJsonObject fields = QJsonDocument::fromJson(query.value(2).toString().toUtf8()).object();
        const QString name = fields.value(attribute ? "attribute" : "skill").toString();
        if (name.isEmpty() || !day.isValid())
            continue;
        SkillDay &entry = days[qMakePair(day, name)];
        entry.day = day;
        entry.name = name;
        entry.attribute = attribute;
        entry.amount += fields.value("amount").toString().remove(',').toDouble();
    }
    return days.values();
}

MarkupBook Store::markup() const {
    MarkupBook book;
    QSqlQuery query(QSqlDatabase::database(m_connection));
    query.exec("SELECT item, value, absolute, updated FROM markup");
    while (query.next()) {
        Markup markup;
        markup.item = query.value(0).toString();
        markup.value = query.value(1).toDouble();
        markup.absolute = query.value(2).toBool();
        markup.updated = QDateTime::fromString(query.value(3).toString(), Qt::ISODate);
        book.set(markup);
    }
    return book;
}

bool Store::setMarkup(const Markup &markup) {
    QSqlQuery query(QSqlDatabase::database(m_connection));
    query.prepare("INSERT INTO markup (item, value, absolute, updated) VALUES (?, ?, ?, ?)"
                  " ON CONFLICT(item) DO UPDATE SET item = excluded.item, value = excluded.value,"
                  " absolute = excluded.absolute, updated = excluded.updated");
    query.addBindValue(markup.item.trimmed());
    query.addBindValue(markup.value);
    query.addBindValue(markup.absolute ? 1 : 0);
    query.addBindValue((markup.updated.isValid() ? markup.updated : QDateTime::currentDateTime()).toString(Qt::ISODate));
    if (!query.exec()) {
        m_error = query.lastError().text();
        return false;
    }
    return true;
}

bool Store::removeMarkup(const QString &item) {
    QSqlQuery query(QSqlDatabase::database(m_connection));
    query.prepare("DELETE FROM markup WHERE item = ?");
    query.addBindValue(item.trimmed());
    if (!query.exec()) {
        m_error = query.lastError().text();
        return false;
    }
    return true;
}
