#pragma once

#include <QObject>
#include <QtQml/qqmlregistration.h>

namespace timertool {
class Scheduler;
}

// Settings that are not plain stored values: the Windows startup entry and the reset of all
// alarms and timers.
class SettingsController : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("SettingsController is created by the application.")
    Q_PROPERTY(bool autoStart READ autoStart NOTIFY autoStartChanged)
    Q_PROPERTY(bool autoStartSupported READ autoStartSupported CONSTANT)

public:
    explicit SettingsController(timertool::Scheduler &scheduler, QObject *parent = nullptr);

    [[nodiscard]] bool autoStart() const;
    [[nodiscard]] bool autoStartSupported() const;

    // Returns false when the Windows startup entry could not be changed.
    Q_INVOKABLE bool setAutoStart(bool enabled);
    // Removes all alarms, timers and pending notifications. Settings stay as they are.
    Q_INVOKABLE void resetSchedulingData();

signals:
    void autoStartChanged();

private:
    timertool::Scheduler &m_scheduler;
};
