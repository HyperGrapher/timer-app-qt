#include "app/AlarmModel.h"

#include <QDateTime>
#include <QFileInfo>

#include <algorithm>

#include "app/CommandDraft.h"
#include "core/Recurrence.h"
#include "core/Scheduler.h"
#include "core/Validation.h"

using namespace timertool;

AlarmModel::AlarmModel(Scheduler &scheduler, QObject *parent)
    : QAbstractListModel(parent)
    , m_scheduler(scheduler)
{
    m_tick.setInterval(1000);
    connect(&m_tick, &QTimer::timeout, this, &AlarmModel::refreshRelativeTimes);
    connect(&m_scheduler, &Scheduler::alarmsChanged, this, &AlarmModel::rebuild);
    rebuild();
}

int AlarmModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : static_cast<int>(m_ids.size());
}

QHash<int, QByteArray> AlarmModel::roleNames() const
{
    return {{IdRole, "alarmId"},
            {NameRole, "name"},
            {EnabledRole, "alarmEnabled"},
            {NextTextRole, "nextText"},
            {RelativeTextRole, "relativeText"},
            {SummaryRole, "summary"},
            {TimeTextRole, "timeText"},
            {HasSoundRole, "hasSound"},
            {HasCommandRole, "hasCommand"},
            {WarningRole, "warning"}};
}

QString AlarmModel::relativeText(qint64 seconds) const
{
    if (seconds < 0) {
        return {};
    }
    const qint64 days = seconds / 86400;
    const qint64 hours = (seconds % 86400) / 3600;
    const qint64 minutes = (seconds % 3600) / 60;
    if (days > 0) {
        return QStringLiteral("in %1d %2h").arg(days).arg(hours);
    }
    if (hours > 0) {
        return QStringLiteral("in %1h %2m").arg(hours).arg(minutes);
    }
    if (minutes > 0) {
        return QStringLiteral("in %1m").arg(minutes + (seconds % 60 > 0 ? 1 : 0));
    }
    return QStringLiteral("in %1s").arg(seconds);
}

QVariant AlarmModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= m_ids.size()) {
        return {};
    }
    const Alarm *alarm = m_scheduler.findAlarm(m_ids[index.row()]);
    if (!alarm) {
        return {};
    }
    switch (role) {
    case IdRole:
        return alarm->id;
    case NameRole:
        return alarm->name;
    case EnabledRole:
        return alarm->isEnabled;
    case NextTextRole:
        return alarm->isEnabled && alarm->nextOccurrence > 0
                   ? QDateTime::fromMSecsSinceEpoch(alarm->nextOccurrence).toString(QStringLiteral("ddd d MMM, HH:mm:ss"))
                   : QStringLiteral("Disabled");
    case RelativeTextRole:
        return relativeText(m_scheduler.secondsUntil(*alarm));
    case SummaryRole:
        return alarmRecurrenceSummary(*alarm);
    case TimeTextRole:
        return QStringLiteral("%1:%2")
            .arg(alarm->hour, 2, 10, QLatin1Char('0'))
            .arg(alarm->minute, 2, 10, QLatin1Char('0'));
    case HasSoundRole:
        return !alarm->soundPath.isEmpty();
    case HasCommandRole:
        return alarm->command.isEnabled;
    case WarningRole: {
        QStringList warnings;
        if (!alarm->soundPath.isEmpty() && !QFileInfo::exists(alarm->soundPath)) {
            warnings << QStringLiteral("Sound file is missing; this alarm will be silent.");
        }
        if (!alarm->commandError.isEmpty()) {
            warnings << alarm->commandError;
        }
        return warnings.join(QLatin1Char(' '));
    }
    default:
        return {};
    }
}

int AlarmModel::enabledCount() const
{
    return m_scheduler.enabledAlarmCount();
}

void AlarmModel::setTicking(bool ticking)
{
    if (ticking == m_tick.isActive()) {
        return;
    }
    if (ticking) {
        refreshRelativeTimes();
        m_tick.start();
    } else {
        m_tick.stop();
    }
    emit tickingChanged();
}

void AlarmModel::setDefaultSound(const QString &path)
{
    if (m_defaultSound == path) {
        return;
    }
    m_defaultSound = path;
    emit defaultSoundChanged();
}

void AlarmModel::rebuild()
{
    beginResetModel();
    QVector<const Alarm *> sorted;
    for (const Alarm &alarm : m_scheduler.alarms()) {
        sorted.append(&alarm);
    }
    std::stable_sort(sorted.begin(), sorted.end(), [](const Alarm *a, const Alarm *b) {
        if (a->isEnabled != b->isEnabled) {
            return a->isEnabled;
        }
        if (a->isEnabled && a->nextOccurrence != b->nextOccurrence) {
            return a->nextOccurrence < b->nextOccurrence;
        }
        return a->creationOrder < b->creationOrder;
    });
    m_ids.clear();
    m_shownRelative.clear();
    for (const Alarm *alarm : std::as_const(sorted)) {
        m_ids.append(alarm->id);
        m_shownRelative.append(relativeText(m_scheduler.secondsUntil(*alarm)));
    }
    endResetModel();
    emit changed();
}

void AlarmModel::refreshRelativeTimes()
{
    for (int row = 0; row < m_ids.size(); ++row) {
        const Alarm *alarm = m_scheduler.findAlarm(m_ids[row]);
        if (!alarm || !alarm->isEnabled) {
            continue;
        }
        const QString text = relativeText(m_scheduler.secondsUntil(*alarm));
        if (text != m_shownRelative[row]) {
            m_shownRelative[row] = text;
            emit dataChanged(index(row), index(row), {RelativeTextRole});
        }
    }
}

QVariantMap AlarmModel::newDraft() const
{
    const QDateTime now = QDateTime::fromMSecsSinceEpoch(m_scheduler.now()).addSecs(60);
    QVariantMap map{{"id", 0},
                    {"name", QString()},
                    {"hour", now.time().hour()},
                    {"minute", now.time().minute()},
                    {"second", 0},
                    {"mode", static_cast<int>(AlarmMode::NextOccurrence)},
                    {"year", now.date().year()},
                    {"month", now.date().month()},
                    {"day", now.date().day()},
                    {"weekdayMask", 0},
                    {"soundPath", m_defaultSound}};
    CommandDraft::toMap({}, map);
    return map;
}

QVariantMap AlarmModel::draft(qint64 id) const
{
    const Alarm *alarm = m_scheduler.findAlarm(id);
    if (!alarm) {
        return newDraft();
    }
    QVariantMap map = newDraft();
    map["id"] = alarm->id;
    map["name"] = alarm->name;
    map["hour"] = alarm->hour;
    map["minute"] = alarm->minute;
    map["second"] = alarm->second;
    map["mode"] = static_cast<int>(alarm->mode);
    if (alarm->year > 0) {
        map["year"] = alarm->year;
        map["month"] = alarm->month;
        map["day"] = alarm->day;
    }
    map["weekdayMask"] = alarm->weekdayMask;
    map["soundPath"] = alarm->soundPath;
    CommandDraft::toMap(alarm->command, map);
    return map;
}

static Alarm alarmFromDraft(const QVariantMap &draft)
{
    Alarm alarm;
    alarm.id = draft.value("id").toLongLong();
    alarm.name = draft.value("name").toString().trimmed();
    alarm.hour = draft.value("hour").toInt();
    alarm.minute = draft.value("minute").toInt();
    alarm.second = draft.value("second").toInt();
    alarm.mode = static_cast<AlarmMode>(draft.value("mode").toInt());
    alarm.year = draft.value("year").toInt();
    alarm.month = draft.value("month").toInt();
    alarm.day = draft.value("day").toInt();
    alarm.weekdayMask = draft.value("weekdayMask").toUInt();
    alarm.soundPath = draft.value("soundPath").toString();
    alarm.command = CommandDraft::fromMap(draft);
    return alarm;
}

QString AlarmModel::validate(const QVariantMap &draft) const
{
    return validateAlarm(alarmFromDraft(draft), m_scheduler.now());
}

bool AlarmModel::commandNeedsAcknowledgment(const QVariantMap &draft) const
{
    const Alarm alarm = alarmFromDraft(draft);
    const Alarm *existing = m_scheduler.findAlarm(alarm.id);
    return CommandDraft::needsAcknowledgment(alarm.command, existing ? &existing->command : nullptr);
}

QString AlarmModel::save(const QVariantMap &draft)
{
    const Alarm alarm = alarmFromDraft(draft);
    if (const QString error = validateAlarm(alarm, m_scheduler.now()); !error.isEmpty()) {
        return error;
    }
    return m_scheduler.saveAlarm(alarm) ? QString() : QStringLiteral("This alarm has no future occurrence.");
}

QString AlarmModel::setEnabled(qint64 id, bool enabled)
{
    return m_scheduler.setAlarmEnabled(id, enabled) ? QString()
                                                    : QStringLiteral("This alarm has no future occurrence.");
}

void AlarmModel::remove(qint64 id)
{
    m_scheduler.removeAlarm(id);
}

bool AlarmModel::isEnabled(qint64 id) const
{
    const Alarm *alarm = m_scheduler.findAlarm(id);
    return alarm && alarm->isEnabled;
}
