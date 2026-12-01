#include <QSignalSpy>
#include <QThread>
#include <QTest>
#include <QUuid>

#include "app/SingleInstance.h"

class SingleInstanceTest final : public QObject
{
    Q_OBJECT

private slots:
    void firstProcessBecomesPrimary();
    void secondProcessRequestsShow();
};

void SingleInstanceTest::firstProcessBecomesPrimary()
{
    SingleInstance primary(QUuid::createUuid().toString());
    QVERIFY(primary.becomePrimary());
}

void SingleInstanceTest::secondProcessRequestsShow()
{
    const QString name = QUuid::createUuid().toString();
    SingleInstance primary(name);
    QVERIFY(primary.becomePrimary());
    QSignalSpy shown(&primary, &SingleInstance::showRequested);

    // A second process connects while the first one runs its event loop, so the blocking
    // client call is made from a worker thread here.
    bool secondIsPrimary = true;
    QThread *thread = QThread::create([&] {
        SingleInstance second(name);
        secondIsPrimary = second.becomePrimary();
    });
    thread->start();
    QVERIFY(shown.wait(3000));
    thread->wait();
    delete thread;

    QVERIFY(!secondIsPrimary);
    QCOMPARE(shown.count(), 1);
}

QTEST_MAIN(SingleInstanceTest)
#include "tst_singleinstance.moc"
