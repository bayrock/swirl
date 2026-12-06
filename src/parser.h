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

// Turns chat.log lines into Events using pattern files (src/patterns/*.json).
// The patterns live in data rather than code because the Unreal client's log
// format is not yet known: supporting it should mean adding a pattern file.
// Several files can be active at once, so one Swirl reads both clients' logs.
class Parser {
public:
    // What a line turned out to be.
    enum class Kind {
        Event,   // a recognised System or Globals message
        Chat,    // something a player said, or a blank line
        Skipped, // a System or Globals line no rule counts (repairs, trades, ...)
        Unknown, // a line in no known format, e.g. from a new client
    };

    // Loads the built-in Classic patterns, then any of the user's own files
    // in ~/.config/swirl/patterns/, which are tried first.
    Parser();

    // Replaces every active pattern file with this one; returns false and
    // fills `error` when it is invalid, keeping the old patterns.
    bool load(const QString &path, QString *error = nullptr);
    bool loadJson(const QByteArray &json, QString *error = nullptr);
    // Adds a pattern file in front of the active ones.
    bool add(const QString &path, QString *error = nullptr);
    bool addJson(const QByteArray &json, QString *error = nullptr);
    // Adds every *.json in `dir`; problems are listed in `errors`.
    int addDirectory(const QString &dir, QStringList *errors = nullptr);
    static QString userDirectory();

    QString name() const;
    int ruleCount() const;

    // Returns false for lines that are not a recognised System or Globals
    // message. Lines a player typed in chat never match, even when they
    // imitate a loot line, because only an empty speaker is accepted.
    bool parse(const QString &line, Event *event) const { return classify(line, event) == Kind::Event; }
    Kind classify(const QString &line, Event *event) const;

    static QString decodeEntities(QString text);

private:
    struct Rule {
        QString event;
        QString channel;
        QRegularExpression pattern;
        QStringList names;
    };

    struct Set {
        QString name;
        QString timestampFormat;
        QRegularExpression line;
        QList<Rule> rules;
    };
    static bool read(const QByteArray &json, Set *set, QString *error);

    QList<Set> m_sets;
};
