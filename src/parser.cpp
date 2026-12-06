#include "parser.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QStandardPaths>
#include <QJsonArray>
#include <QJsonDocument>

double Event::number(const QString &key) const {
    QString value = fields.value(key);
    value.remove(',');
    return value.toDouble();
}

QJsonObject Event::toJson() const {
    QJsonObject object;
    object["type"] = type;
    object["time"] = time.toString(Qt::ISODate);
    QJsonObject values;
    for (auto it = fields.cbegin(); it != fields.cend(); ++it)
        values[it.key()] = it.value();
    object["fields"] = values;
    return object;
}

Parser::Parser() {
    load(":/patterns/classic.json");
    addDirectory(userDirectory());
}

QString Parser::userDirectory() {
    return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + "/swirl/patterns";
}

QString Parser::name() const {
    QStringList names;
    for (const Set &set : m_sets)
        names << set.name;
    return names.join(" + ");
}

int Parser::ruleCount() const {
    int count = 0;
    for (const Set &set : m_sets)
        count += set.rules.size();
    return count;
}

static bool readFile(const QString &path, QByteArray *data, QString *error) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        if (error)
            *error = QStringLiteral("cannot open %1").arg(path);
        return false;
    }
    *data = file.readAll();
    return true;
}

bool Parser::load(const QString &path, QString *error) {
    QByteArray data;
    return readFile(path, &data, error) && loadJson(data, error);
}

bool Parser::add(const QString &path, QString *error) {
    QByteArray data;
    return readFile(path, &data, error) && addJson(data, error);
}

bool Parser::loadJson(const QByteArray &json, QString *error) {
    Set set;
    if (!read(json, &set, error))
        return false;
    m_sets = {set};
    return true;
}

bool Parser::addJson(const QByteArray &json, QString *error) {
    Set set;
    if (!read(json, &set, error))
        return false;
    m_sets.prepend(set);
    return true;
}

int Parser::addDirectory(const QString &dir, QStringList *errors) {
    int added = 0;
    const auto files = QDir(dir).entryInfoList({"*.json"}, QDir::Files, QDir::Name);
    for (const QFileInfo &file : files) {
        QString error;
        if (add(file.absoluteFilePath(), &error))
            ++added;
        else if (errors)
            *errors << QStringLiteral("%1: %2").arg(file.fileName(), error);
    }
    return added;
}

bool Parser::read(const QByteArray &json, Set *set, QString *error) {
    auto fail = [error](const QString &message) {
        if (error)
            *error = message;
        return false;
    };

    QJsonParseError parseError;
    const QJsonObject root = QJsonDocument::fromJson(json, &parseError).object();
    if (parseError.error != QJsonParseError::NoError)
        return fail(parseError.errorString());

    QRegularExpression line(root.value("line").toString());
    if (!line.isValid())
        return fail(QStringLiteral("line pattern: %1").arg(line.errorString()));
    for (const char *group : {"ts", "channel", "speaker", "body"})
        if (!line.namedCaptureGroups().contains(group))
            return fail(QStringLiteral("line pattern needs a (?<%1>...) group").arg(group));

    QList<Rule> rules;
    const QJsonArray array = root.value("rules").toArray();
    for (const auto &value : array) {
        const QJsonObject object = value.toObject();
        Rule rule{object.value("event").toString(), object.value("channel").toString(),
                  QRegularExpression(object.value("pattern").toString()), {}};
        if (rule.event.isEmpty() || !rule.pattern.isValid())
            return fail(QStringLiteral("rule %1 (%2): %3")
                            .arg(rules.size())
                            .arg(rule.event, rule.pattern.errorString()));
        for (const auto &name : rule.pattern.namedCaptureGroups())
            if (!name.isEmpty())
                rule.names << name;
        rule.pattern.optimize();
        rules << rule;
    }
    if (rules.isEmpty())
        return fail("no rules");

    line.optimize();
    set->name = root.value("name").toString();
    set->timestampFormat = root.value("timestamp").toString("yyyy-MM-dd HH:mm:ss");
    set->line = line;
    set->rules = rules;
    return true;
}

// The client escapes HTML in message text, sometimes twice
// ("Brown &amp;amp; Gold Paint"), so decode until nothing changes.
QString Parser::decodeEntities(QString text) {
    if (!text.contains('&'))
        return text;
    for (int pass = 0; pass < 3; ++pass) {
        const QString before = text;
        text.replace("&quot;", "\"").replace("&#39;", "'").replace("&apos;", "'")
            .replace("&lt;", "<").replace("&gt;", ">").replace("&amp;", "&");
        if (text == before)
            break;
    }
    return text;
}

Parser::Kind Parser::classify(const QString &rawLine, Event *event) const {
    QString line = rawLine;
    while (line.endsWith('\r') || line.endsWith('\n'))
        line.chop(1);
    if (line.startsWith(QChar(0xFEFF)))
        line.remove(0, 1);
    if (line.trimmed().isEmpty())
        return Kind::Chat;

    bool knownShape = false;
    for (const Set &set : m_sets) {
        const auto match = set.line.match(line);
        if (!match.hasMatch())
            continue;
        knownShape = true;
        if (!match.captured("speaker").isEmpty())
            return Kind::Chat;

        const QString channel = match.captured("channel");
        const QString body = decodeEntities(match.captured("body"));
        for (const auto &rule : set.rules) {
            if (!rule.channel.isEmpty() && rule.channel != channel)
                continue;
            const auto found = rule.pattern.match(body);
            if (!found.hasMatch())
                continue;
            event->type = rule.event;
            event->time = QDateTime::fromString(match.captured("ts"), set.timestampFormat);
            event->raw = line;
            event->fields.clear();
            for (const auto &name : rule.names) {
                const QString value = found.captured(name);
                if (!value.isNull())
                    event->fields.insert(name, value);
            }
            return Kind::Event;
        }
    }
    // A line that fits a known shape but no rule is a system message Swirl
    // doesn't count (repairs, trades, ...). One that fits no shape at all may
    // be a new client's format, which is worth hearing about.
    return knownShape ? Kind::Skipped : Kind::Unknown;
}
