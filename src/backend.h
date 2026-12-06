#pragma once

#include <QJsonObject>
#include <QObject>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>
#include <memory>

#include "gear.h"
#include "logtailer.h"
#include "markup.h"
#include "parser.h"
#include "session.h"

class Store;

// The tracker as QML sees it: which log is followed, the running session's
// totals, the loadout and markup that turn shots and loot into PED, and the
// history of past sessions. All math lives in Session; this class feeds it
// and reshapes the results for QML.
class Backend : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool running READ running NOTIFY runningChanged)
    Q_PROPERTY(QString logPath READ logPath WRITE setLogPath NOTIFY logPathChanged)
    Q_PROPERTY(QStringList logCandidates READ logCandidates NOTIFY logPathChanged)
    Q_PROPERTY(QString status READ status NOTIFY statusChanged)
    Q_PROPERTY(QString avatar READ avatar WRITE setAvatar NOTIFY settingsChanged)
    Q_PROPERTY(double costPerShot READ costPerShot WRITE setCostPerShot NOTIFY settingsChanged)
    Q_PROPERTY(double costPerHeal READ costPerHeal WRITE setCostPerHeal NOTIFY settingsChanged)
    Q_PROPERTY(double stopLoss READ stopLoss WRITE setStopLoss NOTIFY settingsChanged)
    Q_PROPERTY(QString weapon READ weapon NOTIFY settingsChanged)
    Q_PROPERTY(QString amp READ amp NOTIFY settingsChanged)
    Q_PROPERTY(QString healTool READ healTool NOTIFY settingsChanged)
    Q_PROPERTY(QString loadoutText READ loadoutText NOTIFY settingsChanged)
    Q_PROPERTY(int gearCount READ gearCount NOTIFY gearChanged)
    Q_PROPERTY(QString gearMessage READ gearMessage NOTIFY gearChanged)
    Q_PROPERTY(bool gearBusy READ gearBusy NOTIFY gearChanged)
    Q_PROPERTY(QVariantMap stats READ stats NOTIFY updated)
    Q_PROPERTY(QVariantList recentLoot READ recentLoot NOTIFY updated)
    Q_PROPERTY(QVariantList topLoot READ topLoot NOTIFY updated)
    Q_PROPERTY(QVariantList skills READ skills NOTIFY updated)
    Q_PROPERTY(QVariantList globals READ globals NOTIFY updated)
    Q_PROPERTY(QVariantList history READ history NOTIFY updated)
    Q_PROPERTY(QVariantList markupList READ markupList NOTIFY markupChanged)
    Q_PROPERTY(QVariantList sessionList READ sessionList NOTIFY historyChanged)
    Q_PROPERTY(QVariantMap totals READ totals NOTIFY historyChanged)
    Q_PROPERTY(QVariantList skillTrends READ skillTrends NOTIFY historyChanged)
    Q_PROPERTY(qint64 viewing READ viewing NOTIFY updated)

public:
    // The paths are for tests; empty means the defaults.
    explicit Backend(const QString &storePath = {}, const QString &settingsPath = {},
                     const QString &gearPath = {}, QObject *parent = nullptr);
    ~Backend() override;

    // How many days the skills view looks back.
    static constexpr int TrendDays = 30;

    bool running() const { return m_tailer.isRunning(); }
    QString logPath() const { return m_logPath; }
    void setLogPath(const QString &path);
    QStringList logCandidates() const { return m_candidates; }
    QString status() const { return m_status; }

    QString avatar() const { return m_avatar; }
    void setAvatar(const QString &name);
    double costPerShot() const { return m_costs.perShotPec; }
    void setCostPerShot(double pec);
    double costPerHeal() const { return m_costs.perHealPec; }
    void setCostPerHeal(double pec);
    double stopLoss() const { return m_stopLoss; }
    void setStopLoss(double ped);

    QString weapon() const { return m_weapon; }
    QString amp() const { return m_amp; }
    QString healTool() const { return m_healTool; }
    QString loadoutText() const;
    int gearCount() const { return m_gear.size(); }
    QString gearMessage() const { return m_gearMessage; }
    bool gearBusy() const { return m_gearUpdater.isBusy(); }

    QVariantMap stats() const;
    QVariantList recentLoot() const;
    QVariantList topLoot() const;
    QVariantList skills() const;
    QVariantList globals() const;
    QVariantList history() const;
    QVariantList markupList() const;
    QVariantList sessionList() const { return m_sessionList; }
    QVariantMap totals() const { return m_totals; }
    QVariantList skillTrends() const { return m_skillTrends; }
    qint64 viewing() const { return m_viewing; }

    Q_INVOKABLE void refreshLogs();
    Q_INVOKABLE bool start();
    Q_INVOKABLE void stop();
    Q_INVOKABLE void toggle() { running() ? stop() : (void)start(); }
    // Reads a whole log into a fresh session without following it, e.g. to
    // look at yesterday's hunt or to try the app without the game running.
    Q_INVOKABLE bool replayFile(const QString &path);

    // Loadout: items from the Entropia Nexus list fill in the costs.
    Q_INVOKABLE QVariantList searchGear(const QString &query, const QString &slot) const;
    Q_INVOKABLE void setGear(const QString &slot, const QString &name);
    Q_INVOKABLE void updateGear();

    // Markup: "104.5", "104.5%" or "+12.5"; empty removes the entry.
    Q_INVOKABLE bool setMarkup(const QString &item, const QString &value);
    Q_INVOKABLE QString importMarkup(const QString &text);
    Q_INVOKABLE QString markupFor(const QString &item) const;

    // History.
    Q_INVOKABLE void refreshHistory();
    Q_INVOKABLE bool openSession(qint64 id);
    Q_INVOKABLE bool deleteSession(qint64 id);

    const Session &session() const { return m_session; }
    const MarkupBook &markup() const { return m_markup; }

signals:
    void runningChanged();
    void logPathChanged();
    void statusChanged();
    void settingsChanged();
    void gearChanged();
    void markupChanged();
    void historyChanged();
    void updated();

private:
    void consume(const QStringList &lines);
    void setStatus(const QString &status);
    void saveSettings();
    void applyLoadout();
    // Sessions cut short by a crash have events but no totals; rebuild them.
    void recoverSessions();
    double lootWithMarkup(const QJsonObject &summary) const;
    double weekNet() const;

    QString m_settingsPath;
    QString m_logPath;
    QStringList m_candidates;
    QString m_status;
    QString m_avatar;
    Costs m_costs;
    double m_stopLoss = 300;
    QString m_weapon, m_amp, m_healTool;

    Parser m_parser;
    Session m_session;
    LogTailer m_tailer;
    std::unique_ptr<Store> m_store;
    qint64 m_sessionId = 0;
    qint64 m_viewing = 0;
    int m_unknownLines = 0;

    GearCatalog m_gear;
    GearUpdater m_gearUpdater;
    QString m_gearMessage;
    MarkupBook m_markup;

    QVariantList m_sessionList;
    QVariantMap m_totals;
    QVariantList m_skillTrends;
};
