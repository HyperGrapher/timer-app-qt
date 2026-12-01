#include "app/StopwatchController.h"

#include <QElapsedTimer>

#include "core/Recurrence.h"

namespace {

std::function<qint64()> systemMonotonic()
{
    static QElapsedTimer timer = [] {
        QElapsedTimer started;
        started.start();
        return started;
    }();
    return [] { return timer.elapsed(); };
}

} // namespace

StopwatchController::StopwatchController(std::function<qint64()> monotonicMillis, QObject *parent)
    : QObject(parent)
    , m_mono(monotonicMillis ? std::move(monotonicMillis) : systemMonotonic())
{
    m_display.setInterval(33);
    connect(&m_display, &QTimer::timeout, this, &StopwatchController::elapsedChanged);
}

qint64 StopwatchController::elapsedMillis() const
{
    return m_state == Running ? m_accumulated + (m_mono() - m_startedAt) : m_accumulated;
}

QString StopwatchController::elapsedText() const
{
    return timertool::formatStopwatch(elapsedMillis());
}

void StopwatchController::setTicking(bool ticking)
{
    if (m_ticking == ticking) {
        return;
    }
    m_ticking = ticking;
    updateTimer();
    if (ticking) {
        emit elapsedChanged();
    }
    emit tickingChanged();
}

void StopwatchController::updateTimer()
{
    if (m_ticking && m_state == Running) {
        m_display.start();
    } else {
        m_display.stop();
    }
}

void StopwatchController::startOrPause()
{
    if (m_state == Running) {
        m_accumulated = elapsedMillis();
        m_state = Paused;
    } else {
        m_startedAt = m_mono();
        m_state = Running;
    }
    updateTimer();
    emit stateChanged();
    emit elapsedChanged();
}

void StopwatchController::lap()
{
    if (m_state != Running || m_laps.size() >= kMaxLaps) {
        return;
    }
    const qint64 total = elapsedMillis();
    QVariantMap entry{{"number", static_cast<int>(m_laps.size()) + 1},
                      {"split", timertool::formatStopwatch(total - m_lastLapTotal)},
                      {"total", timertool::formatStopwatch(total)}};
    m_lastLapTotal = total;
    m_laps.prepend(entry);
    emit lapsChanged();
}

void StopwatchController::reset()
{
    m_state = Ready;
    m_accumulated = 0;
    m_lastLapTotal = 0;
    m_laps.clear();
    updateTimer();
    emit stateChanged();
    emit elapsedChanged();
    emit lapsChanged();
}
