#include "backend.h"

#include <QDate>
#include <QFile>
#include <QFileInfo>
#include <QLocale>
#include <QSet>
#include <QSettings>
#include <algorithm>

#include "loglocator.h"
#include "store.h"

namespace {

// Lines Swirl must fail to read in a row before it suspects a new log format.
constexpr int UnknownLinesBeforeWarning = 20;

QDate weekStart(const QDate &day) {
    return day.addDays(1 - day.dayOfWeek());
}

QString pec(double value) {
    return QString::number(value, 'f', 3);
}

} // namespace

Backend::Backend(const QString &storePath, const QString &settingsPath, const QString &gearPath, QObject *parent)
    : QObject(parent), m_settingsPath(settingsPath), m_store(std::make_unique<Store>(storePath)),
      m_gear(gearPath), m_gearUpdater(&m_gear) {
    std::unique_ptr<QSettings> settings = m_settingsPath.isEmpty()
        ? std::make_unique<QSettings>("swirl", "swirl")
        : std::make_unique<QSettings>(m_settingsPath, QSettings::IniFormat);
    m_avatar = settings->value("avatar").toString();
    m_costs.perShotPec = settings->value("costPerShotPec", 0.0).toDouble();
    m_costs.perHealPec = settings->value("costPerHealPec", 0.0).toDouble();
    m_stopLoss = settings->value("stopLossPed", 300.0).toDouble();
    m_logPath = settings->value("logPath").toString();
    m_weapon = settings->value("weapon").toString();
    m_amp = settings->value("amp").toString();
    m_healTool = settings->value("healTool").toString();
    m_session.setAvatar(m_avatar);
    m_session.setCosts(m_costs);

    m_gear.load();
    m_gearMessage = m_gear.size()
        ? tr("%1 items from Entropia Nexus, updated %2").arg(m_gear.size()).arg(m_gear.updated().date().toString(Qt::ISODate))
        : tr("No item list yet. Download it to pick gear by name.");
    connect(&m_gearUpdater, &GearUpdater::finished, this, [this](bool ok, const QString &message) {
        m_gearMessage = ok ? tr("%1 items from Entropia Nexus, updated %2")
                                 .arg(m_gear.size())
                                 .arg(m_gear.updated().date().toString(Qt::ISODate))
                           : tr("Download failed: %1").arg(message);
        applyLoadout();
        emit gearChanged();
        emit settingsChanged();
        emit updated();
    });

    connect(&m_tailer, &LogTailer::lines, this, &Backend::consume);
    refreshLogs();
    if (m_store->isOpen()) {
        m_markup = m_store->markup();
        recoverSessions();
        refreshHistory();
    } else {
        setStatus(tr("History is off: %1").arg(m_store->error()));
    }
}

Backend::~Backend() {
    stop();
}

void Backend::saveSettings() {
    std::unique_ptr<QSettings> settings = m_settingsPath.isEmpty()
        ? std::make_unique<QSettings>("swirl", "swirl")
        : std::make_unique<QSettings>(m_settingsPath, QSettings::IniFormat);
    settings->setValue("avatar", m_avatar);
    settings->setValue("costPerShotPec", m_costs.perShotPec);
    settings->setValue("costPerHealPec", m_costs.perHealPec);
    settings->setValue("stopLossPed", m_stopLoss);
    settings->setValue("logPath", m_logPath);
    settings->setValue("weapon", m_weapon);
    settings->setValue("amp", m_amp);
    settings->setValue("healTool", m_healTool);
}

void Backend::setStatus(const QString &status) {
    if (status == m_status)
        return;
    m_status = status;
    emit statusChanged();
}

void Backend::refreshLogs() {
    QStringList candidates;
    for (const auto &found : LogLocator().find())
        candidates << found.path;
    m_candidates = candidates;
    if ((m_logPath.isEmpty() || !QFileInfo::exists(m_logPath)) && !candidates.isEmpty())
        m_logPath = candidates.first();
    emit logPathChanged();
    if (!running())
        setStatus(m_logPath.isEmpty()
                      ? tr("No chat.log found. In the game, turn on Options > HUD > Main Chat Logging.")
                      : tr("Ready. Press Space to start a session."));
}

void Backend::setLogPath(const QString &path) {
    if (path == m_logPath)
        return;
    const bool wasRunning = running();
    if (wasRunning)
        stop();
    m_logPath = path;
    saveSettings();
    emit logPathChanged();
    if (wasRunning)
        start();
}

void Backend::setAvatar(const QString &name) {
    if (name == m_avatar)
        return;
    m_avatar = name;
    m_session.setAvatar(name);
    saveSettings();
    emit settingsChanged();
}

void Backend::setCostPerShot(double pec) {
    if (qFuzzyCompare(pec + 1, m_costs.perShotPec + 1))
        return;
    m_costs.perShotPec = qMax(0.0, pec);
    if (!m_viewing)
        m_session.setCosts(m_costs);
    saveSettings();
    emit settingsChanged();
    emit updated();
}

void Backend::setCostPerHeal(double pec) {
    if (qFuzzyCompare(pec + 1, m_costs.perHealPec + 1))
        return;
    m_costs.perHealPec = qMax(0.0, pec);
    if (!m_viewing)
        m_session.setCosts(m_costs);
    saveSettings();
    emit settingsChanged();
    emit updated();
}

void Backend::setStopLoss(double ped) {
    if (qFuzzyCompare(ped + 1, m_stopLoss + 1))
        return;
    m_stopLoss = qMax(0.0, ped);
    saveSettings();
    emit settingsChanged();
    emit updated();
}

// --- Loadout --------------------------------------------------------------

QVariantList Backend::searchGear(const QString &query, const QString &slot) const {
    QVariantList out;
    for (const Gear &gear : m_gear.search(query, slot))
        out << QVariantMap{{"name", gear.name}, {"cost", gear.costPec()}, {"efficiency", gear.efficiency},
                           {"heal", gear.maxHeal}};
    return out;
}

void Backend::setGear(const QString &slot, const QString &name) {
    QString *target = slot == "weapon" ? &m_weapon : slot == "amp" ? &m_amp : slot == "heal" ? &m_healTool : nullptr;
    if (!target)
        return;
    if (name.trimmed().isEmpty()) {
        target->clear();
    } else {
        const auto gear = m_gear.find(name, slot);
        if (!gear)
            return;
        *target = gear->name;
    }
    applyLoadout();
    saveSettings();
    emit settingsChanged();
    emit updated();
}

void Backend::applyLoadout() {
    const auto weapon = m_gear.find(m_weapon, "weapon");
    const auto amp = m_gear.find(m_amp, "amp");
    const auto heal = m_gear.find(m_healTool, "heal");
    // A shot's cost comes from the list only once a weapon is picked; until
    // then a typed-in cost per shot stays as it is.
    if (weapon)
        m_costs.perShotPec = weapon->costPec() + (amp ? amp->costPec() : 0.0);
    if (heal)
        m_costs.perHealPec = heal->costPec();
    if (!m_viewing)
        m_session.setCosts(m_costs);
}

QString Backend::loadoutText() const {
    const auto weapon = m_gear.find(m_weapon, "weapon");
    const auto amp = m_gear.find(m_amp, "amp");
    const auto heal = m_gear.find(m_healTool, "heal");
    QStringList lines;
    if (weapon) {
        double sum = weapon->costPec();
        QString shot = QStringLiteral("%1 %2").arg(weapon->name, pec(weapon->costPec()));
        if (amp) {
            shot += QStringLiteral(" + %1 %2").arg(amp->name, pec(amp->costPec()));
            sum += amp->costPec();
        }
        shot = tr("%1 = %2 PEC a shot").arg(shot, pec(sum));
        if (qAbs(sum - m_costs.perShotPec) > 0.0005)
            shot += " " + tr("(you set %1)").arg(pec(m_costs.perShotPec));
        lines << shot;
    }
    if (heal) {
        QString line = tr("%1 = %2 PEC a heal").arg(heal->name, pec(heal->costPec()));
        if (qAbs(heal->costPec() - m_costs.perHealPec) > 0.0005)
            line += " " + tr("(you set %1)").arg(pec(m_costs.perHealPec));
        lines << line;
    }
    return lines.join('\n');
}

void Backend::updateGear() {
    if (m_gearUpdater.isBusy())
        return;
    m_gearMessage = tr("Downloading the item lists from Entropia Nexus…");
    m_gearUpdater.update();
    emit gearChanged();
}

// --- Tracking -------------------------------------------------------------

bool Backend::start() {
    if (running())
        return true;
    if (m_logPath.isEmpty()) {
        setStatus(tr("No chat.log to follow. Pick one in Settings (S)."));
        return false;
    }
    m_viewing = 0;
    m_unknownLines = 0;
    m_session.reset();
    m_session.setCosts(m_costs);
    if (!m_tailer.start(m_logPath, false)) {
        setStatus(tr("Cannot follow %1").arg(m_logPath));
        return false;
    }
    if (m_store->isOpen()) {
        QStringList loadout;
        for (const QString &name : {m_weapon, m_amp, m_healTool})
            if (!name.isEmpty())
                loadout << name;
        m_sessionId = m_store->beginSession(QString(), m_logPath, m_costs.perShotPec, m_costs.perHealPec,
                                            loadout.join(" · "));
    }
    setStatus(tr("Tracking. Shoot something."));
    emit runningChanged();
    emit updated();
    refreshHistory();
    return true;
}

void Backend::stop() {
    if (!running())
        return;
    m_tailer.poll();
    m_tailer.stop();
    if (m_sessionId && m_store->isOpen())
        m_store->endSession(m_sessionId, m_session.toJson(), m_session.lastSeen());
    m_sessionId = 0;
    setStatus(tr("Stopped. Press Space to start a new session."));
    emit runningChanged();
    refreshHistory();
}

bool Backend::replayFile(const QString &path) {
    stop();
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        setStatus(tr("Cannot open %1").arg(path));
        return false;
    }
    m_viewing = 0;
    m_unknownLines = 0;
    m_session.reset();
    m_session.setCosts(m_costs);
    QStringList lines;
    while (!file.atEnd())
        lines << QString::fromUtf8(file.readLine());
    consume(lines);
    if (m_status.isEmpty() || m_session.shots() + m_session.kills() > 0 || m_unknownLines < UnknownLinesBeforeWarning)
        setStatus(tr("Showing %1").arg(QFileInfo(path).fileName()));
    emit updated();
    return true;
}

void Backend::consume(const QStringList &lines) {
    QList<Event> parsed;
    Event event;
    for (const QString &line : lines) {
        switch (m_parser.classify(line, &event)) {
        case Parser::Kind::Event:
            m_session.add(event);
            parsed << event;
            break;
        case Parser::Kind::Unknown:
            ++m_unknownLines;
            break;
        default:
            break;
        }
    }
    // A log full of lines in no known shape, and nothing read from it, is
    // most likely a client whose format Swirl doesn't know yet.
    if (parsed.isEmpty() && m_session.started().isNull() && m_unknownLines >= UnknownLinesBeforeWarning)
        setStatus(tr("This log's lines are in a format Swirl doesn't know. Run \"swirl unmatched\" on it to see them."));
    if (parsed.isEmpty())
        return;
    if (m_sessionId && m_store->isOpen())
        m_store->addEvents(m_sessionId, parsed);
    emit updated();
}

// --- Markup ---------------------------------------------------------------

bool Backend::setMarkup(const QString &item, const QString &value) {
    if (item.trimmed().isEmpty())
        return false;
    if (value.trimmed().isEmpty()) {
        m_markup.remove(item);
        if (m_store->isOpen())
            m_store->removeMarkup(item);
    } else {
        const auto markup = MarkupBook::parseValue(item, value);
        if (!markup)
            return false;
        m_markup.set(*markup);
        if (m_store->isOpen())
            m_store->setMarkup(*markup);
    }
    emit markupChanged();
    emit updated();
    refreshHistory();
    return true;
}

QString Backend::importMarkup(const QString &text) {
    QStringList skipped;
    const QList<Markup> read = MarkupBook::parse(text, &skipped);
    for (const Markup &markup : read) {
        m_markup.set(markup);
        if (m_store->isOpen())
            m_store->setMarkup(markup);
    }
    if (!read.isEmpty()) {
        emit markupChanged();
        emit updated();
        refreshHistory();
    }
    QString message = tr("Read %n item(s).", "", read.size());
    if (!skipped.isEmpty())
        message += " " + tr("Skipped %n line(s) without a markup Swirl understands: %1", "", skipped.size())
                             .arg(skipped.mid(0, 3).join(" · "));
    return message;
}

QString Backend::markupFor(const QString &item) const {
    const auto markup = m_markup.get(item);
    return markup ? markup->text() : QString();
}

QVariantList Backend::markupList() const {
    QVariantList looted, rest;
    QList<QPair<QString, double>> items;
    for (auto it = m_session.lootByItem().cbegin(); it != m_session.lootByItem().cend(); ++it)
        items << qMakePair(it.key(), it.value());
    std::sort(items.begin(), items.end(), [](const auto &a, const auto &b) { return a.second > b.second; });
    QSet<QString> seen;
    for (const auto &item : items) {
        const auto markup = m_markup.get(item.first);
        const double qty = m_session.lootQtyByItem().value(item.first);
        looted << QVariantMap{{"item", item.first},
                              {"markup", markup ? markup->text() : QString()},
                              {"tt", item.second},
                              {"withMarkup", m_markup.apply(item.first, item.second, qty)},
                              {"looted", true},
                              {"updated", markup ? markup->updated.date().toString(Qt::ISODate) : QString()}};
        seen.insert(item.first.toCaseFolded());
    }
    for (const Markup &markup : m_markup.all()) {
        if (seen.contains(markup.item.toCaseFolded()))
            continue;
        rest << QVariantMap{{"item", markup.item},
                            {"markup", markup.text()},
                            {"tt", 0.0},
                            {"withMarkup", 0.0},
                            {"looted", false},
                            {"updated", markup.updated.date().toString(Qt::ISODate)}};
    }
    return looted + rest;
}

// --- History --------------------------------------------------------------

double Backend::lootWithMarkup(const QJsonObject &summary) const {
    const QJsonObject items = summary.value("loot_by_item").toObject();
    const QJsonObject quantities = summary.value("loot_qty_by_item").toObject();
    double total = 0;
    for (auto it = items.begin(); it != items.end(); ++it)
        total += m_markup.apply(it.key(), it.value().toDouble(), quantities.value(it.key()).toDouble());
    return total;
}

void Backend::recoverSessions() {
    for (const Store::SessionRow &row : m_store->sessions()) {
        if (row.ended.isValid() || row.id == m_sessionId)
            continue;
        const QList<Event> events = m_store->events(row.id);
        Session session;
        session.setAvatar(m_avatar);
        session.setCosts({row.perShotPec, row.perHealPec});
        for (const Event &event : events)
            session.add(event);
        m_store->endSession(row.id, session.toJson(), session.lastSeen());
    }
}

double Backend::weekNet() const {
    double net = 0;
    const QDate monday = weekStart(QDate::currentDate());
    for (const QVariant &value : m_sessionList) {
        const QVariantMap row = value.toMap();
        if (row.value("live").toBool() || row.value("day").toDate() < monday)
            continue;
        net += row.value("netMu").toDouble();
    }
    if (running())
        net += m_session.lootWithMarkup(m_markup) - m_session.costPed();
    return net;
}

void Backend::refreshHistory() {
    QVariantList rows;
    double hours = 0, loot = 0, lootMu = 0, cost = 0, mission = 0;
    int kills = 0, count = 0;
    if (m_store->isOpen()) {
        for (const Store::SessionRow &row : m_store->sessions()) {
            if (row.id == m_sessionId)
                continue;
            const QJsonObject &s = row.summary;
            const QDateTime started = QDateTime::fromString(s.value("started").toString(), Qt::ISODate).isValid()
                ? QDateTime::fromString(s.value("started").toString(), Qt::ISODate)
                : row.started;
            const double rowCost = s.value("cost_ped").toDouble();
            const double rowLoot = s.value("loot_ped").toDouble();
            const double rowMu = lootWithMarkup(s);
            rows << QVariantMap{{"id", row.id},
                                {"day", started.date()},
                                {"date", started.date().toString(Qt::ISODate)},
                                {"time", started.time().toString("HH:mm")},
                                {"hours", s.value("hours").toDouble()},
                                {"kills", s.value("kills").toInt()},
                                {"loot", rowLoot},
                                {"lootMu", rowMu},
                                {"cost", rowCost},
                                {"net", rowLoot - rowCost},
                                {"netMu", rowMu - rowCost},
                                {"returnPercent", rowCost > 0 ? 100.0 * rowLoot / rowCost : 0.0},
                                {"returnMu", rowCost > 0 ? 100.0 * rowMu / rowCost : 0.0},
                                {"mission", s.value("mission_ped").toDouble()},
                                {"loadout", row.loadout},
                                {"live", false}};
            ++count;
            hours += s.value("hours").toDouble();
            kills += s.value("kills").toInt();
            loot += rowLoot;
            lootMu += rowMu;
            cost += rowCost;
            mission += s.value("mission_ped").toDouble();
        }
    }
    m_sessionList = rows;
    const QDate monday = weekStart(QDate::currentDate());
    m_totals = QVariantMap{{"sessions", count},
                           {"hours", hours},
                           {"kills", kills},
                           {"loot", loot},
                           {"lootMu", lootMu},
                           {"cost", cost},
                           {"net", loot - cost},
                           {"netMu", lootMu - cost},
                           {"returnPercent", cost > 0 ? 100.0 * loot / cost : 0.0},
                           {"returnMu", cost > 0 ? 100.0 * lootMu / cost : 0.0},
                           {"mission", mission},
                           {"weekStart", monday.toString(Qt::ISODate)},
                           {"weekNet", weekNet()}};

    // Skills over time: the last TrendDays days, one value per day.
    QVariantList trends;
    if (m_store->isOpen()) {
        const QDate today = QDate::currentDate();
        const QDate from = today.addDays(1 - TrendDays);
        struct Trend {
            bool attribute = false;
            QList<double> days;
            double total = 0, week = 0;
        };
        QMap<QString, Trend> byName;
        for (const Store::SkillDay &day : m_store->skillDays(from)) {
            Trend &trend = byName[day.name];
            if (trend.days.isEmpty())
                trend.days = QList<double>(TrendDays, 0.0);
            trend.attribute = day.attribute;
            const qint64 index = from.daysTo(day.day);
            if (index < 0 || index >= TrendDays)
                continue;
            trend.days[index] += day.amount;
            trend.total += day.amount;
            if (day.day >= monday)
                trend.week += day.amount;
        }
        QList<QPair<QString, Trend>> sorted;
        for (auto it = byName.cbegin(); it != byName.cend(); ++it)
            sorted << qMakePair(it.key(), it.value());
        std::sort(sorted.begin(), sorted.end(), [](const auto &a, const auto &b) { return a.second.total > b.second.total; });
        for (const auto &entry : sorted) {
            QVariantList days;
            for (double value : entry.second.days)
                days << value;
            trends << QVariantMap{{"name", entry.first}, {"attribute", entry.second.attribute},
                                  {"total", entry.second.total}, {"week", entry.second.week}, {"days", days}};
        }
    }
    m_skillTrends = trends;
    emit historyChanged();
    emit updated();
}

bool Backend::openSession(qint64 id) {
    if (running() || !m_store->isOpen())
        return false;
    for (const Store::SessionRow &row : m_store->sessions()) {
        if (row.id != id)
            continue;
        m_session.reset();
        m_session.setCosts({row.perShotPec, row.perHealPec});
        for (const Event &event : m_store->events(id))
            m_session.add(event);
        m_viewing = id;
        m_unknownLines = 0;
        setStatus(tr("Showing the session from %1. Press Space to start a new one.")
                      .arg(QLocale().toString(m_session.started(), QLocale::ShortFormat)));
        emit updated();
        emit markupChanged();
        return true;
    }
    return false;
}

bool Backend::deleteSession(qint64 id) {
    if (id == m_sessionId || !m_store->isOpen())
        return false;
    if (!m_store->deleteSession(id))
        return false;
    if (m_viewing == id) {
        m_viewing = 0;
        m_session.reset();
        m_session.setCosts(m_costs);
        setStatus(tr("Ready. Press Space to start a session."));
    }
    refreshHistory();
    return true;
}

// --- Views of the current session -----------------------------------------

QVariantMap Backend::stats() const {
    const Session &s = m_session;
    const double hours = s.hours();
    const double lootMu = s.lootWithMarkup(m_markup);
    bool hasMarkup = false;
    for (auto it = s.lootByItem().cbegin(); it != s.lootByItem().cend() && !hasMarkup; ++it)
        hasMarkup = m_markup.get(it.key()).has_value();
    const double week = m_viewing ? m_totals.value("weekNet").toDouble() : weekNet();
    return {
        {"shots", s.shots()},
        {"hits", s.hits()},
        {"kills", s.kills()},
        {"heals", s.heals()},
        {"deaths", s.deaths()},
        {"hitRate", s.hitRate()},
        {"critRate", s.critRate()},
        {"loot", s.lootPed()},
        {"lootMu", lootMu},
        {"hasMarkup", hasMarkup},
        {"cost", s.costPed()},
        {"net", s.netPed()},
        {"netMu", lootMu - s.costPed()},
        {"returnPercent", s.returnPercent()},
        {"returnMu", s.returnWithMarkup(m_markup)},
        {"hasCost", s.costs().perShotPec > 0},
        {"hours", hours},
        {"costPerHour", hours > 0.01 ? s.costPed() / hours : 0.0},
        {"damagePerPec", s.damagePerPec()},
        {"damageDealt", s.damageDealt()},
        {"damageTaken", s.damageTaken()},
        {"healed", s.healed()},
        {"mission", s.missionPed()},
        {"enhancerBreaks", s.enhancerBreaks()},
        {"myGlobals", s.myGlobals()},
        {"myHofs", s.myHofs()},
        {"lootPerKill", s.kills() ? s.lootPed() / s.kills() : 0.0},
        {"weekNet", week},
        {"stopLoss", m_stopLoss},
        {"overStopLoss", m_stopLoss > 0 && week <= -m_stopLoss},
        {"unknownLines", m_unknownLines},
    };
}

QVariantList Backend::recentLoot() const {
    QVariantList out;
    const auto &loot = m_session.loot();
    for (qsizetype i = loot.size() - 1; i >= 0 && out.size() < 60; --i)
        out << QVariantMap{{"time", loot[i].time.toString("HH:mm:ss")}, {"item", loot[i].item},
                           {"qty", loot[i].qty}, {"value", loot[i].value}};
    return out;
}

QVariantList Backend::topLoot() const {
    QList<QPair<QString, double>> items;
    for (auto it = m_session.lootByItem().cbegin(); it != m_session.lootByItem().cend(); ++it)
        items << qMakePair(it.key(), it.value());
    std::sort(items.begin(), items.end(), [](const auto &a, const auto &b) { return a.second > b.second; });
    const double total = m_session.lootPed();
    QVariantList out;
    for (const auto &item : items) {
        const auto markup = m_markup.get(item.first);
        out << QVariantMap{{"item", item.first},
                           {"value", item.second},
                           {"share", total > 0 ? item.second / total : 0.0},
                           {"markup", markup ? markup->text() : QString()}};
    }
    return out;
}

QVariantList Backend::skills() const {
    QList<QPair<QString, double>> rows;
    for (auto it = m_session.skills().cbegin(); it != m_session.skills().cend(); ++it)
        rows << qMakePair(it.key(), it.value());
    for (auto it = m_session.attributes().cbegin(); it != m_session.attributes().cend(); ++it)
        rows << qMakePair(it.key(), it.value());
    std::sort(rows.begin(), rows.end(), [](const auto &a, const auto &b) { return a.second > b.second; });
    QVariantList out;
    for (const auto &row : rows)
        out << QVariantMap{{"name", row.first}, {"amount", row.second},
                           {"attribute", m_session.attributes().contains(row.first)}};
    return out;
}

QVariantList Backend::globals() const {
    QVariantList out;
    const auto &globals = m_session.globals();
    for (qsizetype i = globals.size() - 1; i >= 0 && out.size() < 40; --i) {
        const auto &g = globals[i];
        out << QVariantMap{{"time", g.time.toString("HH:mm")}, {"who", g.who}, {"what", g.what},
                           {"ped", g.ped}, {"hof", g.hof}, {"mine", g.mine}, {"type", g.type}};
    }
    return out;
}

QVariantList Backend::history() const {
    QVariantList out;
    for (double value : m_session.returnHistory())
        out << value;
    return out;
}
