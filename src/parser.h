#pragma once

#include <QDateTime>
#include <QHash>
#include <QJsonObject>
#include <QList>
#include <QRegularExpression>
#include <QString>

// One recognised chat.log line. `fields` holds the named captures of the rule
// that matched (item, qty, value, amount, skill, ...), still as text, so a
// pattern file can add a capture without touching the C++.
struct Event {
    QString type;
    QDateTime time;
    QHash<QString, QString> fields;
    QString raw;

    double number(const QString &key) const;
    QString text(const QString &key) const { return fields.value(key); }
    QJsonObject toJson() const;
};

// Turns chat.log lines into Events using a pattern file (src/patterns/*.json).
// The patterns live in data rather than code because the Unreal client's log
// format is not yet known: supporting it should mean adding a pattern file.
class Parser {
public:
    // Loads the built-in Classic patterns.
    Parser();

    // Loads a pattern file; returns false and fills `error` when it is invalid.
    bool load(const QString &path, QString *error = nullptr);
    bool loadJson(const QByteArray &json, QString *error = nullptr);

    QString name() const { return m_name; }
    int ruleCount() const { return m_rules.size(); }

    // Returns false for lines that are not a recognised System or Globals
    // message. Lines a player typed in chat never match, even when they
    // imitate a loot line, because only an empty speaker is accepted.
    bool parse(const QString &line, Event *event) const;

    static QString decodeEntities(QString text);

private:
    struct Rule {
        QString event;
        QString channel;
        QRegularExpression pattern;
        QStringList names;
    };

    QString m_name;
    QString m_timestampFormat;
    QRegularExpression m_line;
    QList<Rule> m_rules;
};
