#include "app/CompletionController.h"

#include "app/SoundService.h"
#include "core/Scheduler.h"

using namespace timertool;

CompletionController::CompletionController(Scheduler &scheduler, SoundService &sound, QObject *parent)
    : QObject(parent)
    , m_scheduler(scheduler)
    , m_sound(sound)
{
    connect(&m_scheduler, &Scheduler::completionsChanged, this, &CompletionController::refresh);
    connect(&m_sound, &SoundService::completionPlayingChanged, this, &CompletionController::changed);
    refresh();
}

bool CompletionController::isActive() const
{
    return !m_scheduler.completions().isEmpty();
}

QString CompletionController::typeText() const
{
    if (!isActive()) {
        return {};
    }
    return m_scheduler.completions().first().itemType == ItemType::Timer ? QStringLiteral("TIMER")
                                                                           : QStringLiteral("ALARM");
}

QString CompletionController::itemName() const
{
    return isActive() ? m_scheduler.completions().first().name : QString();
}

int CompletionController::queuedCount() const
{
    return std::max<int>(0, static_cast<int>(m_scheduler.completions().size()) - 1);
}

QString CompletionController::errorText() const
{
    if (!isActive()) {
        return {};
    }
    const Completion &front = m_scheduler.completions().first();
    QString commandError;
    if (front.itemType == ItemType::Timer) {
        if (const Timer *timer = m_scheduler.findTimer(front.itemId)) {
            commandError = timer->commandError;
        }
    } else if (const Alarm *alarm = m_scheduler.findAlarm(front.itemId)) {
        commandError = alarm->commandError;
    }
    QStringList parts;
    if (!m_soundError.isEmpty()) {
        parts << m_soundError;
    }
    if (!commandError.isEmpty()) {
        parts << commandError;
    }
    return parts.join(QLatin1Char(' '));
}

bool CompletionController::isAudioActive() const
{
    return m_sound.isCompletionPlaying();
}

void CompletionController::dismiss()
{
    m_sound.silence();
    m_scheduler.dismissFrontCompletion();
}

void CompletionController::silence()
{
    m_sound.silence();
}

void CompletionController::refresh()
{
    if (!isActive()) {
        m_currentCompletionId = 0;
        m_soundError.clear();
        m_sound.silence();
    } else if (const Completion &front = m_scheduler.completions().first(); front.id != m_currentCompletionId) {
        // A new front item: it plays its own sound.
        m_currentCompletionId = front.id;
        m_soundError = m_sound.playCompletion(front.soundPath);
    }
    emit changed();
}
