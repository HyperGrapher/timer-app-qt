#pragma once

#include <QObject>
#include <QtQml/qqmlregistration.h>

namespace timertool {
class Scheduler;
}
class SoundService;

// Presents the front of the completion queue: what to show in the notification window and
// which sound plays. Dismissing moves on to the next completion, which starts its own sound.
class CompletionController : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("CompletionController is created by the application.")
    Q_PROPERTY(bool active READ isActive NOTIFY changed)
    Q_PROPERTY(QString typeText READ typeText NOTIFY changed)
    Q_PROPERTY(QString itemName READ itemName NOTIFY changed)
    Q_PROPERTY(int queuedCount READ queuedCount NOTIFY changed)
    Q_PROPERTY(QString errorText READ errorText NOTIFY changed)
    Q_PROPERTY(bool audioActive READ isAudioActive NOTIFY changed)

public:
    CompletionController(timertool::Scheduler &scheduler, SoundService &sound, QObject *parent = nullptr);

    [[nodiscard]] bool isActive() const;
    [[nodiscard]] QString typeText() const;
    [[nodiscard]] QString itemName() const;
    [[nodiscard]] int queuedCount() const;
    [[nodiscard]] QString errorText() const;
    [[nodiscard]] bool isAudioActive() const;

    Q_INVOKABLE void dismiss();
    Q_INVOKABLE void silence();

signals:
    void changed();

private:
    void refresh();
    void playFront(qint64 id);

    timertool::Scheduler &m_scheduler;
    SoundService &m_sound;
    qint64 m_currentCompletionId = 0;
    QString m_soundError;
};
