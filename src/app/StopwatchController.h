#pragma once

#include <functional>

#include <QObject>
#include <QTimer>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

// Session-only stopwatch with laps. Elapsed time comes from a monotonic clock, never from
// counting UI ticks. The display timer (about 30 Hz) runs only while it is running and the
// window is visible.
class StopwatchController : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("StopwatchController is created by the application.")
    Q_PROPERTY(int state READ state NOTIFY stateChanged) // 0 ready, 1 running, 2 paused
    Q_PROPERTY(QString elapsedText READ elapsedText NOTIFY elapsedChanged)
    Q_PROPERTY(QVariantList laps READ laps NOTIFY lapsChanged) // newest first
    Q_PROPERTY(bool ticking READ isTicking WRITE setTicking NOTIFY tickingChanged)

public:
    static constexpr int kMaxLaps = 1000;

    enum State
    {
        Ready,
        Running,
        Paused
    };
    Q_ENUM(State)

    explicit StopwatchController(std::function<qint64()> monotonicMillis = {}, QObject *parent = nullptr);

    [[nodiscard]] int state() const { return m_state; }
    [[nodiscard]] QString elapsedText() const;
    [[nodiscard]] QVariantList laps() const { return m_laps; }
    [[nodiscard]] bool isTicking() const { return m_ticking; }
    void setTicking(bool ticking);
    [[nodiscard]] qint64 elapsedMillis() const;

    Q_INVOKABLE void startOrPause();
    Q_INVOKABLE void lap();
    Q_INVOKABLE void reset();

signals:
    void stateChanged();
    void elapsedChanged();
    void lapsChanged();
    void tickingChanged();

private:
    void updateTimer();

    std::function<qint64()> m_mono;
    QTimer m_display;
    State m_state = Ready;
    qint64 m_accumulated = 0;
    qint64 m_startedAt = 0;
    qint64 m_lastLapTotal = 0;
    QVariantList m_laps;
    bool m_ticking = false;
};
