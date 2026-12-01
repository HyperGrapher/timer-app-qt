#pragma once

#include <functional>

#include <QHash>
#include <QObject>
#include <QTimer>
#include <QVector>

#include "core/Domain.h"

namespace timertool {

class Store;

// Time sources, injectable so tests can move time without sleeping.
struct Clock
{
    std::function<EpochMillis()> wall; // wall clock, ms since epoch (can jump)
    std::function<qint64()> mono;      // monotonic ms (never jumps)

    [[nodiscard]] static Clock system();
};

enum class RecoveryReason
{
    Startup,    // process started: pending completions are restored, late items fire
    Resume,     // system woke from sleep: late items fire (missed completions)
    ClockChange // user changed the clock or time zone: re-plan, never fire retroactively
};

// Owns all timers, alarms and pending completions, persists every change, and wakes up
// exactly when the next one is due (one single-shot QTimer, capped so a clock change is
// noticed within seconds even without a system event).
//
// Running timers are measured on the monotonic clock so a clock change cannot move them;
// the wall-clock deadline is stored only to recover across a restart or sleep.
class Scheduler : public QObject
{
    Q_OBJECT

public:
    Scheduler(Store &store, Clock clock, QObject *parent = nullptr);

    // Loads stored data, restores pending completions and fires anything overdue.
    void start();
    void recover(RecoveryReason reason);
    // Fires everything due now. Called by the wake-up timer; tests call it directly.
    void processDue();

    [[nodiscard]] const QVector<Timer> &timers() const { return m_timers; }
    [[nodiscard]] const QVector<Alarm> &alarms() const { return m_alarms; }
    [[nodiscard]] const QVector<Completion> &completions() const { return m_completions; }
    [[nodiscard]] const Timer *findTimer(qint64 id) const;
    [[nodiscard]] const Alarm *findAlarm(qint64 id) const;

    [[nodiscard]] EpochMillis now() const { return m_clock.wall(); }
    [[nodiscard]] qint64 remainingSeconds(const Timer &timer) const;
    // Seconds until an enabled alarm fires, or -1.
    [[nodiscard]] qint64 secondsUntil(const Alarm &alarm) const;
    [[nodiscard]] bool hasActiveItems() const;
    [[nodiscard]] int runningTimerCount() const;
    [[nodiscard]] int enabledAlarmCount() const;
    [[nodiscard]] QString nextEventText() const;

    // Timers. A draft with id == 0 creates a running timer. For an existing id only the
    // metadata changes unless the duration differs, which restarts the timer.
    qint64 saveTimer(const Timer &draft);
    void pauseOrResumeTimer(qint64 id);
    void restartTimer(qint64 id);
    void removeTimer(qint64 id);

    // Alarms. Return false when the schedule has no future occurrence.
    bool saveAlarm(const Alarm &draft);
    bool setAlarmEnabled(qint64 id, bool enabled);
    void removeAlarm(qint64 id);

    // The front completion is the one being shown. Dismissing moves to the next.
    void dismissFrontCompletion();
    void setCommandResult(ItemType type, qint64 itemId, const QString &error);

    void resetAll();

signals:
    void timersChanged();
    void alarmsChanged();
    void completionsChanged();
    // Emitted once per completion, after it was marked as processed (at-most-once).
    void commandRequested(const timertool::Completion &completion);

private:
    Timer *timerById(qint64 id);
    Alarm *alarmById(qint64 id);
    void startTimerNow(Timer &timer, qint64 seconds);
    void syncMonotonicFromWall();
    void queueCompletion(ItemType type, qint64 itemId, const QString &name, const QString &soundPath,
                         const CommandConfig &command, EpochMillis at);
    void runPendingCommands();
    void removeCompletionsFor(ItemType type, qint64 itemId);
    void rearm();

    Store &m_store;
    Clock m_clock;
    QVector<Timer> m_timers;
    QVector<Alarm> m_alarms;
    QVector<Completion> m_completions;
    QHash<qint64, qint64> m_monoDeadline; // running timer id -> monotonic ms
    QTimer m_wake;
};

} // namespace timertool

Q_DECLARE_METATYPE(timertool::Completion)
