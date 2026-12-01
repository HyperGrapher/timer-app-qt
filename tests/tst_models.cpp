#include <QDateTime>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

#include "app/AlarmModel.h"
#include "app/TimerModel.h"
#include "core/Scheduler.h"
#include "core/Store.h"

using namespace timertool;

namespace {

struct FakeTime
{
    EpochMillis wall = QDateTime(QDate(2026, 5, 1), QTime(6, 0)).toMSecsSinceEpoch();
    qint64 mono = 0;
    Clock clock()
    {
        return {[this] { return wall; }, [this] { return mono; }};
    }
    void advance(qint64 ms)
    {
        wall += ms;
        mono += ms;
    }
};

QVariantMap timerDraft(const QString &name, int minutes, int seconds = 0)
{
    return {{"id", 0}, {"name", name}, {"hours", 0}, {"minutes", minutes}, {"seconds", seconds},
            {"soundPath", QString()}, {"commandEnabled", false}, {"commandTarget", QString()},
            {"commandArguments", QString()}, {"commandWorkingDirectory", QString()},
            {"commandShowWindow", false}};
}

} // namespace

class ModelsTest final : public QObject
{
    Q_OBJECT

private slots:
    void timersSortRunningPausedCompleted();
    void invalidTimerDraftIsRejected();
    void editingDurationIsReportedAsRestart();
    void alarmsSortEnabledFirstByTime();
    void pastDateAlarmCannotBeEnabled();
};

void ModelsTest::timersSortRunningPausedCompleted()
{
    QTemporaryDir dir;
    Store store(dir.path());
    FakeTime time;
    Scheduler scheduler(store, time.clock());
    scheduler.start();
    TimerModel model(scheduler);

    QCOMPARE(model.save(timerDraft("long", 30)), QString());
    QCOMPARE(model.save(timerDraft("short", 1)), QString());
    QCOMPARE(model.save(timerDraft("paused", 5)), QString());
    QCOMPARE(model.save(timerDraft("done", 0, 1)), QString());
    const auto idOf = [&](const QString &name) {
        for (int row = 0; row < model.rowCount(); ++row) {
            if (model.data(model.index(row), TimerModel::NameRole).toString() == name) {
                return model.data(model.index(row), TimerModel::IdRole).toLongLong();
            }
        }
        return qint64(0);
    };
    model.pauseOrResume(idOf("paused"));
    time.advance(2000);
    scheduler.processDue();

    QStringList names;
    for (int row = 0; row < model.rowCount(); ++row) {
        names << model.data(model.index(row), TimerModel::NameRole).toString();
    }
    QCOMPARE(names, (QStringList{"short", "long", "paused", "done"}));
    QCOMPARE(model.runningCount(), 2);
    QCOMPARE(model.data(model.index(0), TimerModel::RemainingTextRole).toString(), QStringLiteral("00:00:58"));
}

void ModelsTest::invalidTimerDraftIsRejected()
{
    QTemporaryDir dir;
    Store store(dir.path());
    FakeTime time;
    Scheduler scheduler(store, time.clock());
    scheduler.start();
    TimerModel model(scheduler);
    QVERIFY(!model.save(timerDraft("zero", 0)).isEmpty());
    QCOMPARE(model.rowCount(), 0);
    QVERIFY(model.validate(model.newDraft()).isEmpty()); // default 5 minutes is valid
}

void ModelsTest::editingDurationIsReportedAsRestart()
{
    QTemporaryDir dir;
    Store store(dir.path());
    FakeTime time;
    Scheduler scheduler(store, time.clock());
    scheduler.start();
    TimerModel model(scheduler);
    QCOMPARE(model.save(timerDraft("t", 5)), QString());
    const qint64 id = model.data(model.index(0), TimerModel::IdRole).toLongLong();
    QVariantMap draft = model.draft(id);
    QCOMPARE(draft.value("minutes").toInt(), 5);
    QVERIFY(!model.durationChanges(draft));
    draft["minutes"] = 6;
    QVERIFY(model.durationChanges(draft));
}

void ModelsTest::alarmsSortEnabledFirstByTime()
{
    QTemporaryDir dir;
    Store store(dir.path());
    FakeTime time;
    Scheduler scheduler(store, time.clock());
    scheduler.start();
    AlarmModel model(scheduler);
    const auto add = [&](const QString &name, int hour) {
        QVariantMap draft = model.newDraft();
        draft["name"] = name;
        draft["hour"] = hour;
        draft["minute"] = 0;
        draft["mode"] = 0;
        return model.save(draft);
    };
    QCOMPARE(add("late", 20), QString());
    QCOMPARE(add("early", 8), QString());
    QCOMPARE(add("off", 12), QString());
    qint64 offId = 0;
    for (int row = 0; row < model.rowCount(); ++row) {
        if (model.data(model.index(row), AlarmModel::NameRole).toString() == "off") {
            offId = model.data(model.index(row), AlarmModel::IdRole).toLongLong();
        }
    }
    QCOMPARE(model.setEnabled(offId, false), QString());

    QStringList names;
    for (int row = 0; row < model.rowCount(); ++row) {
        names << model.data(model.index(row), AlarmModel::NameRole).toString();
    }
    QCOMPARE(names, (QStringList{"early", "late", "off"}));
    QCOMPARE(model.enabledCount(), 2);
}

void ModelsTest::pastDateAlarmCannotBeEnabled()
{
    QTemporaryDir dir;
    Store store(dir.path());
    FakeTime time;
    Scheduler scheduler(store, time.clock());
    scheduler.start();
    AlarmModel model(scheduler);
    QVariantMap draft = model.newDraft();
    draft["mode"] = 1;
    draft["year"] = 2026;
    draft["month"] = 5;
    draft["day"] = 1;
    draft["hour"] = 7;
    draft["minute"] = 0;
    QCOMPARE(model.save(draft), QString());
    const qint64 id = model.data(model.index(0), AlarmModel::IdRole).toLongLong();
    QCOMPARE(model.setEnabled(id, false), QString());
    time.advance(3 * 3600 * 1000); // 09:00, the alarm time has passed
    QVERIFY(!model.setEnabled(id, true).isEmpty());
    QVERIFY(!model.isEnabled(id));
}

QTEST_GUILESS_MAIN(ModelsTest)
#include "tst_models.moc"
