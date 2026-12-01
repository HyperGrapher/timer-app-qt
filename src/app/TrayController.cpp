#include "app/TrayController.h"

#include <QAction>
#include <QCursor>
#include <QGuiApplication>
#include <QIcon>
#include <QMenu>
#include <QScreen>

#include <algorithm>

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

}

void TrayController::setWindow(QQuickWindow *window)
{
    m_window = window;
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

QPoint TrayController::centeredIn(const QRect &screenAvailable, const QSize &size)
{
    const QPoint topLeft = screenAvailable.center() - QPoint(size.width() / 2, size.height() / 2);
    return {std::max(screenAvailable.left(), topLeft.x()), std::max(screenAvailable.top(), topLeft.y())};
}

void TrayController::centerWindow()
{
    if (!m_window) {
        return;
    }
    QScreen *screen = m_window->screen();
    if (!screen) {
        screen = QGuiApplication::primaryScreen();
    }
    m_window->setPosition(centeredIn(screen->availableGeometry(), m_window->size()));
}

void TrayController::showWindow()
{
    if (!m_window) {
        return;
    }
    // Open on the screen the user is working on (where the cursor is).
    if (!m_window->isVisible()) {
        if (QScreen *screen = QGuiApplication::screenAt(QCursor::pos())) {
            m_window->setScreen(screen);
        }
        centerWindow();
    }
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
    if (reason == QSystemTrayIcon::Trigger) {
        showWindow();
    }
}
