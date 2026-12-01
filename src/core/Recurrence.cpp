#include "core/Recurrence.h"

#include <QDateTime>
#include <QTime>

#include <algorithm>

namespace timertool {
namespace {

constexpr int kDaysAhead = 7;

EpochMillis atLocalTime(const QDate &date, const Alarm &alarm)
{
    const QTime time(alarm.hour, alarm.minute, alarm.second);
    if (!date.isValid() || !time.isValid()) {
        return 0;
    }
    return QDateTime(date, time).toMSecsSinceEpoch();
}

// Qt numbers Monday = 1 .. Sunday = 7; the weekday mask uses Sunday = 0.
unsigned weekdayBit(const QDate &date)
{
    return 1U << (date.dayOfWeek() % 7);
}

} // namespace

std::optional<EpochMillis> calculateNextOccurrence(const Alarm &alarm, EpochMillis now)
{
    if (!alarm.isEnabled) {
        return std::nullopt;
    }

    if (alarm.mode == AlarmMode::SpecificDate) {
        const EpochMillis candidate = atLocalTime(QDate(alarm.year, alarm.month, alarm.day), alarm);
        if (candidate > now) {
            return candidate;
        }
        return std::nullopt;
    }

    const QDate today = QDateTime::fromMSecsSinceEpoch(now).date();

    if (alarm.mode == AlarmMode::NextOccurrence) {
        const EpochMillis candidate = atLocalTime(today, alarm);
        if (candidate > now) {
            return candidate;
        }
        const EpochMillis tomorrow = atLocalTime(today.addDays(1), alarm);
        return tomorrow > now ? std::optional<EpochMillis>{tomorrow} : std::nullopt;
    }

    for (int dayOffset = 0; dayOffset <= kDaysAhead; ++dayOffset) {
        const QDate date = today.addDays(dayOffset);
        if ((alarm.weekdayMask & weekdayBit(date)) == 0) {
            continue;
        }
        const EpochMillis candidate = atLocalTime(date, alarm);
        if (candidate > now) {
            return candidate;
        }
    }
    return std::nullopt;
}

QString makeOccurrenceKey(EpochMillis epochMillis)
{
    return QDateTime::fromMSecsSinceEpoch(epochMillis).toString(QStringLiteral("yyyy-MM-ddTHH:mm:ss"));
}

QString alarmRecurrenceSummary(const Alarm &alarm)
{
    if (alarm.mode == AlarmMode::NextOccurrence) {
        return QStringLiteral("Next occurrence");
    }
    if (alarm.mode == AlarmMode::SpecificDate) {
        return QStringLiteral("%1-%2-%3")
            .arg(alarm.year, 4, 10, QLatin1Char('0'))
            .arg(alarm.month, 2, 10, QLatin1Char('0'))
            .arg(alarm.day, 2, 10, QLatin1Char('0'));
    }

    static const char *const names[] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
    QStringList selected;
    for (unsigned index = 0; index < 7; ++index) {
        if ((alarm.weekdayMask & (1U << index)) != 0) {
            selected.append(QLatin1String(names[index]));
        }
    }
    return selected.isEmpty() ? QStringLiteral("No weekdays") : selected.join(QStringLiteral(", "));
}

qint64 timerRemainingSeconds(const Timer &timer, EpochMillis now)
{
    if (timer.state == TimerState::Paused) {
        return std::max<qint64>(0, timer.remainingSeconds);
    }
    if (timer.state == TimerState::Completed) {
        return 0;
    }
    const qint64 remainingMillis = timer.deadline - now;
    if (remainingMillis <= 0) {
        return 0;
    }
    return (remainingMillis + 999) / 1000;
}

QString formatDuration(qint64 totalSeconds)
{
    totalSeconds = std::max<qint64>(0, totalSeconds);
    return QStringLiteral("%1:%2:%3")
        .arg(totalSeconds / 3600, 2, 10, QLatin1Char('0'))
        .arg((totalSeconds % 3600) / 60, 2, 10, QLatin1Char('0'))
        .arg(totalSeconds % 60, 2, 10, QLatin1Char('0'));
}

QString formatStopwatch(qint64 elapsedMillis)
{
    elapsedMillis = std::max<qint64>(0, elapsedMillis);
    const qint64 hundredths = (elapsedMillis / 10) % 100;
    return QStringLiteral("%1.%2").arg(formatDuration(elapsedMillis / 1000)).arg(hundredths, 2, 10, QLatin1Char('0'));
}

QString defaultItemName(ItemType type, int existingCount)
{
    const QString base = type == ItemType::Timer ? QStringLiteral("Timer") : QStringLiteral("Alarm");
    return existingCount == 0 ? base : QStringLiteral("%1 %2").arg(base).arg(existingCount + 1);
}

} // namespace timertool
