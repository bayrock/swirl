#pragma once

#include <QObject>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>
#include <memory>

#include "logtailer.h"
#include "parser.h"
#include "session.h"

class Store;

// The tracker as QML sees it: which log is followed, the running session's
// totals, and the settings that turn shots into PED. All math lives in
// Session; this class only feeds it and reshapes the results for QML.
class Backend : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool running READ running NOTIFY runningChanged)
    Q_PROPERTY(QString logPath READ logPath WRITE setLogPath NOTIFY logPathChanged)
    Q_PROPERTY(QStringList logCandidates READ logCandidates NOTIFY logPathChanged)
    Q_PROPERTY(QString status READ status NOTIFY statusChanged)
    Q_PROPERTY(QString avatar READ avatar WRITE setAvatar NOTIFY settingsChanged)
    Q_PROPERTY(double costPerShot READ costPerShot WRITE setCostPerShot NOTIFY settingsChanged)
    Q_PROPERTY(double costPerHeal READ costPerHeal WRITE setCostPerHeal NOTIFY settingsChanged)
    Q_PROPERTY(QVariantMap stats READ stats NOTIFY updated)
    Q_PROPERTY(QVariantList recentLoot READ recentLoot NOTIFY updated)
    Q_PROPERTY(QVariantList topLoot READ topLoot NOTIFY updated)
    Q_PROPERTY(QVariantList skills READ skills NOTIFY updated)
    Q_PROPERTY(QVariantList globals READ globals NOTIFY updated)
    Q_PROPERTY(QVariantList history READ history NOTIFY updated)

public:
    // `storePath` and `settingsPath` are for tests; empty means the defaults.
    explicit Backend(const QString &storePath = {}, const QString &settingsPath = {}, QObject *parent = nullptr);
    ~Backend() override;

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

    QVariantMap stats() const;
    QVariantList recentLoot() const;
    QVariantList topLoot() const;
    QVariantList skills() const;
    QVariantList globals() const;
    QVariantList history() const;

    Q_INVOKABLE void refreshLogs();
    Q_INVOKABLE bool start();
    Q_INVOKABLE void stop();
    Q_INVOKABLE void toggle() { running() ? stop() : (void)start(); }
    // Reads a whole log into a fresh session without following it, e.g. to
    // look at yesterday's hunt or to try the app without the game running.
    Q_INVOKABLE bool replayFile(const QString &path);

    const Session &session() const { return m_session; }

signals:
    void runningChanged();
    void logPathChanged();
    void statusChanged();
    void settingsChanged();
    void updated();

private:
    void consume(const QStringList &lines);
    void setStatus(const QString &status);
    void saveSettings();

    QString m_settingsPath;
    QString m_logPath;
    QStringList m_candidates;
    QString m_status;
    QString m_avatar;
    Costs m_costs;

    Parser m_parser;
    Session m_session;
    LogTailer m_tailer;
    std::unique_ptr<Store> m_store;
    qint64 m_sessionId = 0;
};
