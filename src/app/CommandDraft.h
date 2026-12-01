#pragma once

#include <QVariantMap>

#include "core/Domain.h"

// Conversion between a CommandConfig and the flat map QML editors work with.
namespace CommandDraft {

inline void toMap(const timertool::CommandConfig &command, QVariantMap &map)
{
    map[QStringLiteral("commandEnabled")] = command.isEnabled;
    map[QStringLiteral("commandTarget")] = command.target;
    map[QStringLiteral("commandArguments")] = command.arguments;
    map[QStringLiteral("commandWorkingDirectory")] = command.workingDirectory;
    map[QStringLiteral("commandShowWindow")] = command.shouldShowWindow;
}

[[nodiscard]] inline timertool::CommandConfig fromMap(const QVariantMap &map)
{
    timertool::CommandConfig command;
    command.isEnabled = map.value(QStringLiteral("commandEnabled")).toBool();
    command.target = map.value(QStringLiteral("commandTarget")).toString().trimmed();
    command.arguments = map.value(QStringLiteral("commandArguments")).toString();
    command.workingDirectory = map.value(QStringLiteral("commandWorkingDirectory")).toString().trimmed();
    command.shouldShowWindow = map.value(QStringLiteral("commandShowWindow")).toBool();
    return command;
}

// The security acknowledgment is needed when a command is first enabled or when its
// target or arguments change.
[[nodiscard]] inline bool needsAcknowledgment(const timertool::CommandConfig &edited,
                                              const timertool::CommandConfig *existing)
{
    if (!edited.isEnabled) {
        return false;
    }
    return !existing || !existing->isEnabled || existing->target != edited.target
           || existing->arguments != edited.arguments;
}

} // namespace CommandDraft
