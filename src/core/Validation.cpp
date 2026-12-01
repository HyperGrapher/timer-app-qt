#include "core/Validation.h"

#include <QDate>
#include <QDir>
#include <QFileInfo>
#include <QRegularExpression>
#include <QTime>

#include "core/Recurrence.h"

namespace timertool {
namespace {

QString validateName(const QString &name)
{
    if (name.trimmed().size() > kMaxNameLength) {
        return QStringLiteral("The name can have at most %1 characters.").arg(kMaxNameLength);
    }
    return {};
}

} // namespace

QString expandEnvironment(const QString &text)
{
    static const QRegularExpression pattern(QStringLiteral("%([^%]+)%"));
    QString result;
    qsizetype last = 0;
    auto matches = pattern.globalMatch(text);
    while (matches.hasNext()) {
        const auto match = matches.next();
        result += text.mid(last, match.capturedStart() - last);
        const QString name = match.captured(1);
        result += qEnvironmentVariableIsSet(name.toUtf8().constData())
                      ? qEnvironmentVariable(name.toUtf8().constData())
                      : match.captured(0);
        last = match.capturedEnd();
    }
    return result + text.mid(last);
}

bool isSupportedCommandTarget(const QString &path)
{
    const QString suffix = QFileInfo(path).suffix().toLower();
    return suffix == QLatin1String("exe") || suffix == QLatin1String("bat") || suffix == QLatin1String("cmd")
           || suffix == QLatin1String("ps1");
}

QString validateCommand(const CommandConfig &command)
{
    if (!command.isEnabled) {
        return {};
    }
    const QString target = expandEnvironment(command.target.trimmed());
    if (!isSupportedCommandTarget(target) || !QFileInfo(target).isFile()) {
        return QStringLiteral("Choose an existing .exe, .bat, .cmd or .ps1 file.");
    }
    const QString working = expandEnvironment(command.workingDirectory.trimmed());
    if (!working.isEmpty() && !QFileInfo(working).isDir()) {
        return QStringLiteral("The working directory does not exist.");
    }
    return {};
}

QString validateTimer(const Timer &timer)
{
    if (timer.durationSeconds <= 0) {
        return QStringLiteral("The duration must be at least 1 second.");
    }
    if (timer.durationSeconds > kMaxTimerSeconds) {
        return QStringLiteral("The duration can be at most 99:59:59.");
    }
    if (const QString error = validateName(timer.name); !error.isEmpty()) {
        return error;
    }
    return validateCommand(timer.command);
}

QString validateAlarm(const Alarm &alarm, EpochMillis now)
{
    if (!QTime(alarm.hour, alarm.minute, alarm.second).isValid()) {
        return QStringLiteral("The time is not valid.");
    }
    if (const QString error = validateName(alarm.name); !error.isEmpty()) {
        return error;
    }
    if (alarm.mode == AlarmMode::SpecificDate && !QDate(alarm.year, alarm.month, alarm.day).isValid()) {
        return QStringLiteral("The date is not valid.");
    }
    if (alarm.mode == AlarmMode::SelectedWeekdays && alarm.weekdayMask == 0) {
        return QStringLiteral("Select at least one weekday.");
    }
    Alarm probe = alarm;
    probe.isEnabled = true;
    if (!calculateNextOccurrence(probe, now)) {
        return QStringLiteral("This date and time is already in the past.");
    }
    return validateCommand(alarm.command);
}

} // namespace timertool
