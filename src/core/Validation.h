#pragma once

#include <QString>

#include "core/Domain.h"

namespace timertool {

// Each validator returns an empty string when the input is valid, otherwise a short message
// that can be shown next to the field.
[[nodiscard]] QString validateTimer(const Timer &timer);
[[nodiscard]] QString validateAlarm(const Alarm &alarm, EpochMillis now);
[[nodiscard]] QString validateCommand(const CommandConfig &command);

// Replaces %NAME% with the environment variable value (unknown names stay as written).
[[nodiscard]] QString expandEnvironment(const QString &text);

// True for the supported completion command types: .exe .bat .cmd .ps1
[[nodiscard]] bool isSupportedCommandTarget(const QString &path);

} // namespace timertool
