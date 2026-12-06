#pragma once

#include <QDateTime>
#include <QHash>
#include <QList>
#include <QString>
#include <QStringList>
#include <optional>

// What an item sells for above its TT value. Stackable loot (oils, hides,
// ores) sells by percent of TT; single items such as a looted gun sell for a
// fixed amount of PED above TT, written "+12.50" in game.
struct Markup {
    QString item;
    double value = 100;    // percent, or PED above TT when `absolute`
    bool absolute = false;
    QDateTime updated;

    // What `qty` of the item worth `tt` PED at the trade terminal sells for.
    double apply(double tt, double qty) const { return absolute ? tt + value * qty : tt * value / 100.0; }
    QString text() const;
};

// Every markup the player has entered. Items without one count at TT (100%),
// which is never better than the truth, so return with markup can only be
// understated, never flattered.
class MarkupBook {
public:
    void set(const Markup &markup);
    void remove(const QString &item);
    void clear() { m_items.clear(); }
    std::optional<Markup> get(const QString &item) const;
    QList<Markup> all() const;
    int size() const { return m_items.size(); }

    double apply(const QString &item, double tt, double qty) const;

    // Reads "Animal Oil Residue 104.5%", "Animal Oil Residue<Tab>104.5" or
    // "Looted Gun (L) +12.50", one item per line, as copied from the auction
    // or a spreadsheet. A plain number below 100 is ambiguous (a percent can't
    // be under 100, and a PED amount needs its "+"), so it is skipped and its
    // line returned in `skipped`.
    static QList<Markup> parse(const QString &text, QStringList *skipped = nullptr);
    // One entry typed into the app: "104.5", "104.5%" or "+12.5".
    static std::optional<Markup> parseValue(const QString &item, const QString &value);

private:
    static QString key(const QString &item) { return item.trimmed().toCaseFolded(); }
    QHash<QString, Markup> m_items;
};
