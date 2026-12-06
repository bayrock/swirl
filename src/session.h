#pragma once

#include <QDateTime>
#include <QJsonObject>
#include <QList>
#include <QMap>
#include <QString>

#include "markup.h"
#include "parser.h"

// What a hunt costs per action, in PEC (1 PED = 100 PEC). A shot costs the
// weapon's and attachments' decay plus ammo burn / 100; see CostModel later.
struct Costs {
    double perShotPec = 0;
    double perHealPec = 0;
};

// Totals for one hunting session, fed one Event at a time. Kept free of Qt
// GUI types so the CLI, the GUI and the tests share exactly the same math.
class Session {
public:
    struct Loot {
        QDateTime time;
        QString item;
        double qty = 0;
        double value = 0;
    };
    struct Global {
        QDateTime time;
        QString type;
        QString who;
        QString what;
        double ped = 0;
        bool hof = false;
        bool mine = false;
    };

    void setAvatar(const QString &name) { m_avatar = name; }
    void setCosts(const Costs &costs) { m_costs = costs; }
    Costs costs() const { return m_costs; }

    void add(const Event &event);
    void reset();

    // Loot lines that arrive this soon after "Mission completed" are mission
    // rewards (e.g. Universal Ammo), not loot from a kill.
    static constexpr int MissionRewardSeconds = 3;

    int shots() const { return m_hits + m_crits + m_misses; }
    int hits() const { return m_hits + m_crits; }
    int crits() const { return m_crits; }
    int misses() const { return m_misses; }
    int kills() const { return m_kills; }
    int heals() const { return m_heals; }
    int deaths() const { return m_deaths; }
    int enhancerBreaks() const { return m_enhancerBreaks; }

    double lootPed() const { return m_lootPed; }
    double missionPed() const { return m_missionPed; }
    double enhancerShrapnelPed() const { return m_enhancerShrapnelPed; }
    double damageDealt() const { return m_damageDealt; }
    double damageTaken() const { return m_damageTaken; }
    double healed() const { return m_healed; }

    double costPed() const;
    double netPed() const { return m_lootPed - costPed(); }
    // Loot valued at what it sells for, using the player's markup entries.
    double lootWithMarkup(const MarkupBook &markup) const;
    double returnWithMarkup(const MarkupBook &markup) const;
    // TT loot as a percentage of what was spent; 0 until something is spent.
    double returnPercent() const;
    double hitRate() const { return shots() ? 100.0 * hits() / shots() : 0; }
    double critRate() const { return hits() ? 100.0 * m_crits / hits() : 0; }
    double damagePerPec() const;

    QDateTime started() const { return m_first; }
    QDateTime lastSeen() const { return m_last; }
    double hours() const;

    const QMap<QString, double> &skills() const { return m_skills; }
    const QMap<QString, double> &attributes() const { return m_attributes; }
    const QMap<QString, double> &lootByItem() const { return m_lootByItem; }
    const QMap<QString, double> &lootQtyByItem() const { return m_lootQtyByItem; }
    const QList<Loot> &loot() const { return m_loot; }
    const QList<Global> &globals() const { return m_globals; }
    int myGlobals() const { return m_myGlobals; }
    int myHofs() const { return m_myHofs; }
    // Return percentage after each kill, for the session chart.
    const QList<double> &returnHistory() const { return m_returnHistory; }

    QJsonObject toJson() const;

private:
    QString m_avatar;
    Costs m_costs;

    int m_hits = 0, m_crits = 0, m_misses = 0, m_kills = 0, m_heals = 0, m_deaths = 0;
    int m_enhancerBreaks = 0, m_myGlobals = 0, m_myHofs = 0;
    double m_lootPed = 0, m_missionPed = 0, m_enhancerShrapnelPed = 0;
    double m_damageDealt = 0, m_damageTaken = 0, m_healed = 0;

    QDateTime m_first, m_last, m_lastKillTime, m_lastMission;
    QMap<QString, double> m_skills, m_attributes, m_lootByItem, m_lootQtyByItem;
    QList<Loot> m_loot;
    QList<Global> m_globals;
    QList<double> m_returnHistory;
};
