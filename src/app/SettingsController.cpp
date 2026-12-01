#include "app/SettingsController.h"

#include "core/Scheduler.h"
#include "platform/AutoStart.h"

SettingsController::SettingsController(timertool::Scheduler &scheduler, QObject *parent)
    : QObject(parent)
    , m_scheduler(scheduler)
{
}

bool SettingsController::autoStart() const
{
    return AutoStart::isEnabled();
}

bool SettingsController::autoStartSupported() const
{
#ifdef Q_OS_WIN
    return true;
#else
    return false;
#endif
}

bool SettingsController::setAutoStart(bool enabled)
{
    const bool ok = AutoStart::setEnabled(enabled);
    emit autoStartChanged(); // the registry is the truth, so re-read after any attempt
    return ok;
}

void SettingsController::resetSchedulingData()
{
    m_scheduler.resetAll();
}
