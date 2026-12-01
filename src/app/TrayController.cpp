#include "app/TrayController.h"

#include <QAction>
#include <QCursor>
#include <QGuiApplication>
#include <QIcon>
#include <QMenu>
#include <QScreen>

#include <algorithm>

namespace {

constexpr int kEdgeMargin = 8;
// A tray click moves focus around; ignoring focus loss briefly keeps the window from
// hiding right after it was shown.
constexpr int kIgnoreFocusLossMs = 750;
constexpr int kFocusCheckDelayMs = 120;

} // namespace

TrayController::TrayController(QObject *parent)
    : QObject(parent)
{
    m_menu = new QMenu();
    QAction *open = m_menu->addAction(tr("Open TimerTool"));
    m_summaryAction = m_menu->addAction(m_nextEventText);
    m_summaryAction->setEnabled(false);
    m_silenceAction = m_menu->addAction(tr("Silence active notification"));
    m_silenceAction->setVisible(false);
    m_menu->addSeparator();
    QAction *exit = m_menu->addAction(tr("Exit"));

    connect(open, &QAction::triggered, this, &TrayController::showWindow);
    connect(m_silenceAction, &QAction::triggered, this, &TrayController::silenceRequested);
    connect(exit, &QAction::triggered, this, &TrayController::requestExit);

    m_tray.setIcon(QIcon(QStringLiteral(":/icons/app_icon.png")));
    m_tray.setToolTip(QStringLiteral("TimerTool"));
    m_tray.setContextMenu(m_menu);
    connect(&m_tray, &QSystemTrayIcon::activated, this, &TrayController::onActivated);
    connect(&m_tray, &QSystemTrayIcon::messageClicked, this, &TrayController::showWindow);
    if (QSystemTrayIcon::isSystemTrayAvailable()) {
        m_tray.show();
    }

    m_focusCheck.setSingleShot(true);
    m_focusCheck.setInterval(kFocusCheckDelayMs);
    connect(&m_focusCheck, &QTimer::timeout, this, &TrayController::hideIfFocusLost);
    connect(qGuiApp, &QGuiApplication::focusWindowChanged, this,
            &TrayController::onFocusWindowChanged);
}

void TrayController::setWindow(QQuickWindow *window)
{
    m_window = window;
}

void TrayController::setDialogOpen(bool open)
{
    if (m_dialogOpen == open) {
        return;
    }
    m_dialogOpen = open;
    emit dialogOpenChanged();
}

void TrayController::setNextEventText(const QString &text)
{
    if (m_nextEventText == text) {
        return;
    }
    m_nextEventText = text;
    m_summaryAction->setText(text);
    emit nextEventTextChanged();
}

void TrayController::setSilenceAvailable(bool available)
{
    if (m_silenceAvailable == available) {
        return;
    }
    m_silenceAvailable = available;
    m_silenceAction->setVisible(available);
    emit silenceAvailableChanged();
}

QPoint TrayController::placeNear(const QRect &anchor, const QRect &screenFull,
                                 const QRect &screenAvailable, const QSize &size)
{
    const QRect area = screenAvailable.adjusted(kEdgeMargin, kEdgeMargin, -kEdgeMargin, -kEdgeMargin);
    const auto clampX = [&](int x) { return std::clamp(x, area.left(), std::max(area.left(), area.right() - size.width() + 1)); };
    const auto clampY = [&](int y) { return std::clamp(y, area.top(), std::max(area.top(), area.bottom() - size.height() + 1)); };

    if (anchor.isEmpty()) {
        return {clampX(area.right() - size.width() + 1), clampY(area.bottom() - size.height() + 1)};
    }

    // The taskbar is the strip between the full screen and its usable area.
    const bool taskbarOnLeft = screenAvailable.left() > screenFull.left();
    const bool taskbarOnRight = screenAvailable.right() < screenFull.right();
    const bool taskbarOnTop = screenAvailable.top() > screenFull.top();
    const QPoint center = anchor.center();
    if (taskbarOnLeft) {
        return {area.left(), clampY(center.y() - size.height() / 2)};
    }
    if (taskbarOnRight) {
        return {clampX(area.right() - size.width() + 1), clampY(center.y() - size.height() / 2)};
    }
    if (taskbarOnTop) {
        return {clampX(center.x() - size.width() / 2), area.top()};
    }
    return {clampX(center.x() - size.width() / 2), clampY(area.bottom() - size.height() + 1)};
}

void TrayController::showWindow()
{
    if (!m_window) {
        return;
    }
    const QRect trayRect = m_tray.geometry();
    QScreen *screen = trayRect.isEmpty() ? QGuiApplication::screenAt(QCursor::pos())
                                         : QGuiApplication::screenAt(trayRect.center());
    if (!screen) {
        screen = QGuiApplication::primaryScreen();
    }
    m_window->setPosition(
        placeNear(trayRect, screen->geometry(), screen->availableGeometry(), m_window->size()));
    m_sinceShown.start();
    m_window->show();
    m_window->raise();
    m_window->requestActivate();
}

void TrayController::hideWindow()
{
    if (!m_window) {
        return;
    }
    // Without a tray icon nobody could bring the window back, so hiding means quitting.
    if (!m_tray.isVisible()) {
        requestExit();
        return;
    }
    m_window->hide();
}

void TrayController::requestExit()
{
    emit exitRequested();
}

void TrayController::onActivated(QSystemTrayIcon::ActivationReason reason)
{
    if (reason != QSystemTrayIcon::Trigger) {
        return;
    }
    if (m_window && m_window->isVisible() && m_sinceShown.hasExpired(kIgnoreFocusLossMs)) {
        hideWindow();
        return;
    }
    showWindow();
}

void TrayController::onFocusWindowChanged()
{
    if (m_autoHide && m_window && m_window->isVisible() && !QGuiApplication::focusWindow()) {
        m_focusCheck.start();
    }
}

void TrayController::hideIfFocusLost()
{
    if (!m_window || !m_window->isVisible() || m_dialogOpen || QGuiApplication::focusWindow()) {
        return;
    }
    if (!m_sinceShown.hasExpired(kIgnoreFocusLossMs)) {
        return;
    }
    hideWindow();
}
