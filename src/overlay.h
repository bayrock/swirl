#pragma once

#include <QObject>
#include <QPointer>
#include <QString>

class QQmlEngine;
class QQuickWindow;

// A small always-on-top readout of the running hunt (HuntOverlay.qml) for a
// fullscreen game. On Wayland it is a layer-shell surface in the overlay
// layer, which sits above fullscreen windows on Hyprland, niri, Sway and KDE
// and never takes the keyboard; clicks pass through it to the game.
class Overlay : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool visible READ isVisible WRITE setVisible NOTIFY visibleChanged)
    Q_PROPERTY(QString corner READ corner WRITE setCorner NOTIFY cornerChanged)
    Q_PROPERTY(bool layerShell READ layerShell CONSTANT)

public:
    // Make the Overlay before the QML engine, so it outlives the windows that
    // read it, then attach the engine once its context properties are set.
    explicit Overlay(QObject *parent = nullptr);
    ~Overlay() override;
    // Shows the overlay again if it was showing when Swirl last closed.
    void attach(QQmlEngine *engine);

    bool isVisible() const { return m_visible; }
    void setVisible(bool visible);
    Q_INVOKABLE void toggle() { setVisible(!m_visible); }

    // "top-left", "top-right", "bottom-left" or "bottom-right".
    QString corner() const { return m_corner; }
    void setCorner(const QString &corner);

    // Whether the compositor places the overlay above fullscreen windows.
    bool layerShell() const;

signals:
    void visibleChanged();
    void cornerChanged();

private:
    bool create();
    void place();
    void save() const;

    QQmlEngine *m_engine = nullptr;
    QPointer<QQuickWindow> m_window;
    bool m_visible = false;
    QString m_corner = QStringLiteral("top-right");
};
