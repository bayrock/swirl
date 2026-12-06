#include "markup.h"

#include <QRegularExpression>
#include <algorithm>

QString Markup::text() const {
    return absolute ? QStringLiteral("+%1").arg(value, 0, 'f', 2) : QStringLiteral("%1%").arg(value, 0, 'f', 1);
}

void MarkupBook::set(const Markup &markup) {
    if (markup.item.trimmed().isEmpty())
        return;
    Markup copy = markup;
    copy.item = markup.item.trimmed();
    m_items.insert(key(copy.item), copy);
}

void MarkupBook::remove(const QString &item) {
    m_items.remove(key(item));
}

std::optional<Markup> MarkupBook::get(const QString &item) const {
    const auto it = m_items.constFind(key(item));
    if (it == m_items.cend())
        return std::nullopt;
    return *it;
}

QList<Markup> MarkupBook::all() const {
    QList<Markup> out = m_items.values();
    std::sort(out.begin(), out.end(), [](const Markup &a, const Markup &b) {
        return a.item.compare(b.item, Qt::CaseInsensitive) < 0;
    });
    return out;
}

double MarkupBook::apply(const QString &item, double tt, double qty) const {
    const auto markup = get(item);
    return markup ? markup->apply(tt, qty) : tt;
}

std::optional<Markup> MarkupBook::parseValue(const QString &item, const QString &rawValue) {
    QString value = rawValue.trimmed();
    if (item.trimmed().isEmpty() || value.isEmpty())
        return std::nullopt;
    Markup markup;
    markup.item = item.trimmed();
    markup.updated = QDateTime::currentDateTime();
    bool hasPercent = false;
    if (value.startsWith('+')) {
        markup.absolute = true;
        value.remove(0, 1);
    }
    if (value.endsWith('%')) {
        hasPercent = true;
        value.chop(1);
    }
    // Accept a decimal comma ("104,5"), as many locales write it.
    value = value.trimmed().replace(',', '.');
    bool ok = false;
    markup.value = value.toDouble(&ok);
    if (!ok || markup.value < 0)
        return std::nullopt;
    if (markup.absolute && hasPercent)
        return std::nullopt;
    if (!markup.absolute && markup.value < 100)
        return std::nullopt;
    return markup;
}

QList<Markup> MarkupBook::parse(const QString &text, QStringList *skipped) {
    // The name is everything up to the last separator before the number.
    static const QRegularExpression line(
        QStringLiteral("^\\s*(?<item>.+?)[\\s,;:=]+(?<value>\\+?\\d+(?:[.,]\\d+)?\\s*%?)\\s*$"));
    QList<Markup> out;
    for (const QString &raw : text.split('\n')) {
        const QString trimmed = raw.trimmed();
        if (trimmed.isEmpty())
            continue;
        const auto match = line.match(trimmed);
        std::optional<Markup> markup;
        if (match.hasMatch())
            markup = parseValue(match.captured("item"), match.captured("value"));
        if (markup)
            out << *markup;
        else if (skipped)
            *skipped << trimmed;
    }
    return out;
}
