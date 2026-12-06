#include "store.h"

#include <QDir>
#include <QFileInfo>
#include <QJsonDocument>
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
    };
    for (const QString &statement : statements) {
        if (!query.exec(statement)) {
            m_error = query.lastError().text();
            return false;
        }
    }
    return true;
}

qint64 Store::beginSession(const QString &name, const QString &logPath, double perShotPec, double perHealPec) {
    QSqlQuery query(QSqlDatabase::database(m_connection));
    query.prepare("INSERT INTO sessions (name, started, log_path, per_shot_pec, per_heal_pec)"
                  " VALUES (?, ?, ?, ?, ?)");
    query.addBindValue(name);
    query.addBindValue(QDateTime::currentDateTime().toString(Qt::ISODate));
    query.addBindValue(logPath);
    query.addBindValue(perShotPec);
    query.addBindValue(perHealPec);
    if (!query.exec()) {
        m_error = query.lastError().text();
        return 0;
    }
    return query.lastInsertId().toLongLong();
}

void Store::endSession(qint64 id, const QJsonObject &summary) {
    QSqlQuery query(QSqlDatabase::database(m_connection));
    query.prepare("UPDATE sessions SET ended = ?, summary = ? WHERE id = ?");
    query.addBindValue(QDateTime::currentDateTime().toString(Qt::ISODate));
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
    query.exec("SELECT id, name, started, ended, log_path, per_shot_pec, per_heal_pec, summary"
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
