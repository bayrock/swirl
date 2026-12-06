#pragma once

#include <QFileSystemWatcher>
#include <QObject>
#include <QProcess>
#include <QTimer>

// The desktop's colors, live. Omarchy keeps them in
// ~/.local/state/omarchy/current/theme/colors.toml; PyreOS (and any desktop
// running the Noctalia shell) in ~/.config/noctalia/colors.json. Whichever
// exists is followed, Omarchy first, and a dark palette of our own is used
// when neither does, so the app looks right on any Linux desktop.
class Theme : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString accent READ accent NOTIFY changed)
    Q_PROPERTY(QString accentForeground READ accentForeground NOTIFY changed)
    Q_PROPERTY(QString background READ background NOTIFY changed)
    Q_PROPERTY(QString surface READ surface NOTIFY changed)
    Q_PROPERTY(QString foreground READ foreground NOTIFY changed)
    Q_PROPERTY(QString muted READ muted NOTIFY changed)
    Q_PROPERTY(QString positive READ positive NOTIFY changed)
    Q_PROPERTY(QString negative READ negative NOTIFY changed)
    Q_PROPERTY(QString source READ source NOTIFY changed)
    Q_PROPERTY(int radius READ radius NOTIFY changed)

public:
    struct Palette {
        QString accent = "#FFD60A";
        QString background = "#0e0e10";
        QString surface = "#1a1a1e";
        QString foreground = "#e8e8ea";
        QString muted = "#8a8a92";
        QString positive = "#7fd08a";
        QString negative = "#ef6f6c";
        QString source = "default";
    };

    explicit Theme(const QString &omarchyDirectory = {}, const QString &noctaliaFile = {},
                   QObject *parent = nullptr, const QString &hyprctl = {});
    ~Theme() override;

    QString accent() const { return m_palette.accent; }
    QString accentForeground() const;
    QString background() const { return m_palette.background; }
    QString surface() const { return m_palette.surface; }
    QString foreground() const { return m_palette.foreground; }
    QString muted() const { return m_palette.muted; }
    QString positive() const { return m_palette.positive; }
    QString negative() const { return m_palette.negative; }
    QString source() const { return m_palette.source; }
    int radius() const { return m_radius; }

    static bool readOmarchy(const QString &colorsToml, Palette *palette);
    static bool readNoctalia(const QString &colorsJson, Palette *palette);

signals:
    void changed();

private:
    void reload();
    void refreshRounding();
    void watchNearest(const QString &path);

    QString m_omarchy;
    QString m_noctalia;
    Palette m_palette;
    QFileSystemWatcher m_watcher;
    QTimer m_debounce;
    QString m_hyprctl;
    int m_radius = 0;
    QProcess m_roundingProcess;
    QTimer m_roundingPoll, m_roundingTimeout;
};
