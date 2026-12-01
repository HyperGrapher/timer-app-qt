#include <QFile>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QTemporaryDir>
#include <QTest>

#include "core/Store.h"

using namespace timertool;

class StoreTest final : public QObject
{
    Q_OBJECT

private slots:
    void timersAndAlarmsRoundTrip();
    void creationOrderIncreasesAcrossTypes();
    void completionsKeepCommandProcessedFlag();
    void resetRemovesAllSchedulingData();
    void incompatibleSchemaIsRecreated();
};

void StoreTest::timersAndAlarmsRoundTrip()
{
    QTemporaryDir dir;
    {
        Store store(dir.path());
        QVERIFY(store.isOpen());
        Timer timer;
        timer.name = "Tea";
        timer.durationSeconds = 180;
        timer.remainingSeconds = 100;
        timer.deadline = 123456;
        timer.state = TimerState::Paused;
        timer.command.isEnabled = true;
        timer.command.target = "C:/x.bat";
        timer.creationOrder = store.nextCreationOrder();
        QVERIFY(store.saveTimer(timer));
        QVERIFY(timer.id > 0);

        Alarm alarm;
        alarm.name = "Wake";
        alarm.hour = 7;
        alarm.mode = AlarmMode::SelectedWeekdays;
        alarm.weekdayMask = 0b0101010;
        alarm.nextOccurrence = 999;
        alarm.lastOccurrenceKey = "k";
        alarm.creationOrder = store.nextCreationOrder();
        QVERIFY(store.saveAlarm(alarm));

        timer.name = "Tea 2";
        QVERIFY(store.saveTimer(timer));
    }
    Store reopened(dir.path());
    const auto timers = reopened.loadTimers();
    QCOMPARE(timers.size(), 1);
    QCOMPARE(timers[0].name, QStringLiteral("Tea 2"));
    QCOMPARE(timers[0].state, TimerState::Paused);
    QCOMPARE(timers[0].remainingSeconds, 100);
    QVERIFY(timers[0].command.isEnabled);
    const auto alarms = reopened.loadAlarms();
    QCOMPARE(alarms.size(), 1);
    QCOMPARE(alarms[0].weekdayMask, 0b0101010u);
    QCOMPARE(alarms[0].lastOccurrenceKey, QStringLiteral("k"));
}

void StoreTest::creationOrderIncreasesAcrossTypes()
{
    QTemporaryDir dir;
    Store store(dir.path());
    QCOMPARE(store.nextCreationOrder(), 1);
    Timer timer;
    timer.creationOrder = store.nextCreationOrder();
    QVERIFY(store.saveTimer(timer));
    Alarm alarm;
    alarm.creationOrder = store.nextCreationOrder();
    QVERIFY(store.saveAlarm(alarm));
    QCOMPARE(timer.creationOrder, 1);
    QCOMPARE(alarm.creationOrder, 2);
    QCOMPARE(store.nextCreationOrder(), 3);
}

void StoreTest::completionsKeepCommandProcessedFlag()
{
    QTemporaryDir dir;
    {
        Store store(dir.path());
        Completion completion;
        completion.itemType = ItemType::Alarm;
        completion.itemId = 5;
        completion.name = "A";
        completion.command.isEnabled = true;
        completion.createdAt = 10;
        QVERIFY(store.saveCompletion(completion));
        completion.isCommandProcessed = true;
        QVERIFY(store.saveCompletion(completion));
    }
    Store reopened(dir.path());
    const auto completions = reopened.loadCompletions();
    QCOMPARE(completions.size(), 1);
    QVERIFY(completions[0].isCommandProcessed);
    QCOMPARE(completions[0].itemType, ItemType::Alarm);
    QVERIFY(reopened.deleteCompletion(completions[0].id));
    QVERIFY(reopened.loadCompletions().isEmpty());
}

void StoreTest::resetRemovesAllSchedulingData()
{
    QTemporaryDir dir;
    Store store(dir.path());
    Timer timer;
    Alarm alarm;
    Completion completion;
    QVERIFY(store.saveTimer(timer) && store.saveAlarm(alarm) && store.saveCompletion(completion));
    QVERIFY(store.clearSchedulingData());
    QVERIFY(store.loadTimers().isEmpty());
    QVERIFY(store.loadAlarms().isEmpty());
    QVERIFY(store.loadCompletions().isEmpty());
}

void StoreTest::incompatibleSchemaIsRecreated()
{
    QTemporaryDir dir;
    const QString path = dir.filePath("scheduling.db");
    {
        QSqlDatabase db = QSqlDatabase::addDatabase("QSQLITE", "old");
        db.setDatabaseName(path);
        QVERIFY(db.open());
        QSqlQuery query(db);
        QVERIFY(query.exec("CREATE TABLE timers(id INTEGER PRIMARY KEY, junk TEXT)"));
        QVERIFY(query.exec("PRAGMA user_version=99"));
        db.close();
    }
    QSqlDatabase::removeDatabase("old");

    Store store(dir.path());
    QVERIFY(store.isOpen());
    Timer timer;
    QVERIFY(store.saveTimer(timer)); // would fail with the old "junk" schema
    QCOMPARE(store.loadTimers().size(), 1);
}

QTEST_APPLESS_MAIN(StoreTest)
#include "tst_store.moc"
