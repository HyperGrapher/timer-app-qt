#include <QDateTime>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

#include "core/Recurrence.h"
#include "core/Scheduler.h"
#include "core/Store.h"

using namespace timertool;

namespace {

struct FakeTime
{
    EpochMillis wall = QDateTime(QDate(2026, 5, 1), QTime(6, 0)).toMSecsSinceEpoch();
    qint64 mono = 1000;

    Clock clock()
    {
        return {[this] { return wall; }, [this] { return mono; }};
    }
    void advance(qint64 ms)
    {
        wall += ms;
        mono += ms;
    }
    // Sleep: wall time passes, the monotonic clock does not.
    void sleep(qint64 ms) { wall += ms; }
    // The user sets the clock: only wall time moves.
    void setClockForward(qint64 ms) { wall += ms; }
};

constexpr qint64 kSecond = 1000;
constexpr qint64 kHour = 3600 * kSecond;

Timer timerOf(qint64 seconds)
{
    Timer timer;
    timer.durationSeconds = seconds;
    return timer;
}

Alarm alarmAt(int hour, AlarmMode mode)
{
    Alarm alarm;
    alarm.hour = hour;
    alarm.mode = mode;
    return alarm;
}

} // namespace

class SchedulerTest final : public QObject
{
    Q_OBJECT

private slots:
    void timerCompletesAtItsDeadline();
    void pausedTimerKeepsRemainingTime();
    void clockChangeDoesNotMoveRunningTimers();
    void timerSurvivesRestartAndCompletesLate();
    void sleepProducesMissedCompletion();
    void durationChangeRestartsMetadataChangeDoesNot();
    void oneShotAlarmFiresOnceThenDisables();
    void weekdayAlarmAdvancesAndFiresOncePerInterval();
    void rollbackCannotFireSameOccurrenceTwice();
    void clockChangeNeverFiresAlarmsRetroactively();
    void missedCompletionsAreChronological();
    void commandRequestedOncePerCompletion();
    void pendingCompletionsSurviveRestart();
    void removingItemRemovesItsCompletions();
    void alarmWithoutFutureOccurrenceIsRejected();
    void resetClearsEverything();
};

void SchedulerTest::timerCompletesAtItsDeadline()
{
    QTemporaryDir dir;
    Store store(dir.path());
    FakeTime time;
    Scheduler scheduler(store, time.clock());
    scheduler.start();
    const qint64 id = scheduler.saveTimer(timerOf(60));

    time.advance(59 * kSecond);
    scheduler.processDue();
    QVERIFY(scheduler.completions().isEmpty());
    QCOMPARE(scheduler.remainingSeconds(*scheduler.findTimer(id)), 1);

    time.advance(1 * kSecond);
    scheduler.processDue();
    QCOMPARE(scheduler.completions().size(), 1);
    QCOMPARE(scheduler.findTimer(id)->state, TimerState::Completed);
    QCOMPARE(scheduler.completions().first().name, QStringLiteral("Timer"));
}

void SchedulerTest::pausedTimerKeepsRemainingTime()
{
    QTemporaryDir dir;
    Store store(dir.path());
    FakeTime time;
    Scheduler scheduler(store, time.clock());
    scheduler.start();
    const qint64 id = scheduler.saveTimer(timerOf(60));
    time.advance(10 * kSecond);
    scheduler.pauseOrResumeTimer(id);
    QCOMPARE(scheduler.findTimer(id)->remainingSeconds, 50);

    time.advance(500 * kSecond);
    scheduler.processDue();
    QVERIFY(scheduler.completions().isEmpty());

    scheduler.pauseOrResumeTimer(id);
    time.advance(49 * kSecond);
    scheduler.processDue();
    QVERIFY(scheduler.completions().isEmpty());
    time.advance(1 * kSecond);
    scheduler.processDue();
    QCOMPARE(scheduler.completions().size(), 1);
}

void SchedulerTest::clockChangeDoesNotMoveRunningTimers()
{
    QTemporaryDir dir;
    Store store(dir.path());
    FakeTime time;
    Scheduler scheduler(store, time.clock());
    scheduler.start();
    const qint64 id = scheduler.saveTimer(timerOf(600));
    time.advance(100 * kSecond);
    time.setClockForward(5 * kHour);
    scheduler.recover(RecoveryReason::ClockChange);
    scheduler.processDue();
    QVERIFY(scheduler.completions().isEmpty());
    QCOMPARE(scheduler.remainingSeconds(*scheduler.findTimer(id)), 500);
    // The stored wall deadline follows the new clock, so a restart still sees 500 s left.
    QCOMPARE(scheduler.findTimer(id)->deadline, time.wall + 500 * kSecond);
}

void SchedulerTest::timerSurvivesRestartAndCompletesLate()
{
    QTemporaryDir dir;
    FakeTime time;
    {
        Store store(dir.path());
        Scheduler scheduler(store, time.clock());
        scheduler.start();
        scheduler.saveTimer(timerOf(100));
    }
    time.advance(40 * kSecond);
    {
        Store store(dir.path());
        Scheduler scheduler(store, time.clock());
        scheduler.start();
        QCOMPARE(scheduler.remainingSeconds(scheduler.timers().first()), 60);
    }
    time.advance(200 * kSecond); // app was closed past the deadline
    Store store(dir.path());
    Scheduler scheduler(store, time.clock());
    scheduler.start();
    QCOMPARE(scheduler.timers().first().state, TimerState::Completed);
    QCOMPARE(scheduler.completions().size(), 1);
}

void SchedulerTest::sleepProducesMissedCompletion()
{
    QTemporaryDir dir;
    Store store(dir.path());
    FakeTime time;
    Scheduler scheduler(store, time.clock());
    scheduler.start();
    scheduler.saveTimer(timerOf(60));
    time.sleep(120 * kSecond);
    scheduler.processDue();
    QVERIFY(scheduler.completions().isEmpty()); // monotonic time did not pass
    scheduler.recover(RecoveryReason::Resume);
    QCOMPARE(scheduler.completions().size(), 1);
}

void SchedulerTest::durationChangeRestartsMetadataChangeDoesNot()
{
    QTemporaryDir dir;
    Store store(dir.path());
    FakeTime time;
    Scheduler scheduler(store, time.clock());
    scheduler.start();
    const qint64 id = scheduler.saveTimer(timerOf(100));
    time.advance(30 * kSecond);

    Timer edited = *scheduler.findTimer(id);
    edited.name = "Pasta";
    scheduler.saveTimer(edited);
    QCOMPARE(scheduler.remainingSeconds(*scheduler.findTimer(id)), 70);
    QCOMPARE(scheduler.findTimer(id)->name, QStringLiteral("Pasta"));

    edited.durationSeconds = 200;
    scheduler.saveTimer(edited);
    QCOMPARE(scheduler.remainingSeconds(*scheduler.findTimer(id)), 200);
}

void SchedulerTest::oneShotAlarmFiresOnceThenDisables()
{
    QTemporaryDir dir;
    Store store(dir.path());
    FakeTime time;
    Scheduler scheduler(store, time.clock());
    scheduler.start();
    QVERIFY(scheduler.saveAlarm(alarmAt(7, AlarmMode::NextOccurrence)));
    time.advance(30 * 60 * kSecond);
    scheduler.processDue();
    QVERIFY(scheduler.completions().isEmpty());
    time.advance(31 * 60 * kSecond);
    scheduler.processDue();
    QCOMPARE(scheduler.completions().size(), 1);
    QVERIFY(!scheduler.alarms().first().isEnabled);
    QCOMPARE(scheduler.alarms().first().nextOccurrence, 0);
}

void SchedulerTest::weekdayAlarmAdvancesAndFiresOncePerInterval()
{
    QTemporaryDir dir;
    Store store(dir.path());
    FakeTime time;
    Scheduler scheduler(store, time.clock());
    scheduler.start();
    Alarm alarm = alarmAt(7, AlarmMode::SelectedWeekdays);
    alarm.weekdayMask = 0x7F;
    QVERIFY(scheduler.saveAlarm(alarm));
    time.sleep(3 * 24 * kHour); // offline for three days
    scheduler.recover(RecoveryReason::Resume);
    QCOMPARE(scheduler.completions().size(), 1);
    QVERIFY(scheduler.alarms().first().isEnabled);
    QVERIFY(scheduler.alarms().first().nextOccurrence > time.wall);
}

void SchedulerTest::rollbackCannotFireSameOccurrenceTwice()
{
    QTemporaryDir dir;
    Store store(dir.path());
    FakeTime time;
    Scheduler scheduler(store, time.clock());
    scheduler.start();
    Alarm alarm = alarmAt(7, AlarmMode::SelectedWeekdays);
    alarm.weekdayMask = 0x7F;
    QVERIFY(scheduler.saveAlarm(alarm));
    time.advance(kHour + kSecond);
    scheduler.processDue();
    QCOMPARE(scheduler.completions().size(), 1);

    time.wall -= 2 * kHour; // clock rolled back before 07:00
    scheduler.recover(RecoveryReason::ClockChange);
    time.advance(2 * kHour);
    scheduler.processDue();
    QCOMPARE(scheduler.completions().size(), 1);
}

void SchedulerTest::clockChangeNeverFiresAlarmsRetroactively()
{
    QTemporaryDir dir;
    Store store(dir.path());
    FakeTime time;
    Scheduler scheduler(store, time.clock());
    scheduler.start();
    QVERIFY(scheduler.saveAlarm(alarmAt(7, AlarmMode::NextOccurrence)));
    time.setClockForward(2 * kHour); // jumps past 07:00
    scheduler.recover(RecoveryReason::ClockChange);
    QVERIFY(scheduler.completions().isEmpty());
    QVERIFY(scheduler.alarms().first().nextOccurrence > time.wall);
}

void SchedulerTest::missedCompletionsAreChronological()
{
    QTemporaryDir dir;
    Store store(dir.path());
    FakeTime time;
    Scheduler scheduler(store, time.clock());
    scheduler.start();
    Timer late = timerOf(300);
    late.name = "late";
    Timer early = timerOf(100);
    early.name = "early";
    scheduler.saveTimer(late);
    scheduler.saveTimer(early);
    time.sleep(1000 * kSecond);
    scheduler.recover(RecoveryReason::Resume);
    QCOMPARE(scheduler.completions().size(), 2);
    QCOMPARE(scheduler.completions()[0].name, QStringLiteral("early"));
    QCOMPARE(scheduler.completions()[1].name, QStringLiteral("late"));
}

void SchedulerTest::commandRequestedOncePerCompletion()
{
    QTemporaryDir dir;
    FakeTime time;
    {
        Store store(dir.path());
        Scheduler scheduler(store, time.clock());
        QSignalSpy spy(&scheduler, &Scheduler::commandRequested);
        scheduler.start();
        Timer timer = timerOf(10);
        timer.command.isEnabled = true;
        timer.command.target = "x.bat";
        scheduler.saveTimer(timer);
        time.advance(10 * kSecond);
        scheduler.processDue();
        QCOMPARE(spy.count(), 1);
        QVERIFY(scheduler.completions().first().isCommandProcessed);
    }
    // After a restart the pending completion is shown again but its command is not re-run.
    Store store(dir.path());
    Scheduler scheduler(store, time.clock());
    QSignalSpy spy(&scheduler, &Scheduler::commandRequested);
    scheduler.start();
    QCOMPARE(scheduler.completions().size(), 1);
    QCOMPARE(spy.count(), 0);
}

void SchedulerTest::pendingCompletionsSurviveRestart()
{
    QTemporaryDir dir;
    FakeTime time;
    {
        Store store(dir.path());
        Scheduler scheduler(store, time.clock());
        scheduler.start();
        scheduler.saveTimer(timerOf(5));
        time.advance(5 * kSecond);
        scheduler.processDue();
        QCOMPARE(scheduler.completions().size(), 1);
    }
    Store store(dir.path());
    Scheduler scheduler(store, time.clock());
    scheduler.start();
    QCOMPARE(scheduler.completions().size(), 1);
    scheduler.dismissFrontCompletion();
    QVERIFY(scheduler.completions().isEmpty());
    QVERIFY(store.loadCompletions().isEmpty());
}

void SchedulerTest::removingItemRemovesItsCompletions()
{
    QTemporaryDir dir;
    Store store(dir.path());
    FakeTime time;
    Scheduler scheduler(store, time.clock());
    scheduler.start();
    const qint64 id = scheduler.saveTimer(timerOf(5));
    time.advance(5 * kSecond);
    scheduler.processDue();
    QCOMPARE(scheduler.completions().size(), 1);
    scheduler.removeTimer(id);
    QVERIFY(scheduler.completions().isEmpty());
    QVERIFY(scheduler.timers().isEmpty());
}

void SchedulerTest::alarmWithoutFutureOccurrenceIsRejected()
{
    QTemporaryDir dir;
    Store store(dir.path());
    FakeTime time;
    Scheduler scheduler(store, time.clock());
    scheduler.start();
    Alarm alarm = alarmAt(7, AlarmMode::SpecificDate);
    alarm.year = 2020;
    alarm.month = 1;
    alarm.day = 1;
    QVERIFY(!scheduler.saveAlarm(alarm));
    QVERIFY(scheduler.alarms().isEmpty());
    Alarm weekdays = alarmAt(7, AlarmMode::SelectedWeekdays);
    QVERIFY(!scheduler.saveAlarm(weekdays)); // no weekday selected
}

void SchedulerTest::resetClearsEverything()
{
    QTemporaryDir dir;
    Store store(dir.path());
    FakeTime time;
    Scheduler scheduler(store, time.clock());
    scheduler.start();
    scheduler.saveTimer(timerOf(5));
    QVERIFY(scheduler.saveAlarm(alarmAt(7, AlarmMode::NextOccurrence)));
    scheduler.resetAll();
    QVERIFY(scheduler.timers().isEmpty() && scheduler.alarms().isEmpty());
    QVERIFY(store.loadTimers().isEmpty() && store.loadAlarms().isEmpty());
}

QTEST_MAIN(SchedulerTest)
#include "tst_scheduler.moc"
