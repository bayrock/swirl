// Theme watching and rounding follow Omacut (MIT, David Heinemeier Hansson);
// the Noctalia palette support is Swirl's own.
#include "theme.h"

#include <QColor>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QStandardPaths>
#include <cmath>

Theme::Theme(const QString &omarchyDirectory, const QString &noctaliaFile, QObject *parent, const QString &hyprctl)
    : QObject(parent),
      m_omarchy(omarchyDirectory.isEmpty() ? QDir::homePath() + "/.local/state/omarchy/current" : omarchyDirectory),
      m_noctalia(noctaliaFile.isEmpty() ? QDir::homePath() + "/.config/noctalia/colors.json" : noctaliaFile) {
    m_debounce.setSingleShot(true);
    m_debounce.setInterval(80);
    connect(&m_watcher, &QFileSystemWatcher::directoryChanged, this, [this] { m_debounce.start(); });
    connect(&m_watcher, &QFileSystemWatcher::fileChanged, this, [this] { m_debounce.start(); });
    connect(&m_debounce, &QTimer::timeout, this, &Theme::reload);

    // Corners follow Hyprland's effective rounding, which themes and personal
    // overrides can both set, so ask hyprctl rather than reading its config.
    // Elsewhere (niri, GNOME, KDE) the corners stay sharp.
    m_hyprctl = !hyprctl.isEmpty() ? hyprctl
              : omarchyDirectory.isEmpty() && !qEnvironmentVariableIsEmpty("HYPRLAND_INSTANCE_SIGNATURE")
                  ? QStandardPaths::findExecutable("hyprctl") : QString();
    m_roundingTimeout.setSingleShot(true);
    m_roundingTimeout.setInterval(500);
    connect(&m_roundingTimeout, &QTimer::timeout, &m_roundingProcess, &QProcess::kill);
    connect(&m_roundingProcess, &QProcess::errorOccurred, this, [this] { m_roundingTimeout.stop(); });
    connect(&m_roundingProcess, &QProcess::finished, this, [this](int code, QProcess::ExitStatus status) {
        m_roundingTimeout.stop();
        const auto value = QJsonDocument::fromJson(m_roundingProcess.readAllStandardOutput()).object().value("int");
        if (code != 0 || status != QProcess::NormalExit || !value.isDouble() || value.toInt(-1) < 0)
            return;
        if (value.toInt() != m_radius) {
            m_radius = value.toInt();
            emit changed();
        }
    });
    m_roundingPoll.setInterval(1000);
    connect(&m_roundingPoll, &QTimer::timeout, this, &Theme::refreshRounding);
    if (!m_hyprctl.isEmpty())
        m_roundingPoll.start();
    reload();
}

Theme::~Theme() {
    if (m_roundingProcess.state() != QProcess::NotRunning) {
        m_roundingProcess.kill();
        m_roundingProcess.waitForFinished(1000);
    }
}

void Theme::refreshRounding() {
    if (m_hyprctl.isEmpty() || m_roundingProcess.state() != QProcess::NotRunning)
        return;
    m_roundingProcess.start(m_hyprctl, {"-j", "getoption", "decoration:rounding"});
    m_roundingTimeout.start();
}

bool Theme::readOmarchy(const QString &path, Palette *palette) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return false;
    const QString text = QString::fromUtf8(file.readAll());
    auto value = [&text](const char *key) {
        const QRegularExpression expression(
            QStringLiteral(R"re(^\s*%1\s*=\s*["'](#[0-9a-fA-F]{6})["'])re").arg(key),
            QRegularExpression::MultilineOption);
        return expression.match(text).captured(1);
    };
    const QString accent = value("accent");
    if (accent.isEmpty())
        return false;
    Palette p;
    p.source = "omarchy";
    p.accent = accent;
    auto set = [&value](QString &target, std::initializer_list<const char *> keys) {
        for (const char *key : keys) {
            const QString found = value(key);
            if (!found.isEmpty()) {
                target = found;
                return;
            }
        }
    };
    set(p.background, {"background"});
    set(p.surface, {"lighter_background", "selection"});
    set(p.foreground, {"foreground"});
    set(p.muted, {"muted", "dark_foreground"});
    set(p.positive, {"green"});
    set(p.negative, {"red"});
    *palette = p;
    return true;
}

// Noctalia writes Material roles as "mPrimary", "mSurface"...; PyreOS's
// palette files use "primary", "surface"... inside "dark". Accept both.
bool Theme::readNoctalia(const QString &path, Palette *palette) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return false;
    QJsonObject root = QJsonDocument::fromJson(file.readAll()).object();
    if (root.contains("dark") && root.value("dark").isObject())
        root = root.value("dark").toObject();
    auto value = [&root](const QString &role) {
        const QString camel = "m" + role.left(1).toUpper() + role.mid(1);
        for (const QString &key : {camel, role}) {
            const QString found = root.value(key).toString();
            if (QColor::isValidColorName(found))
                return QColor(found).name();
        }
        return QString();
    };
    const QString accent = value("primary");
    if (accent.isEmpty())
        return false;
    Palette p;
    p.source = "noctalia";
    p.accent = accent;
    if (const QString v = value("surface"); !v.isEmpty()) p.background = v;
    if (const QString v = value("surfaceVariant"); !v.isEmpty()) p.surface = v;
    else p.surface = QColor(p.background).lighter(130).name();
    if (const QString v = value("onSurface"); !v.isEmpty()) p.foreground = v;
    if (const QString v = value("onSurfaceVariant"); !v.isEmpty()) p.muted = v;
    if (const QString v = value("error"); !v.isEmpty()) p.negative = v;
    if (const QString v = value("tertiary"); !v.isEmpty()) p.positive = v;
    *palette = p;
    return true;
}

// Black or white, whichever reads on the accent (WCAG relative luminance).
QString Theme::accentForeground() const {
    const QColor c(m_palette.accent);
    auto linear = [](double v) { return v <= .04045 ? v / 12.92 : std::pow((v + .055) / 1.055, 2.4); };
    const double luminance = .2126 * linear(c.redF()) + .7152 * linear(c.greenF()) + .0722 * linear(c.blueF());
    return luminance > .179 ? "black" : "white";
}

// A theme switch replaces symlinks and files, so watch the parents too and
// re-arm after every change. Watching the nearest existing ancestor means
// installing Omarchy or Noctalia later works without restarting the app.
void Theme::watchNearest(const QString &path) {
    QString ancestor = path;
    while (!QFileInfo::exists(ancestor) && ancestor != "/")
        ancestor = QFileInfo(ancestor).absolutePath();
    QStringList candidates{ancestor, QFileInfo(ancestor).absolutePath()};
    if (QFileInfo::exists(path))
        candidates << path;
    for (const auto &candidate : candidates)
        if (QFileInfo::exists(candidate) && !m_watcher.files().contains(candidate)
            && !m_watcher.directories().contains(candidate))
            m_watcher.addPath(candidate);
}

void Theme::reload() {
    refreshRounding();
    const auto paths = m_watcher.files() + m_watcher.directories();
    if (!paths.isEmpty())
        m_watcher.removePaths(paths);
    const QString omarchyColors = m_omarchy + "/theme/colors.toml";
    watchNearest(m_omarchy + "/theme");
    watchNearest(omarchyColors);
    watchNearest(m_noctalia);

    Palette palette;
    if (!readOmarchy(omarchyColors, &palette))
        readNoctalia(m_noctalia, &palette);
    const bool different = palette.accent != m_palette.accent || palette.background != m_palette.background
                           || palette.foreground != m_palette.foreground || palette.source != m_palette.source;
    m_palette = palette;
    if (different)
        emit changed();
}
