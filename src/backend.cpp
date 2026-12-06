#include "backend.h"

#include <QFile>
#include <QFileInfo>
#include <QSettings>
#include <algorithm>

#include "loglocator.h"
#include "store.h"

Backend::Backend(const QString &storePath, const QString &settingsPath, QObject *parent)
    : QObject(parent), m_settingsPath(settingsPath), m_store(std::make_unique<Store>(storePath)) {
    std::unique_ptr<QSettings> settings = m_settingsPath.isEmpty()
        ? std::make_unique<QSettings>("swirl", "swirl")
        : std::make_unique<QSettings>(m_settingsPath, QSettings::IniFormat);
    m_avatar = settings->value("avatar").toString();
    m_costs.perShotPec = settings->value("costPerShotPec", 0.0).toDouble();
    m_costs.perHealPec = settings->value("costPerHealPec", 0.0).toDouble();
    m_logPath = settings->value("logPath").toString();
    m_session.setAvatar(m_avatar);
    m_session.setCosts(m_costs);

    connect(&m_tailer, &LogTailer::lines, this, &Backend::consume);
    refreshLogs();
    if (!m_store->isOpen())
        setStatus(tr("History is off: %1").arg(m_store->error()));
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
    settings->setValue("logPath", m_logPath);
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
    m_session.setCosts(m_costs);
    saveSettings();
    emit settingsChanged();
    emit updated();
}

void Backend::setCostPerHeal(double pec) {
    if (qFuzzyCompare(pec + 1, m_costs.perHealPec + 1))
        return;
    m_costs.perHealPec = qMax(0.0, pec);
    m_session.setCosts(m_costs);
    saveSettings();
    emit settingsChanged();
    emit updated();
}

bool Backend::start() {
    if (running())
        return true;
    if (m_logPath.isEmpty()) {
        setStatus(tr("No chat.log to follow. Pick one in Settings (S)."));
        return false;
    }
    m_session.reset();
    if (!m_tailer.start(m_logPath, false)) {
        setStatus(tr("Cannot follow %1").arg(m_logPath));
        return false;
    }
    if (m_store->isOpen())
        m_sessionId = m_store->beginSession(QString(), m_logPath, m_costs.perShotPec, m_costs.perHealPec);
    setStatus(tr("Tracking. Shoot something."));
    emit runningChanged();
    emit updated();
    return true;
}

void Backend::stop() {
    if (!running())
        return;
    m_tailer.poll();
    m_tailer.stop();
    if (m_sessionId && m_store->isOpen())
        m_store->endSession(m_sessionId, m_session.toJson());
    m_sessionId = 0;
    setStatus(tr("Stopped. Press Space to start a new session."));
    emit runningChanged();
}

bool Backend::replayFile(const QString &path) {
    stop();
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        setStatus(tr("Cannot open %1").arg(path));
        return false;
    }
    m_session.reset();
    QStringList lines;
    while (!file.atEnd())
        lines << QString::fromUtf8(file.readLine());
    consume(lines);
    setStatus(tr("Showing %1").arg(QFileInfo(path).fileName()));
    return true;
}

void Backend::consume(const QStringList &lines) {
    QList<Event> parsed;
    Event event;
    for (const QString &line : lines) {
        if (!m_parser.parse(line, &event))
            continue;
        m_session.add(event);
        parsed << event;
    }
    if (parsed.isEmpty())
        return;
    if (m_sessionId && m_store->isOpen())
        m_store->addEvents(m_sessionId, parsed);
    emit updated();
}

QVariantMap Backend::stats() const {
    const Session &s = m_session;
    const double hours = s.hours();
    return {
        {"shots", s.shots()},
        {"hits", s.hits()},
        {"kills", s.kills()},
        {"heals", s.heals()},
        {"deaths", s.deaths()},
        {"hitRate", s.hitRate()},
        {"critRate", s.critRate()},
        {"loot", s.lootPed()},
        {"cost", s.costPed()},
        {"net", s.netPed()},
        {"returnPercent", s.returnPercent()},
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
    for (const auto &item : items)
        out << QVariantMap{{"item", item.first}, {"value", item.second},
                           {"share", total > 0 ? item.second / total : 0.0}};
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
