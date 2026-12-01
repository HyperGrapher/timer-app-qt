#include "app/TimerModel.h"

#include <QFileInfo>

#include <algorithm>

#include "app/CommandDraft.h"
#include "core/Recurrence.h"
#include "core/Scheduler.h"
#include "core/Validation.h"

using namespace timertool;

namespace {

int rank(TimerState state)
{
    return state == TimerState::Running ? 0 : state == TimerState::Paused ? 1 : 2;
}

} // namespace

TimerModel::TimerModel(Scheduler &scheduler, QObject *parent)
    : QAbstractListModel(parent)
    , m_scheduler(scheduler)
{
    m_tick.setInterval(250);
    connect(&m_tick, &QTimer::timeout, this, &TimerModel::refreshCountdowns);
    connect(&m_scheduler, &Scheduler::timersChanged, this, &TimerModel::rebuild);
    rebuild();
}

int TimerModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : static_cast<int>(m_ids.size());
}

QHash<int, QByteArray> TimerModel::roleNames() const
{
    return {{IdRole, "timerId"},
            {NameRole, "name"},
            {StateRole, "timerState"},
            {RemainingTextRole, "remainingText"},
            {DurationTextRole, "durationText"},
            {ProgressRole, "progress"},
            {HasSoundRole, "hasSound"},
            {HasCommandRole, "hasCommand"},
            {WarningRole, "warning"}};
}

QVariant TimerModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= m_ids.size()) {
        return {};
    }
    const Timer *timer = m_scheduler.findTimer(m_ids[index.row()]);
    if (!timer) {
        return {};
    }
    switch (role) {
    case IdRole:
        return timer->id;
    case NameRole:
        return timer->name;
    case StateRole:
        return static_cast<int>(timer->state);
    case RemainingTextRole:
        return formatDuration(m_scheduler.remainingSeconds(*timer));
    case DurationTextRole:
        return formatDuration(timer->durationSeconds);
    case ProgressRole:
        return timer->durationSeconds > 0
                   ? static_cast<double>(m_scheduler.remainingSeconds(*timer)) / static_cast<double>(timer->durationSeconds)
                   : 0.0;
    case HasSoundRole:
        return !timer->soundPath.isEmpty();
    case HasCommandRole:
        return timer->command.isEnabled;
    case WarningRole: {
        QStringList warnings;
        if (!timer->soundPath.isEmpty() && !QFileInfo::exists(timer->soundPath)) {
            warnings << QStringLiteral("Sound file is missing; this timer will be silent.");
        }
        if (!timer->commandError.isEmpty()) {
            warnings << timer->commandError;
        }
        return warnings.join(QLatin1Char(' '));
    }
    default:
        return {};
    }
}

int TimerModel::runningCount() const
{
    return m_scheduler.runningTimerCount();
}

void TimerModel::setTicking(bool ticking)
{
    if (ticking == m_tick.isActive()) {
        return;
    }
    if (ticking) {
        refreshCountdowns();
        m_tick.start();
    } else {
        m_tick.stop();
    }
    emit tickingChanged();
}

void TimerModel::setDefaultSound(const QString &path)
{
    if (m_defaultSound == path) {
        return;
    }
    m_defaultSound = path;
    emit defaultSoundChanged();
}

void TimerModel::rebuild()
{
    beginResetModel();
    QVector<const Timer *> sorted;
    for (const Timer &timer : m_scheduler.timers()) {
        sorted.append(&timer);
    }
    std::stable_sort(sorted.begin(), sorted.end(), [this](const Timer *a, const Timer *b) {
        if (rank(a->state) != rank(b->state)) {
            return rank(a->state) < rank(b->state);
        }
        if (a->state == TimerState::Running) {
            const qint64 left = m_scheduler.remainingSeconds(*a);
            const qint64 right = m_scheduler.remainingSeconds(*b);
            if (left != right) {
                return left < right;
            }
        }
        return a->creationOrder < b->creationOrder;
    });
    m_ids.clear();
    m_shownSeconds.clear();
    for (const Timer *timer : std::as_const(sorted)) {
        m_ids.append(timer->id);
        m_shownSeconds.append(m_scheduler.remainingSeconds(*timer));
    }
    endResetModel();
    emit changed();
}

void TimerModel::refreshCountdowns()
{
    for (int row = 0; row < m_ids.size(); ++row) {
        const Timer *timer = m_scheduler.findTimer(m_ids[row]);
        if (!timer || timer->state != TimerState::Running) {
            continue;
        }
        const qint64 seconds = m_scheduler.remainingSeconds(*timer);
        if (seconds != m_shownSeconds[row]) {
            m_shownSeconds[row] = seconds;
            emit dataChanged(index(row), index(row), {RemainingTextRole, ProgressRole});
        }
    }
}

QVariantMap TimerModel::newDraft() const
{
    QVariantMap map{{"id", 0},
                    {"name", QString()},
                    {"hours", 0},
                    {"minutes", 5},
                    {"seconds", 0},
                    {"soundPath", m_defaultSound}};
    CommandDraft::toMap({}, map);
    return map;
}

QVariantMap TimerModel::draft(qint64 id) const
{
    const Timer *timer = m_scheduler.findTimer(id);
    if (!timer) {
        return newDraft();
    }
    QVariantMap map{{"id", timer->id},
                    {"name", timer->name},
                    {"hours", timer->durationSeconds / 3600},
                    {"minutes", (timer->durationSeconds % 3600) / 60},
                    {"seconds", timer->durationSeconds % 60},
                    {"soundPath", timer->soundPath}};
    CommandDraft::toMap(timer->command, map);
    return map;
}

Timer TimerModel::timerFromDraft(const QVariantMap &draft) const
{
    Timer timer;
    timer.id = draft.value("id").toLongLong();
    timer.name = draft.value("name").toString().trimmed();
    timer.durationSeconds = draft.value("hours").toLongLong() * 3600 + draft.value("minutes").toLongLong() * 60
                            + draft.value("seconds").toLongLong();
    timer.soundPath = draft.value("soundPath").toString();
    timer.command = CommandDraft::fromMap(draft);
    return timer;
}

QString TimerModel::validate(const QVariantMap &draft) const
{
    return validateTimer(timerFromDraft(draft));
}

bool TimerModel::durationChanges(const QVariantMap &draft) const
{
    const Timer timer = timerFromDraft(draft);
    const Timer *existing = m_scheduler.findTimer(timer.id);
    return existing && existing->durationSeconds != timer.durationSeconds;
}

bool TimerModel::commandNeedsAcknowledgment(const QVariantMap &draft) const
{
    const Timer timer = timerFromDraft(draft);
    const Timer *existing = m_scheduler.findTimer(timer.id);
    return CommandDraft::needsAcknowledgment(timer.command, existing ? &existing->command : nullptr);
}

QString TimerModel::save(const QVariantMap &draft)
{
    const Timer timer = timerFromDraft(draft);
    if (const QString error = validateTimer(timer); !error.isEmpty()) {
        return error;
    }
    return m_scheduler.saveTimer(timer) != 0 ? QString() : QStringLiteral("The timer no longer exists.");
}

void TimerModel::pauseOrResume(qint64 id)
{
    m_scheduler.pauseOrResumeTimer(id);
}

void TimerModel::restart(qint64 id)
{
    m_scheduler.restartTimer(id);
}

void TimerModel::remove(qint64 id)
{
    m_scheduler.removeTimer(id);
}

bool TimerModel::isRunning(qint64 id) const
{
    const Timer *timer = m_scheduler.findTimer(id);
    return timer && timer->state == TimerState::Running;
}
