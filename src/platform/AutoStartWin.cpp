#include "platform/AutoStart.h"

#include <QCoreApplication>
#include <QDir>
#include <QSettings>

namespace {

// Different from the FLTK app's value name, so both can be installed side by side.
constexpr auto kRunKey = "HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Run";
constexpr auto kValueName = "TimerToolQt";

} // namespace

namespace AutoStart {

bool isEnabled()
{
    const QSettings registry(QString::fromLatin1(kRunKey), QSettings::NativeFormat);
    return registry.contains(QString::fromLatin1(kValueName));
}

bool setEnabled(bool enabled)
{
    QSettings registry(QString::fromLatin1(kRunKey), QSettings::NativeFormat);
    if (enabled) {
        const QString executable = QDir::toNativeSeparators(QCoreApplication::applicationFilePath());
        registry.setValue(QString::fromLatin1(kValueName), QStringLiteral("\"%1\" --autostart").arg(executable));
    } else {
        registry.remove(QString::fromLatin1(kValueName));
    }
    registry.sync();
    return registry.status() == QSettings::NoError && isEnabled() == enabled;
}

} // namespace AutoStart
