#pragma once

#include <QObject>
#include <QPoint>
#include <QPointer>
#include <QQuickWindow>
#include <QSize>
#include <QSystemTrayIcon>
#include <QtQml/qqmlregistration.h>

class QAction;
class QMenu;
class QRect;

// Owns the tray icon and decides when the main window is shown and hidden. The window opens
// centered on the screen and only hides when asked to (X button, Esc, tray menu); the process keeps running until exitRequested is handled.
class TrayController : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("TrayController is created by the application.")
    Q_PROPERTY(QString nextEventText READ nextEventText WRITE setNextEventText NOTIFY
                   nextEventTextChanged)
    Q_PROPERTY(bool silenceAvailable READ isSilenceAvailable WRITE setSilenceAvailable NOTIFY
                   silenceAvailableChanged)

public:
    explicit TrayController(QObject *parent = nullptr);

    void setWindow(QQuickWindow *window);

    [[nodiscard]] bool isTrayAvailable() const { return m_tray.isVisible(); }
    [[nodiscard]] QString nextEventText() const { return m_nextEventText; }
    void setNextEventText(const QString &text);
    [[nodiscard]] bool isSilenceAvailable() const { return m_silenceAvailable; }
    void setSilenceAvailable(bool available);

    // Top-left position that centers a window of this size in the usable screen area.
    [[nodiscard]] static QPoint centeredIn(const QRect &screenAvailable, const QSize &size);

    Q_INVOKABLE void showWindow();
    Q_INVOKABLE void hideWindow();
    // Re-centers the window on its screen.
    Q_INVOKABLE void centerWindow();
    Q_INVOKABLE void requestExit();
    // Called by the confirmation sheet.
    Q_INVOKABLE void confirmQuit() { emit quitConfirmed(); }

signals:
    // The user asked to quit (tray menu or Settings). The application decides whether to ask.
    void exitRequested();
    // Active timers or alarms exist: the window should ask before quitting.
    void exitConfirmationRequested();
    void quitConfirmed();
    void silenceRequested();
    void nextEventTextChanged();
    void silenceAvailableChanged();

private:
    void onActivated(QSystemTrayIcon::ActivationReason reason);

    QSystemTrayIcon m_tray;
    QMenu *m_menu = nullptr;
    QAction *m_summaryAction = nullptr;
    QAction *m_silenceAction = nullptr;
    QPointer<QQuickWindow> m_window;
    QString m_nextEventText = QStringLiteral("No active schedules");
    bool m_silenceAvailable = false;
};
