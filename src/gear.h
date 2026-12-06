#pragma once

#include <QDateTime>
#include <QList>
#include <QObject>
#include <QString>
#include <QStringList>
#include <optional>

class QNetworkAccessManager;

// One weapon, amplifier or healing tool, with what a use costs. Decay and
// ammo burn come from Entropia Nexus as the game's item info shows them:
// decay in PEC per use, ammo burn in ammo units (100 units = 1 PEC).
struct Gear {
    QString slot; // "weapon", "amp" or "heal"
    QString name;
    double decayPec = 0;
    double ammoBurn = 0;
    double efficiency = 0; // percent; 0 when the item has none
    double maxHeal = 0;    // heals only

    double costPec() const { return decayPec + ammoBurn / 100.0; }
};

// A local copy of the item lists Swirl needs from the Entropia Nexus API,
// slimmed to the few numbers above and kept in ~/.cache/swirl/gear.json so
// picking a loadout works offline and does not hit the API on every start.
class GearCatalog {
public:
    explicit GearCatalog(const QString &path = {});

    static QString defaultPath();
    // The Nexus endpoints read, and the loadout slot each one fills.
    static QList<QPair<QString, QString>> sources();

    QString path() const { return m_path; }
    bool load(QString *error = nullptr);
    // Writes beside the cache and renames, so a failed write never leaves a
    // half-written file behind.
    bool save(QString *error = nullptr) const;

    // Replaces every item of `slot` that came from `endpoint` with the ones in
    // a Nexus response. Returns how many were read, or -1 with `error` set.
    int addNexus(const QString &endpoint, const QByteArray &json, QString *error = nullptr);

    int size() const { return m_items.size(); }
    QDateTime updated() const { return m_updated; }
    void setUpdated(const QDateTime &when) { m_updated = when; }

    // Items in `slot` whose name holds every word of `query`, best first:
    // exact names, then names starting with the query, then shorter names.
    QList<Gear> search(const QString &query, const QString &slot, int limit = 12) const;
    std::optional<Gear> find(const QString &name, const QString &slot) const;

private:
    struct Entry {
        QString endpoint;
        Gear gear;
    };

    QString m_path;
    QDateTime m_updated;
    QList<Entry> m_items;
};

// Downloads the Nexus lists into a GearCatalog. The requests carry nothing
// about the player: only the public item lists are fetched.
class GearUpdater : public QObject {
    Q_OBJECT

public:
    explicit GearUpdater(GearCatalog *catalog, QObject *parent = nullptr);

    static QString apiBase();

    bool isBusy() const { return m_pending > 0; }
    void update();

signals:
    void finished(bool ok, const QString &message);

private:
    GearCatalog *m_catalog;
    QNetworkAccessManager *m_network = nullptr;
    int m_pending = 0;
    QStringList m_errors;
};
