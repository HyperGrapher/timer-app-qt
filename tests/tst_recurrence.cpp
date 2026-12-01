#include <ctime>

#include <QDateTime>
#include <QTest>
#include <QTimeZone>

#include "core/Recurrence.h"

using namespace timertool;

namespace {

EpochMillis local(int y, int mo, int d, int h, int mi, int s = 0)
{
    return QDateTime(QDate(y, mo, d), QTime(h, mi, s)).toMSecsSinceEpoch();
}

Alarm alarmAt(int hour, int minute, AlarmMode mode)
{
    Alarm alarm;
    alarm.hour = hour;
    alarm.minute = minute;
    alarm.mode = mode;
    return alarm;
}

// Switching the zone through TZ only works on Unix; Windows uses the system zone, so the
// DST tests are skipped there (they run on Linux in CI).
#ifdef Q_OS_WIN
void useTimeZone(const char *) {}
constexpr bool kCanSwitchTimeZone = false;
#else
void useTimeZone(const char *name)
{
    qputenv("TZ", name);
    tzset();
}
constexpr bool kCanSwitchTimeZone = true;
#endif

} // namespace

class RecurrenceTest final : public QObject
{
    Q_OBJECT

private slots:
    void init() { useTimeZone("UTC"); }
    void cleanupTestCase() { qunsetenv("TZ"); useTimeZone("UTC"); }

    void durationIsFormattedWithoutGoingNegative();
    void stopwatchShowsHundredths();
    void runningTimerRoundsUpAndNeverGoesNegative();
    void pausedAndCompletedTimers();
    void nextOccurrenceIsTodayOrTomorrow();
    void disabledAlarmNeverFires();
    void specificDateMustBeValidAndFuture();
    void weekdaysPickOnlySelectedDays();
    void weekdayWithNoSelectionNeverFires();
    void occurrenceKeyIsLocalWallClock();
    void recurrenceSummary();
    void defaultNames();
    void dstGapFiresAfterTheGap();
    void dstRepeatedHourUsesFirstOccurrence();
};

void RecurrenceTest::durationIsFormattedWithoutGoingNegative()
{
    QCOMPARE(formatDuration(0), QStringLiteral("00:00:00"));
    QCOMPARE(formatDuration(3661), QStringLiteral("01:01:01"));
    QCOMPARE(formatDuration(kMaxTimerSeconds), QStringLiteral("99:59:59"));
    QCOMPARE(formatDuration(-5), QStringLiteral("00:00:00"));
}

void RecurrenceTest::stopwatchShowsHundredths()
{
    QCOMPARE(formatStopwatch(0), QStringLiteral("00:00:00.00"));
    QCOMPARE(formatStopwatch(3723456), QStringLiteral("01:02:03.45"));
}

void RecurrenceTest::runningTimerRoundsUpAndNeverGoesNegative()
{
    Timer timer;
    timer.state = TimerState::Running;
    timer.deadline = 10'000;
    QCOMPARE(timerRemainingSeconds(timer, 9'001), 1);
    QCOMPARE(timerRemainingSeconds(timer, 9'999), 1);
    QCOMPARE(timerRemainingSeconds(timer, 10'000), 0);
    QCOMPARE(timerRemainingSeconds(timer, 20'000), 0);
    QCOMPARE(timerRemainingSeconds(timer, 0), 10);
}

void RecurrenceTest::pausedAndCompletedTimers()
{
    Timer timer;
    timer.state = TimerState::Paused;
    timer.remainingSeconds = 42;
    timer.deadline = 1;
    QCOMPARE(timerRemainingSeconds(timer, 999'999), 42);
    timer.state = TimerState::Completed;
    QCOMPARE(timerRemainingSeconds(timer, 0), 0);
}

void RecurrenceTest::nextOccurrenceIsTodayOrTomorrow()
{
    const Alarm alarm = alarmAt(12, 0, AlarmMode::NextOccurrence);
    QCOMPARE(*calculateNextOccurrence(alarm, local(2026, 5, 1, 9, 0)), local(2026, 5, 1, 12, 0));
    QCOMPARE(*calculateNextOccurrence(alarm, local(2026, 5, 1, 12, 0)), local(2026, 5, 2, 12, 0));
    QCOMPARE(*calculateNextOccurrence(alarm, local(2026, 5, 1, 15, 0)), local(2026, 5, 2, 12, 0));
}

void RecurrenceTest::disabledAlarmNeverFires()
{
    Alarm alarm = alarmAt(12, 0, AlarmMode::NextOccurrence);
    alarm.isEnabled = false;
    QVERIFY(!calculateNextOccurrence(alarm, local(2026, 5, 1, 9, 0)).has_value());
}

void RecurrenceTest::specificDateMustBeValidAndFuture()
{
    Alarm alarm = alarmAt(8, 30, AlarmMode::SpecificDate);
    alarm.year = 2026;
    alarm.month = 6;
    alarm.day = 15;
    QCOMPARE(*calculateNextOccurrence(alarm, local(2026, 5, 1, 9, 0)), local(2026, 6, 15, 8, 30));
    QVERIFY(!calculateNextOccurrence(alarm, local(2026, 6, 15, 8, 30)).has_value());

    alarm.month = 2;
    alarm.day = 30; // does not exist
    QVERIFY(!calculateNextOccurrence(alarm, local(2026, 1, 1, 0, 0)).has_value());
}

void RecurrenceTest::weekdaysPickOnlySelectedDays()
{
    Alarm alarm = alarmAt(7, 0, AlarmMode::SelectedWeekdays);
    alarm.weekdayMask = (1U << 1) | (1U << 3); // Monday and Wednesday
    // 2026-05-01 is a Friday: next is Monday 2026-05-04.
    QCOMPARE(*calculateNextOccurrence(alarm, local(2026, 5, 1, 9, 0)), local(2026, 5, 4, 7, 0));
    // Monday after the alarm time: Wednesday.
    QCOMPARE(*calculateNextOccurrence(alarm, local(2026, 5, 4, 7, 0)), local(2026, 5, 6, 7, 0));
    // Monday before the alarm time: later that day.
    QCOMPARE(*calculateNextOccurrence(alarm, local(2026, 5, 4, 6, 0)), local(2026, 5, 4, 7, 0));

    alarm.weekdayMask = 1U; // Sunday: 2026-05-03
    QCOMPARE(*calculateNextOccurrence(alarm, local(2026, 5, 1, 9, 0)), local(2026, 5, 3, 7, 0));
}

void RecurrenceTest::weekdayWithNoSelectionNeverFires()
{
    const Alarm alarm = alarmAt(7, 0, AlarmMode::SelectedWeekdays);
    QVERIFY(!calculateNextOccurrence(alarm, local(2026, 5, 1, 9, 0)).has_value());
}

void RecurrenceTest::occurrenceKeyIsLocalWallClock()
{
    QCOMPARE(makeOccurrenceKey(local(2026, 5, 1, 7, 5, 9)), QStringLiteral("2026-05-01T07:05:09"));
}

void RecurrenceTest::recurrenceSummary()
{
    Alarm alarm = alarmAt(7, 0, AlarmMode::NextOccurrence);
    QCOMPARE(alarmRecurrenceSummary(alarm), QStringLiteral("Next occurrence"));
    alarm.mode = AlarmMode::SpecificDate;
    alarm.year = 2026;
    alarm.month = 6;
    alarm.day = 5;
    QCOMPARE(alarmRecurrenceSummary(alarm), QStringLiteral("2026-06-05"));
    alarm.mode = AlarmMode::SelectedWeekdays;
    alarm.weekdayMask = (1U << 6) | (1U << 1);
    QCOMPARE(alarmRecurrenceSummary(alarm), QStringLiteral("Mon, Sat"));
    alarm.weekdayMask = 0;
    QCOMPARE(alarmRecurrenceSummary(alarm), QStringLiteral("No weekdays"));
}

void RecurrenceTest::defaultNames()
{
    QCOMPARE(defaultItemName(ItemType::Timer, 0), QStringLiteral("Timer"));
    QCOMPARE(defaultItemName(ItemType::Timer, 1), QStringLiteral("Timer 2"));
    QCOMPARE(defaultItemName(ItemType::Alarm, 2), QStringLiteral("Alarm 3"));
}

void RecurrenceTest::dstGapFiresAfterTheGap()
{
    if (!kCanSwitchTimeZone || !QTimeZone("America/New_York").isValid()) {
        QSKIP("Cannot switch time zone here");
    }
    useTimeZone("America/New_York");
    // 2026-03-08: clocks jump from 02:00 to 03:00, so 02:30 does not exist.
    const Alarm alarm = alarmAt(2, 30, AlarmMode::NextOccurrence);
    const EpochMillis now = local(2026, 3, 8, 0, 30);
    const EpochMillis next = *calculateNextOccurrence(alarm, now);
    QVERIFY(next > now);
    QVERIFY(next >= local(2026, 3, 8, 3, 0));
    QVERIFY(next < local(2026, 3, 8, 4, 0));
}

void RecurrenceTest::dstRepeatedHourUsesFirstOccurrence()
{
    if (!kCanSwitchTimeZone || !QTimeZone("America/New_York").isValid()) {
        QSKIP("Cannot switch time zone here");
    }
    useTimeZone("America/New_York");
    // 2026-11-01: 01:00-02:00 happens twice. The first one is still daylight time (UTC-4).
    const Alarm alarm = alarmAt(1, 30, AlarmMode::NextOccurrence);
    const EpochMillis now = local(2026, 11, 1, 0, 0);
    const EpochMillis next = *calculateNextOccurrence(alarm, now);
    const EpochMillis firstOccurrence = QDateTime(QDate(2026, 11, 1), QTime(5, 30), Qt::UTC).toMSecsSinceEpoch();
    QCOMPARE(next, firstOccurrence);
}

QTEST_APPLESS_MAIN(RecurrenceTest)
#include "tst_recurrence.moc"
