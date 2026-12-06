#include "gear.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QSaveFile>
#include <QStandardPaths>
#include <algorithm>

QString GearCatalog::defaultPath() {
    return QStandardPaths::writableLocation(QStandardPaths::GenericCacheLocation) + "/swirl/gear.json";
}

QList<QPair<QString, QString>> GearCatalog::sources() {
    return {{"weapons", "weapon"},
            {"weaponamplifiers", "amp"},
            {"medicaltools", "heal"},
            {"medicalchips", "heal"}};
}

GearCatalog::GearCatalog(const QString &path) : m_path(path.isEmpty() ? defaultPath() : path) {}

bool GearCatalog::load(QString *error) {
    QFile file(m_path);
    if (!file.open(QIODevice::ReadOnly)) {
        if (error)
            *error = QStringLiteral("no gear list yet");
        return false;
    }
    QJsonParseError parseError;
    const QJsonObject root = QJsonDocument::fromJson(file.readAll(), &parseError).object();
    if (parseError.error != QJsonParseError::NoError) {
        if (error)
            *error = parseError.errorString();
        return false;
    }
    m_items.clear();
    m_updated = QDateTime::fromString(root.value("updated").toString(), Qt::ISODate);
    for (const auto &value : root.value("items").toArray()) {
        const QJsonObject o = value.toObject();
        Entry entry;
        entry.endpoint = o.value("source").toString();
        entry.gear.slot = o.value("slot").toString();
        entry.gear.name = o.value("name").toString();
        entry.gear.decayPec = o.value("decay").toDouble();
        entry.gear.ammoBurn = o.value("ammo").toDouble();
        entry.gear.efficiency = o.value("efficiency").toDouble();
        entry.gear.maxHeal = o.value("heal").toDouble();
        if (!entry.gear.name.isEmpty())
            m_items << entry;
    }
    return true;
}

bool GearCatalog::save(QString *error) const {
    QJsonArray items;
    for (const Entry &entry : m_items) {
        QJsonObject o{{"source", entry.endpoint},
                      {"slot", entry.gear.slot},
                      {"name", entry.gear.name},
                      {"decay", entry.gear.decayPec},
                      {"ammo", entry.gear.ammoBurn}};
        if (entry.gear.efficiency > 0)
            o["efficiency"] = entry.gear.efficiency;
        if (entry.gear.maxHeal > 0)
            o["heal"] = entry.gear.maxHeal;
        items << o;
    }
    const QJsonObject root{{"source", "Entropia Nexus (api.entropianexus.com)"},
                           {"updated", m_updated.toString(Qt::ISODate)},
                           {"items", items}};

    QDir().mkpath(QFileInfo(m_path).absolutePath());
    QSaveFile file(m_path);
    if (!file.open(QIODevice::WriteOnly)) {
        if (error)
            *error = file.errorString();
        return false;
    }
    file.write(QJsonDocument(root).toJson(QJsonDocument::Compact));
    if (!file.commit()) {
        if (error)
            *error = file.errorString();
        return false;
    }
    return true;
}

int GearCatalog::addNexus(const QString &endpoint, const QByteArray &json, QString *error) {
    QString slot;
    for (const auto &source : sources())
        if (source.first == endpoint)
            slot = source.second;
    if (slot.isEmpty()) {
        if (error)
            *error = QStringLiteral("unknown list %1").arg(endpoint);
        return -1;
    }

    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(json, &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isArray()) {
        if (error)
            *error = QStringLiteral("%1: not a list (%2)").arg(endpoint, parseError.errorString());
        return -1;
    }

    QList<Entry> read;
    for (const auto &value : document.array()) {
        const QJsonObject item = value.toObject();
        const QJsonObject properties = item.value("Properties").toObject();
        const QJsonObject economy = properties.value("Economy").toObject();
        // Items without a decay figure can't be costed; leaving them out is
        // better than offering a weapon that looks free to fire.
        if (economy.value("Decay").isNull() || economy.value("Decay").isUndefined())
            continue;
        if (properties.value("Class").toString() == "Stationary")
            continue;
        Entry entry;
        entry.endpoint = endpoint;
        entry.gear.slot = slot;
        entry.gear.name = item.value("Name").toString().trimmed();
        entry.gear.decayPec = economy.value("Decay").toDouble();
        entry.gear.ammoBurn = economy.value("AmmoBurn").toDouble();
        entry.gear.efficiency = economy.value("Efficiency").toDouble();
        entry.gear.maxHeal = properties.value("MaxHeal").toDouble();
        // A heal chip that heals nothing (a resurrect chip) has no place in
        // a hunting loadout.
        if (slot == "heal" && entry.gear.maxHeal <= 0)
            continue;
        if (!entry.gear.name.isEmpty())
            read << entry;
    }
    if (read.isEmpty()) {
        if (error)
            *error = QStringLiteral("%1: no usable items").arg(endpoint);
        return -1;
    }

    m_items.erase(std::remove_if(m_items.begin(), m_items.end(),
                                 [&](const Entry &e) { return e.endpoint == endpoint; }),
                  m_items.end());
    m_items << read;
    return read.size();
}

QList<Gear> GearCatalog::search(const QString &query, const QString &slot, int limit) const {
    const QString needle = query.simplified();
    const QStringList words = needle.split(' ', Qt::SkipEmptyParts);
    struct Hit {
        int rank;
        const Gear *gear;
    };
    QList<Hit> hits;
    for (const Entry &entry : m_items) {
        if (entry.gear.slot != slot)
            continue;
        bool all = true;
        for (const QString &word : words)
            if (!entry.gear.name.contains(word, Qt::CaseInsensitive)) {
                all = false;
                break;
            }
        if (!all)
            continue;
        int rank = 2;
        if (entry.gear.name.compare(needle, Qt::CaseInsensitive) == 0)
            rank = 0;
        else if (entry.gear.name.startsWith(needle, Qt::CaseInsensitive))
            rank = 1;
        hits << Hit{rank, &entry.gear};
    }
    std::sort(hits.begin(), hits.end(), [](const Hit &a, const Hit &b) {
        if (a.rank != b.rank)
            return a.rank < b.rank;
        if (a.gear->name.size() != b.gear->name.size())
            return a.gear->name.size() < b.gear->name.size();
        return a.gear->name < b.gear->name;
    });
    QList<Gear> out;
    for (const Hit &hit : hits) {
        if (out.size() >= limit)
            break;
        out << *hit.gear;
    }
    return out;
}

std::optional<Gear> GearCatalog::find(const QString &name, const QString &slot) const {
    for (const Entry &entry : m_items)
        if (entry.gear.slot == slot && entry.gear.name.compare(name.trimmed(), Qt::CaseInsensitive) == 0)
            return entry.gear;
    return std::nullopt;
}

// --- Updater ------------------------------------------------------------

QString GearUpdater::apiBase() {
    const QString override = qEnvironmentVariable("SWIRL_NEXUS_API");
    return override.isEmpty() ? QStringLiteral("https://api.entropianexus.com") : override;
}

GearUpdater::GearUpdater(GearCatalog *catalog, QObject *parent)
    : QObject(parent), m_catalog(catalog), m_network(new QNetworkAccessManager(this)) {}

void GearUpdater::update() {
    if (isBusy())
        return;
    m_errors.clear();
    const auto sources = GearCatalog::sources();
    m_pending = sources.size();
    for (const auto &source : sources) {
        QNetworkRequest request(QUrl(apiBase() + "/" + source.first));
        request.setHeader(QNetworkRequest::UserAgentHeader, "swirl/" + QCoreApplication::applicationVersion());
        request.setTransferTimeout(60000);
        QNetworkReply *reply = m_network->get(request);
        const QString endpoint = source.first;
        connect(reply, &QNetworkReply::finished, this, [this, reply, endpoint] {
            reply->deleteLater();
            if (reply->error() != QNetworkReply::NoError) {
                m_errors << QStringLiteral("%1: %2").arg(endpoint, reply->errorString());
            } else {
                QString error;
                if (m_catalog->addNexus(endpoint, reply->readAll(), &error) < 0)
                    m_errors << error;
            }
            if (--m_pending > 0)
                return;
            // Keep whatever arrived: a list that failed keeps its last copy.
            QString saveError;
            const bool anyNew = m_errors.size() < GearCatalog::sources().size();
            if (anyNew) {
                m_catalog->setUpdated(QDateTime::currentDateTime());
                if (!m_catalog->save(&saveError))
                    m_errors << saveError;
            }
            emit finished(m_errors.isEmpty(), m_errors.join("; "));
        });
    }
}
