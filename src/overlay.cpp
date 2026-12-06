#include "overlay.h"

#include <QCoreApplication>
#include <QGuiApplication>
#include <QQmlComponent>
#include <QQmlContext>
#include <QQmlEngine>
#include <QQuickWindow>
#include <QSettings>
#include <QTimer>

#ifdef SWIRL_LAYER_SHELL
#include <LayerShellQt/Window>
#endif

namespace {

const QStringList Corners{"top-left", "top-right", "bottom-left", "bottom-right"};
constexpr int MaxOffset = 4000;
constexpr int PeekMs = 2500;

bool onWayland() {
    return QGuiApplication::platformName().startsWith("wayland");
}

} // namespace

Overlay::Overlay(QObject *parent) : QObject(parent) {
    QSettings settings("swirl", "swirl");
    const QString corner = settings.value("overlayCorner", m_corner).toString();
    if (Corners.contains(corner))
        m_corner = corner;
    m_offsetX = qBound(0, settings.value("overlayOffsetX", m_offsetX).toInt(), MaxOffset);
    m_offsetY = qBound(0, settings.value("overlayOffsetY", m_offsetY).toInt(), MaxOffset);

    m_peek = new QTimer(this);
    m_peek->setSingleShot(true);
    m_peek->setInterval(PeekMs);
    connect(m_peek, &QTimer::timeout, this, &Overlay::update);
    if (auto *app = qobject_cast<QGuiApplication *>(QCoreApplication::instance())) {
        m_appActive = app->applicationState() == Qt::ApplicationActive;
        connect(app, &QGuiApplication::applicationStateChanged, this, [this](Qt::ApplicationState state) {
            m_appActive = state == Qt::ApplicationActive;
            update();
        });
    }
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
    // Not saved: this only restores what the settings already say.
    if (QSettings("swirl", "swirl").value("overlayVisible", false).toBool() && create()) {
        m_visible = true;
        update();
        emit visibleChanged();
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
    settings.setValue("overlayOffsetX", m_offsetX);
    settings.setValue("overlayOffsetY", m_offsetY);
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
        layer->setMargins(QMargins(m_offsetX, m_offsetY, m_offsetX, m_offsetY));
        return;
    }
#endif
    // Elsewhere, place it by hand on the screen it opens on.
    const QRect area = m_window->screen()->availableGeometry();
    const int x = left ? area.left() + m_offsetX : area.right() - m_window->width() - m_offsetX;
    const int y = top ? area.top() + m_offsetY : area.bottom() - m_window->height() - m_offsetY;
    m_window->setPosition(x, y);
}

void Overlay::update() {
    const bool show = m_visible && m_window && (!m_appActive || m_peek->isActive());
    if (!m_window)
        return;
    if (show && !m_window->isVisible()) {
        place();
        m_window->show();
    } else if (!show && m_window->isVisible()) {
        m_window->hide();
    }
}

void Overlay::peek() {
    if (!m_visible)
        return;
    m_peek->start();
    update();
}

void Overlay::moved() {
    // A layer surface takes new anchors and margins on its next commit;
    // hiding and showing again makes that happen at once on every
    // compositor.
    if (m_window && m_window->isVisible())
        m_window->hide();
    save();
    peek();
    update();
}

void Overlay::setVisible(bool visible) {
    if (visible == m_visible)
        return;
    if (visible && !create())
        return;
    m_visible = visible;
    // Turned on from inside Swirl, so show where it is before it steps
    // aside for Swirl's window.
    if (visible)
        m_peek->start();
    update();
    save();
    emit visibleChanged();
}

void Overlay::setCorner(const QString &corner) {
    if (corner == m_corner || !Corners.contains(corner))
        return;
    m_corner = corner;
    moved();
    emit cornerChanged();
}

void Overlay::setOffsetX(int pixels) {
    pixels = qBound(0, pixels, MaxOffset);
    if (pixels == m_offsetX)
        return;
    m_offsetX = pixels;
    moved();
    emit offsetChanged();
}

void Overlay::setOffsetY(int pixels) {
    pixels = qBound(0, pixels, MaxOffset);
    if (pixels == m_offsetY)
        return;
    m_offsetY = pixels;
    moved();
    emit offsetChanged();
}
