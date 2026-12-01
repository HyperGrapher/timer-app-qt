#include "core/Scheduler.h"

#include <QDateTime>
#include <QElapsedTimer>

#include <algorithm>

#include "core/Recurrence.h"
#include "core/Store.h"

namespace timertool {
namespace {

// Upper bound of one sleep. Keeps display and clock-change drift within seconds.
constexpr qint64 kMaxWakeMs = 30'000;

} // namespace

Clock Clock::system()
{
    static QElapsedTimer monotonic = [] {
        QElapsedTimer timer;
        timer.start();
        return timer;
    }();
    return {[] { return QDateTime::currentMSecsSinceEpoch(); }, [] { return monotonic.elapsed(); }};
}

Scheduler::Scheduler(Store &store, Clock clock, QObject *parent)
    : QObject(parent)
    , m_store(store)
    , m_clock(std::move(clock))
{
    m_wake.setSingleShot(true);
    m_wake.setTimerType(Qt::PreciseTimer);
    connect(&m_wake, &QTimer::timeout, this, &Scheduler::processDue);
}

void Scheduler::start()
{
    m_timers = m_store.loadTimers();
    m_alarms = m_store.loadAlarms();
    m_completions = m_store.loadCompletions();
    recover(RecoveryReason::Startup);
    emit timersChanged();
    emit alarmsChanged();
    emit completionsChanged();
}

const Timer *Scheduler::findTimer(qint64 id) const
{
    for (const Timer &timer : m_timers) {
        if (timer.id == id) {
            return &timer;
        }
    }
    return nullptr;
}

const Alarm *Scheduler::findAlarm(qint64 id) const
{
    for (const Alarm &alarm : m_alarms) {
        if (alarm.id == id) {
            return &alarm;
        }
    }
    return nullptr;
}

Timer *Scheduler::timerById(qint64 id)
{
    return const_cast<Timer *>(std::as_const(*this).findTimer(id));
}

Alarm *Scheduler::alarmById(qint64 id)
{
    return const_cast<Alarm *>(std::as_const(*this).findAlarm(id));
}

qint64 Scheduler::remainingSeconds(const Timer &timer) const
{
    if (timer.state == TimerState::Paused) {
        return std::max<qint64>(0, timer.remainingSeconds);
    }
    if (timer.state == TimerState::Completed) {
        return 0;
    }
    const qint64 remainingMs = m_monoDeadline.value(timer.id) - m_clock.mono();
    return remainingMs <= 0 ? 0 : (remainingMs + 999) / 1000;
}

qint64 Scheduler::secondsUntil(const Alarm &alarm) const
{
    if (!alarm.isEnabled || alarm.nextOccurrence <= 0) {
        return -1;
    }
    return std::max<qint64>(0, (alarm.nextOccurrence - m_clock.wall() + 999) / 1000);
}

bool Scheduler::hasActiveItems() const
{
    return runningTimerCount() > 0 || enabledAlarmCount() > 0;
}

int Scheduler::runningTimerCount() const
{
    return static_cast<int>(std::count_if(m_timers.begin(), m_timers.end(),
                                          [](const Timer &t) { return t.state == TimerState::Running; }));
}

int Scheduler::enabledAlarmCount() const
{
    return static_cast<int>(
        std::count_if(m_alarms.begin(), m_alarms.end(), [](const Alarm &a) { return a.isEnabled; }));
}

QString Scheduler::nextEventText() const
{
    EpochMillis next = 0;
    QString name;
    const EpochMillis wall = m_clock.wall();
    const qint64 mono = m_clock.mono();
    for (const Timer &timer : m_timers) {
        if (timer.state != TimerState::Running) {
            continue;
        }
        const EpochMillis at = wall + std::max<qint64>(0, m_monoDeadline.value(timer.id) - mono);
        if (next == 0 || at < next) {
            next = at;
            name = timer.name;
        }
    }
    for (const Alarm &alarm : m_alarms) {
        if (alarm.isEnabled && alarm.nextOccurrence > 0 && (next == 0 || alarm.nextOccurrence < next)) {
            next = alarm.nextOccurrence;
            name = alarm.name;
        }
    }
    if (next == 0) {
        return QStringLiteral("No active schedules");
    }
    return QStringLiteral("%1 - %2").arg(
        name, QDateTime::fromMSecsSinceEpoch(next).toString(QStringLiteral("yyyy-MM-dd HH:mm:ss")));
}

void Scheduler::startTimerNow(Timer &timer, qint64 seconds)
{
    timer.remainingSeconds = seconds;
    timer.deadline = m_clock.wall() + seconds * 1000;
    timer.state = TimerState::Running;
    timer.commandError.clear();
    m_monoDeadline[timer.id] = m_clock.mono() + seconds * 1000;
}

qint64 Scheduler::saveTimer(const Timer &draft)
{
    if (draft.id == 0) {
        Timer timer = draft;
        if (timer.name.trimmed().isEmpty()) {
            timer.name = defaultItemName(ItemType::Timer, static_cast<int>(m_timers.size()));
        }
        timer.creationOrder = m_store.nextCreationOrder();
        timer.durationSeconds = draft.durationSeconds;
        m_store.saveTimer(timer); // assigns the id, which startTimerNow needs
        startTimerNow(timer, timer.durationSeconds);
        m_store.saveTimer(timer);
        m_timers.append(timer);
        emit timersChanged();
        rearm();
        return timer.id;
    }

    Timer *timer = timerById(draft.id);
    if (!timer) {
        return 0;
    }
    timer->name = draft.name.trimmed().isEmpty() ? QStringLiteral("Timer") : draft.name;
    timer->soundPath = draft.soundPath;
    timer->command = draft.command;
    timer->commandError.clear();
    if (timer->durationSeconds != draft.durationSeconds) {
        timer->durationSeconds = draft.durationSeconds;
        startTimerNow(*timer, draft.durationSeconds);
    }
    m_store.saveTimer(*timer);
    emit timersChanged();
    rearm();
    return timer->id;
}

void Scheduler::pauseOrResumeTimer(qint64 id)
{
    Timer *timer = timerById(id);
    if (!timer) {
        return;
    }
    if (timer->state == TimerState::Running) {
        timer->remainingSeconds = remainingSeconds(*timer);
        timer->state = TimerState::Paused;
        m_monoDeadline.remove(id);
    } else if (timer->state == TimerState::Paused) {
        startTimerNow(*timer, timer->remainingSeconds);
    } else {
        startTimerNow(*timer, timer->durationSeconds);
    }
    m_store.saveTimer(*timer);
    emit timersChanged();
    rearm();
}

void Scheduler::restartTimer(qint64 id)
{
    Timer *timer = timerById(id);
    if (!timer) {
        return;
    }
    startTimerNow(*timer, timer->durationSeconds);
    m_store.saveTimer(*timer);
    emit timersChanged();
    rearm();
}

void Scheduler::removeTimer(qint64 id)
{
    const int index = static_cast<int>(
        std::find_if(m_timers.begin(), m_timers.end(), [id](const Timer &t) { return t.id == id; })
        - m_timers.begin());
    if (index >= m_timers.size()) {
        return;
    }
    removeCompletionsFor(ItemType::Timer, id);
    m_store.deleteTimer(id);
    m_monoDeadline.remove(id);
    m_timers.removeAt(index);
    emit timersChanged();
    rearm();
}

bool Scheduler::saveAlarm(const Alarm &draft)
{
    Alarm alarm = draft;
    const bool isNew = draft.id == 0;
    if (!isNew) {
        const Alarm *existing = findAlarm(draft.id);
        if (!existing) {
            return false;
        }
        alarm.isEnabled = existing->isEnabled; // editing keeps the enabled state
        alarm.creationOrder = existing->creationOrder;
        alarm.lastOccurrenceKey = existing->lastOccurrenceKey;
    } else {
        alarm.isEnabled = true;
        alarm.creationOrder = m_store.nextCreationOrder();
        if (alarm.name.trimmed().isEmpty()) {
            alarm.name = defaultItemName(ItemType::Alarm, static_cast<int>(m_alarms.size()));
        }
    }
    if (alarm.name.trimmed().isEmpty()) {
        alarm.name = QStringLiteral("Alarm");
    }
    alarm.commandError.clear();

    // The schedule must have a future occurrence even when the alarm is disabled.
    Alarm probe = alarm;
    probe.isEnabled = true;
    const auto next = calculateNextOccurrence(probe, m_clock.wall());
    if (!next) {
        return false;
    }
    alarm.nextOccurrence = alarm.isEnabled ? *next : 0;
    m_store.saveAlarm(alarm);
    if (isNew) {
        m_alarms.append(alarm);
    } else {
        *alarmById(alarm.id) = alarm;
    }
    emit alarmsChanged();
    rearm();
    return true;
}

bool Scheduler::setAlarmEnabled(qint64 id, bool enabled)
{
    Alarm *alarm = alarmById(id);
    if (!alarm) {
        return false;
    }
    if (enabled) {
        alarm->isEnabled = true;
        const auto next = calculateNextOccurrence(*alarm, m_clock.wall());
        if (!next) {
            alarm->isEnabled = false;
            return false;
        }
        alarm->nextOccurrence = *next;
    } else {
        alarm->isEnabled = false;
        alarm->nextOccurrence = 0;
    }
    m_store.saveAlarm(*alarm);
    emit alarmsChanged();
    rearm();
    return true;
}

void Scheduler::removeAlarm(qint64 id)
{
    const auto it = std::find_if(m_alarms.begin(), m_alarms.end(), [id](const Alarm &a) { return a.id == id; });
    if (it == m_alarms.end()) {
        return;
    }
    removeCompletionsFor(ItemType::Alarm, id);
    m_store.deleteAlarm(id);
    m_alarms.erase(it);
    emit alarmsChanged();
    rearm();
}

void Scheduler::dismissFrontCompletion()
{
    if (m_completions.isEmpty()) {
        return;
    }
    m_store.deleteCompletion(m_completions.first().id);
    m_completions.removeFirst();
    emit completionsChanged();
}

void Scheduler::setCommandResult(ItemType type, qint64 itemId, const QString &error)
{
    if (type == ItemType::Timer) {
        if (Timer *timer = timerById(itemId)) {
            timer->commandError = error;
            m_store.saveTimer(*timer);
            emit timersChanged();
        }
    } else if (Alarm *alarm = alarmById(itemId)) {
        alarm->commandError = error;
        m_store.saveAlarm(*alarm);
        emit alarmsChanged();
    }
    emit completionsChanged(); // the notification shows the error
}

void Scheduler::resetAll()
{
    m_store.clearSchedulingData();
    m_timers.clear();
    m_alarms.clear();
    m_completions.clear();
    m_monoDeadline.clear();
    emit timersChanged();
    emit alarmsChanged();
    emit completionsChanged();
    rearm();
}

void Scheduler::syncMonotonicFromWall()
{
    const EpochMillis wall = m_clock.wall();
    const qint64 mono = m_clock.mono();
    m_monoDeadline.clear();
    for (const Timer &timer : std::as_const(m_timers)) {
        if (timer.state == TimerState::Running) {
            m_monoDeadline[timer.id] = mono + (timer.deadline - wall);
        }
    }
}

void Scheduler::recover(RecoveryReason reason)
{
    const EpochMillis wall = m_clock.wall();
    const qint64 mono = m_clock.mono();

    if (reason == RecoveryReason::ClockChange) {
        // Timers keep their real remaining time; only their stored wall deadline moves.
        for (Timer &timer : m_timers) {
            if (timer.state == TimerState::Running) {
                timer.deadline = wall + (m_monoDeadline.value(timer.id) - mono);
                m_store.saveTimer(timer);
            }
        }
        for (Alarm &alarm : m_alarms) {
            if (!alarm.isEnabled) {
                continue;
            }
            const auto next = calculateNextOccurrence(alarm, wall);
            alarm.isEnabled = next.has_value();
            alarm.nextOccurrence = next.value_or(0);
            m_store.saveAlarm(alarm);
        }
        emit timersChanged();
        emit alarmsChanged();
        rearm();
        return;
    }

    // Startup and resume: wall-clock time is the only thing that kept running meanwhile.
    syncMonotonicFromWall();
    for (Alarm &alarm : m_alarms) {
        if (alarm.isEnabled && alarm.nextOccurrence <= 0) {
            alarm.nextOccurrence = calculateNextOccurrence(alarm, wall).value_or(0);
            m_store.saveAlarm(alarm);
        }
    }
    if (reason == RecoveryReason::Startup) {
        runPendingCommands();
    }
    processDue();
}

void Scheduler::runPendingCommands()
{
    for (Completion &completion : m_completions) {
        if (completion.isCommandProcessed || !completion.command.isEnabled) {
            continue;
        }
        completion.isCommandProcessed = true; // before launching: at most once
        m_store.saveCompletion(completion);
        emit commandRequested(completion);
    }
}

void Scheduler::queueCompletion(ItemType type, qint64 itemId, const QString &name, const QString &soundPath,
                                const CommandConfig &command, EpochMillis at)
{
    Completion completion;
    completion.itemType = type;
    completion.itemId = itemId;
    completion.name = name;
    completion.soundPath = soundPath;
    completion.command = command;
    completion.createdAt = at;
    m_store.saveCompletion(completion);
    m_completions.append(completion);
    runPendingCommands();
    emit completionsChanged();
}

void Scheduler::processDue()
{
    const EpochMillis wall = m_clock.wall();
    const qint64 mono = m_clock.mono();

    struct Due
    {
        EpochMillis at;
        ItemType type;
        qint64 id;
        QString name;
        QString sound;
        CommandConfig command;
    };
    QVector<Due> due;

    for (Timer &timer : m_timers) {
        if (timer.state != TimerState::Running || m_monoDeadline.value(timer.id) > mono) {
            continue;
        }
        timer.state = TimerState::Completed;
        timer.remainingSeconds = 0;
        m_monoDeadline.remove(timer.id);
        m_store.saveTimer(timer);
        due.append({timer.deadline, ItemType::Timer, timer.id, timer.name, timer.soundPath, timer.command});
    }

    for (Alarm &alarm : m_alarms) {
        if (!alarm.isEnabled || alarm.nextOccurrence <= 0 || alarm.nextOccurrence > wall) {
            continue;
        }
        const QString key = makeOccurrenceKey(alarm.nextOccurrence);
        if (key != alarm.lastOccurrenceKey) {
            alarm.lastOccurrenceKey = key;
            due.append({alarm.nextOccurrence, ItemType::Alarm, alarm.id, alarm.name, alarm.soundPath,
                        alarm.command});
        }
        if (alarm.mode == AlarmMode::SelectedWeekdays) {
            alarm.nextOccurrence = calculateNextOccurrence(alarm, wall).value_or(0);
            alarm.isEnabled = alarm.nextOccurrence > 0;
        } else {
            alarm.isEnabled = false;
            alarm.nextOccurrence = 0;
        }
        m_store.saveAlarm(alarm);
    }

    if (!due.isEmpty()) {
        std::stable_sort(due.begin(), due.end(), [](const Due &a, const Due &b) { return a.at < b.at; });
        for (const Due &item : std::as_const(due)) {
            queueCompletion(item.type, item.id, item.name, item.sound, item.command, wall);
        }
        emit timersChanged();
        emit alarmsChanged();
    }
    rearm();
}

void Scheduler::removeCompletionsFor(ItemType type, qint64 itemId)
{
    bool removed = false;
    for (int i = static_cast<int>(m_completions.size()) - 1; i >= 0; --i) {
        if (m_completions[i].itemType == type && m_completions[i].itemId == itemId) {
            m_store.deleteCompletion(m_completions[i].id);
            m_completions.removeAt(i);
            removed = true;
        }
    }
    if (removed) {
        emit completionsChanged();
    }
}

void Scheduler::rearm()
{
    const EpochMillis wall = m_clock.wall();
    const qint64 mono = m_clock.mono();
    qint64 delay = kMaxWakeMs;
    for (const Timer &timer : std::as_const(m_timers)) {
        if (timer.state == TimerState::Running) {
            delay = std::min(delay, m_monoDeadline.value(timer.id) - mono);
        }
    }
    for (const Alarm &alarm : std::as_const(m_alarms)) {
        if (alarm.isEnabled && alarm.nextOccurrence > 0) {
            delay = std::min(delay, alarm.nextOccurrence - wall);
        }
    }
    m_wake.start(static_cast<int>(std::max<qint64>(1, delay)));
}

} // namespace timertool
