#include <QDateTime>
#include <QTemporaryDir>
#include <QFile>
#include <QTest>

#include "core/Validation.h"

using namespace timertool;

class ValidationTest final : public QObject
{
    Q_OBJECT

private slots:
    void timerDurationLimits();
    void nameLengthLimit();
    void alarmRules();
    void commandRules();
    void environmentExpansion();
};

void ValidationTest::timerDurationLimits()
{
    Timer timer;
    QVERIFY(!validateTimer(timer).isEmpty()); // 00:00:00
    timer.durationSeconds = 1;
    QVERIFY(validateTimer(timer).isEmpty());
    timer.durationSeconds = kMaxTimerSeconds;
    QVERIFY(validateTimer(timer).isEmpty());
    timer.durationSeconds = kMaxTimerSeconds + 1;
    QVERIFY(!validateTimer(timer).isEmpty());
}

void ValidationTest::nameLengthLimit()
{
    Timer timer;
    timer.durationSeconds = 5;
    timer.name = QString(80, 'a');
    QVERIFY(validateTimer(timer).isEmpty());
    timer.name = QString(81, 'a');
    QVERIFY(!validateTimer(timer).isEmpty());
}

void ValidationTest::alarmRules()
{
    const EpochMillis now = QDateTime(QDate(2026, 5, 1), QTime(6, 0)).toMSecsSinceEpoch();
    Alarm alarm;
    alarm.hour = 7;
    QVERIFY(validateAlarm(alarm, now).isEmpty());
    alarm.hour = 25;
    QVERIFY(!validateAlarm(alarm, now).isEmpty());
    alarm.hour = 7;
    alarm.mode = AlarmMode::SpecificDate;
    alarm.year = 2026;
    alarm.month = 2;
    alarm.day = 30;
    QVERIFY(!validateAlarm(alarm, now).isEmpty());
    alarm.month = 5;
    alarm.day = 1; // today, but 07:00 is still ahead
    QVERIFY(validateAlarm(alarm, now).isEmpty());
    alarm.day = 1;
    alarm.hour = 5; // already past
    QVERIFY(!validateAlarm(alarm, now).isEmpty());
    alarm.mode = AlarmMode::SelectedWeekdays;
    QVERIFY(!validateAlarm(alarm, now).isEmpty());
    alarm.weekdayMask = 2;
    QVERIFY(validateAlarm(alarm, now).isEmpty());
}

void ValidationTest::commandRules()
{
    CommandConfig command;
    QVERIFY(validateCommand(command).isEmpty()); // disabled
    command.isEnabled = true;
    command.target = "missing.exe";
    QVERIFY(!validateCommand(command).isEmpty());

    QTemporaryDir dir;
    QFile file(dir.filePath("run.cmd"));
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.close();
    QFile text(dir.filePath("note.txt"));
    QVERIFY(text.open(QIODevice::WriteOnly));
    text.close();

    command.target = dir.filePath("run.cmd");
    QVERIFY(validateCommand(command).isEmpty());
    command.target = dir.filePath("note.txt");
    QVERIFY(!validateCommand(command).isEmpty());
    command.target = dir.filePath("run.cmd");
    command.workingDirectory = dir.filePath("nope");
    QVERIFY(!validateCommand(command).isEmpty());
    command.workingDirectory = dir.path();
    QVERIFY(validateCommand(command).isEmpty());
}

void ValidationTest::environmentExpansion()
{
    qputenv("TIMERTOOL_TEST_VAR", "value");
    QCOMPARE(expandEnvironment("a\\%TIMERTOOL_TEST_VAR%\\b"), QStringLiteral("a\\value\\b"));
    QCOMPARE(expandEnvironment("%TIMERTOOL_UNKNOWN_VAR%"), QStringLiteral("%TIMERTOOL_UNKNOWN_VAR%"));
    QCOMPARE(expandEnvironment("plain"), QStringLiteral("plain"));
}

QTEST_APPLESS_MAIN(ValidationTest)
#include "tst_validation.moc"
