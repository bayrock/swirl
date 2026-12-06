#include "overlay.h"

#include <QCoreApplication>
#include <QGuiApplication>
#include <QQmlComponent>
#include <QQmlContext>
#include <QQmlEngine>
#include <QQuickWindow>
#include <QSettings>

#ifdef SWIRL_LAYER_SHELL
#include <LayerShellQt/Window>
#endif

namespace {

const QStringList Corners{"top-left", "top-right", "bottom-left", "bottom-right"};
constexpr int Margin = 16;

bool onWayland() {
    return QGuiApplication::platformName().startsWith("wayland");
}

} // namespace

Overlay::Overlay(QObject *parent) : QObject(parent) {
    QSettings settings("swirl", "swirl");
    const QString corner = settings.value("overlayCorner", m_corner).toString();
    if (Corners.contains(corner))
        m_corner = corner;
    // The window belongs to the QML engine's world; close it while the
    // engine is still there.
    if (QCoreApplication::instance())
        connect(QCoreApplication::instance(), &QCoreApplication::aboutToQuit, this, [this] { delete m_window; });
}

Overlay::~Overlay() {
    delete m_window;
}

void Overlay::attach(QQmlEngine *engine) {
    m_engine = engine;
    if (QSettings("swirl", "swirl").value("overlayVisible", false).toBool()) {
        // Not saved: this only restores what the settings already say.
        if (create()) {
            m_visible = true;
            place();
            m_window->show();
            emit visibleChanged();
        }
    }
}

bool Overlay::layerShell() const {
#ifdef SWIRL_LAYER_SHELL
    return onWayland();
#else
    return false;
#endif
}

void Overlay::save() const {
    QSettings settings("swirl", "swirl");
    settings.setValue("overlayVisible", m_visible);
    settings.setValue("overlayCorner", m_corner);
}

bool Overlay::create() {
    if (m_window)
        return true;
    if (!m_engine)
        return false;
    QQmlComponent component(m_engine, QUrl("qrc:/HuntOverlay.qml"));
    QObject *object = component.create(m_engine->rootContext());
    m_window = qobject_cast<QQuickWindow *>(object);
    if (!m_window) {
        qWarning("swirl: overlay: %s", qPrintable(component.errorString()));
        delete object;
        return false;
    }
    // Clicks go to the game underneath, and the overlay never takes focus.
    m_window->setFlags(m_window->flags() | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint |
                       Qt::WindowDoesNotAcceptFocus | Qt::WindowTransparentForInput | Qt::Tool);
#ifdef SWIRL_LAYER_SHELL
    // Must happen before the window is first shown, while it has no surface.
    if (onWayland()) {
        auto *layer = LayerShellQt::Window::get(m_window);
        layer->setLayer(LayerShellQt::Window::LayerOverlay);
        layer->setKeyboardInteractivity(LayerShellQt::Window::KeyboardInteractivityNone);
        layer->setExclusiveZone(0);
        layer->setScope("swirl-overlay");
        layer->setWantsToBeOnActiveScreen(true);
    }
#endif
    return true;
}

void Overlay::place() {
    if (!m_window)
        return;
    const bool top = m_corner.startsWith("top");
    const bool left = m_corner.endsWith("left");
#ifdef SWIRL_LAYER_SHELL
    if (onWayland()) {
        auto *layer = LayerShellQt::Window::get(m_window);
        LayerShellQt::Window::Anchors anchors;
        anchors |= top ? LayerShellQt::Window::AnchorTop : LayerShellQt::Window::AnchorBottom;
        anchors |= left ? LayerShellQt::Window::AnchorLeft : LayerShellQt::Window::AnchorRight;
        layer->setAnchors(anchors);
        layer->setMargins(QMargins(Margin, Margin, Margin, Margin));
        return;
    }
#endif
    // Elsewhere, place it by hand on the screen it opens on.
    const QRect area = m_window->screen()->availableGeometry();
    const int x = left ? area.left() + Margin : area.right() - m_window->width() - Margin;
    const int y = top ? area.top() + Margin : area.bottom() - m_window->height() - Margin;
    m_window->setPosition(x, y);
}

void Overlay::setVisible(bool visible) {
    if (visible == m_visible)
        return;
    if (visible && !create())
        return;
    m_visible = visible;
    if (visible) {
        place();
        m_window->show();
    } else if (m_window) {
        m_window->hide();
    }
    save();
    emit visibleChanged();
}

void Overlay::setCorner(const QString &corner) {
    if (corner == m_corner || !Corners.contains(corner))
        return;
    m_corner = corner;
    // A layer surface takes new anchors on its next commit; hiding and
    // showing again makes that happen at once on every compositor.
    if (m_visible && m_window) {
        m_window->hide();
        place();
        m_window->show();
    }
    save();
    emit cornerChanged();
}
