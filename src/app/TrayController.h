#pragma once

#include <QElapsedTimer>
#include <QObject>
#include <QPoint>
#include <QPointer>
#include <QQuickWindow>
#include <QSize>
#include <QSystemTrayIcon>
#include <QTimer>
#include <QtQml/qqmlregistration.h>

class QAction;
class QMenu;
class QRect;

// Owns the tray icon and decides when the main window is shown, hidden and where it goes.
// Closing the window only hides it; the process keeps running until exitRequested is handled.
class TrayController : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("TrayController is created by the application.")
    Q_PROPERTY(bool dialogOpen READ isDialogOpen WRITE setDialogOpen NOTIFY dialogOpenChanged)
    Q_PROPERTY(QString nextEventText READ nextEventText WRITE setNextEventText NOTIFY
                   nextEventTextChanged)
    Q_PROPERTY(bool silenceAvailable READ isSilenceAvailable WRITE setSilenceAvailable NOTIFY
                   silenceAvailableChanged)

public:
    explicit TrayController(QObject *parent = nullptr);

    void setWindow(QQuickWindow *window);
    void setAutoHideOnFocusLoss(bool enabled) { m_autoHide = enabled; }

    [[nodiscard]] bool isTrayAvailable() const { return m_tray.isVisible(); }
    [[nodiscard]] bool isDialogOpen() const { return m_dialogOpen; }
    void setDialogOpen(bool open);
    [[nodiscard]] QString nextEventText() const { return m_nextEventText; }
    void setNextEventText(const QString &text);
    [[nodiscard]] bool isSilenceAvailable() const { return m_silenceAvailable; }
    void setSilenceAvailable(bool available);

    // Where the window of this size should appear: next to the tray icon, inside the
    // usable screen area, or at the bottom-right corner when the icon position is unknown.
    [[nodiscard]] static QPoint placeNear(const QRect &anchor, const QRect &screenFull,
                                          const QRect &screenAvailable, const QSize &size);

    Q_INVOKABLE void showWindow();
    Q_INVOKABLE void hideWindow();
    Q_INVOKABLE void requestExit();

signals:
    void exitRequested();
    void silenceRequested();
    void dialogOpenChanged();
    void nextEventTextChanged();
    void silenceAvailableChanged();

private:
    void onActivated(QSystemTrayIcon::ActivationReason reason);
    void onFocusWindowChanged();
    void hideIfFocusLost();

    QSystemTrayIcon m_tray;
    QMenu *m_menu = nullptr;
    QAction *m_summaryAction = nullptr;
    QAction *m_silenceAction = nullptr;
    QPointer<QQuickWindow> m_window;
    QTimer m_focusCheck;
    QElapsedTimer m_sinceShown;
    QString m_nextEventText = QStringLiteral("No active schedules");
    bool m_silenceAvailable = false;
    bool m_dialogOpen = false;
    bool m_autoHide = true;
};
