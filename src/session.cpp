#include "session.h"

#include <QJsonArray>

void Session::reset() {
    const QString avatar = m_avatar;
    const Costs costs = m_costs;
    *this = Session();
    m_avatar = avatar;
    m_costs = costs;
}

double Session::costPed() const {
    return (shots() * m_costs.perShotPec + m_heals * m_costs.perHealPec) / 100.0;
}

double Session::returnPercent() const {
    const double cost = costPed();
    return cost > 0 ? 100.0 * m_lootPed / cost : 0;
}

double Session::lootWithMarkup(const MarkupBook &markup) const {
    double total = 0;
    for (auto it = m_lootByItem.cbegin(); it != m_lootByItem.cend(); ++it)
        total += markup.apply(it.key(), it.value(), m_lootQtyByItem.value(it.key()));
    return total;
}

double Session::returnWithMarkup(const MarkupBook &markup) const {
    const double cost = costPed();
    return cost > 0 ? 100.0 * lootWithMarkup(markup) / cost : 0;
}

double Session::damagePerPec() const {
    const double pec = shots() * m_costs.perShotPec;
    return pec > 0 ? m_damageDealt / pec : 0;
}

double Session::hours() const {
    if (!m_first.isValid() || !m_last.isValid())
        return 0;
    return m_first.secsTo(m_last) / 3600.0;
}

void Session::add(const Event &event) {
    if (event.time.isValid()) {
        if (!m_first.isValid())
            m_first = event.time;
        m_last = event.time;
    }

    const QString &type = event.type;
    if (type == "loot") {
        const double value = event.number("value");
        // Mission payouts are income, but counting them as loot would make a
        // hunt look better than the shooting was.
        if (m_lastMission.isValid() && m_lastMission.secsTo(event.time) <= MissionRewardSeconds) {
            m_missionPed += value;
            return;
        }
        // Every item from one kill is logged in the same second, so a new
        // timestamp means a new kill.
        const bool newKill = event.time != m_lastKillTime || m_kills == 0;
        if (newKill) {
            ++m_kills;
            m_lastKillTime = event.time;
        }
        m_lootPed += value;
        m_lootByItem[event.text("item")] += value;
        m_lootQtyByItem[event.text("item")] += event.number("qty");
        m_loot << Loot{event.time, event.text("item"), event.number("qty"), value};
        if (newKill)
            m_returnHistory << returnPercent();
        else
            m_returnHistory.last() = returnPercent();
    } else if (type == "damage_dealt") {
        ++m_hits;
        m_damageDealt += event.number("amount");
    } else if (type == "crit_dealt") {
        ++m_crits;
        m_damageDealt += event.number("amount");
    } else if (type == "miss" || type == "target_avoided") {
        ++m_misses;
    } else if (type == "damage_taken" || type == "crit_taken") {
        m_damageTaken += event.number("amount");
    } else if (type == "heal_self" || type == "heal_other") {
        ++m_heals;
        m_healed += event.number("amount");
    } else if (type == "skill") {
        m_skills[event.text("skill")] += event.number("amount");
    } else if (type == "attribute") {
        m_attributes[event.text("attribute")] += event.number("amount");
    } else if (type == "enhancer_break") {
        ++m_enhancerBreaks;
        m_enhancerShrapnelPed += event.number("value");
    } else if (type == "death") {
        ++m_deaths;
    } else if (type == "mission_done") {
        m_lastMission = event.time;
    } else if (type.startsWith("global_")) {
        Global global;
        global.time = event.time;
        global.type = type.mid(7);
        global.who = event.fields.contains("team") ? event.text("team") : event.text("player");
        for (const char *key : {"mob", "resource", "item"})
            if (event.fields.contains(key))
                global.what = event.text(key);
        global.ped = event.number("value") / (event.text("unit") == "PEC" ? 100.0 : 1.0);
        global.hof = !event.text("hof").isEmpty();
        global.mine = !m_avatar.isEmpty() && global.who.compare(m_avatar, Qt::CaseInsensitive) == 0;
        if (global.mine) {
            ++m_myGlobals;
            if (global.hof)
                ++m_myHofs;
        }
        m_globals << global;
    }
}

QJsonObject Session::toJson() const {
    QJsonObject o;
    o["started"] = m_first.toString(Qt::ISODate);
    o["last_seen"] = m_last.toString(Qt::ISODate);
    o["hours"] = hours();
    o["cost_per_shot_pec"] = m_costs.perShotPec;
    o["cost_per_heal_pec"] = m_costs.perHealPec;
    o["shots"] = shots();
    o["hits"] = hits();
    o["crits"] = m_crits;
    o["misses"] = m_misses;
    o["hit_rate"] = hitRate();
    o["crit_rate"] = critRate();
    o["kills"] = m_kills;
    o["heals"] = m_heals;
    o["deaths"] = m_deaths;
    o["damage_dealt"] = m_damageDealt;
    o["damage_taken"] = m_damageTaken;
    o["healed"] = m_healed;
    o["damage_per_pec"] = damagePerPec();
    o["loot_ped"] = m_lootPed;
    o["cost_ped"] = costPed();
    o["net_ped"] = netPed();
    o["return_percent"] = returnPercent();
    o["mission_ped"] = m_missionPed;
    o["enhancer_breaks"] = m_enhancerBreaks;
    o["enhancer_shrapnel_ped"] = m_enhancerShrapnelPed;
    o["my_globals"] = m_myGlobals;
    o["my_hofs"] = m_myHofs;
    o["globals_seen"] = m_globals.size();

    QJsonObject skills, attributes, items, quantities;
    for (auto it = m_skills.cbegin(); it != m_skills.cend(); ++it)
        skills[it.key()] = it.value();
    for (auto it = m_attributes.cbegin(); it != m_attributes.cend(); ++it)
        attributes[it.key()] = it.value();
    for (auto it = m_lootByItem.cbegin(); it != m_lootByItem.cend(); ++it)
        items[it.key()] = it.value();
    for (auto it = m_lootQtyByItem.cbegin(); it != m_lootQtyByItem.cend(); ++it)
        quantities[it.key()] = it.value();
    o["skills"] = skills;
    o["attributes"] = attributes;
    o["loot_by_item"] = items;
    o["loot_qty_by_item"] = quantities;
    return o;
}
