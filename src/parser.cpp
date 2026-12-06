#include "parser.h"

#include <QFile>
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
}

bool Parser::load(const QString &path, QString *error) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        if (error)
            *error = QStringLiteral("cannot open %1").arg(path);
        return false;
    }
    return loadJson(file.readAll(), error);
}

bool Parser::loadJson(const QByteArray &json, QString *error) {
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
    m_name = root.value("name").toString();
    m_timestampFormat = root.value("timestamp").toString("yyyy-MM-dd HH:mm:ss");
    m_line = line;
    m_rules = rules;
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

bool Parser::parse(const QString &rawLine, Event *event) const {
    QString line = rawLine;
    while (line.endsWith('\r') || line.endsWith('\n'))
        line.chop(1);
    if (line.startsWith(QChar(0xFEFF)))
        line.remove(0, 1);

    const auto match = m_line.match(line);
    if (!match.hasMatch() || !match.captured("speaker").isEmpty())
        return false;

    const QString channel = match.captured("channel");
    const QString body = decodeEntities(match.captured("body"));
    for (const auto &rule : m_rules) {
        if (!rule.channel.isEmpty() && rule.channel != channel)
            continue;
        const auto found = rule.pattern.match(body);
        if (!found.hasMatch())
            continue;
        event->type = rule.event;
        event->time = QDateTime::fromString(match.captured("ts"), m_timestampFormat);
        event->raw = line;
        event->fields.clear();
        for (const auto &name : rule.names) {
            const QString value = found.captured(name);
            if (!value.isNull())
                event->fields.insert(name, value);
        }
        return true;
    }
    return false;
}
