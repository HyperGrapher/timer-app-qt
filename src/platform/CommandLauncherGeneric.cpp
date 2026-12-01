#include "platform/CommandLauncher.h"

struct CommandLauncher::Implementation
{
};

CommandLauncher::CommandLauncher(QObject *parent)
    : QObject(parent)
{
}

CommandLauncher::~CommandLauncher() = default;

QString CommandLauncher::launch(timertool::ItemType, qint64, const timertool::CommandConfig &)
{
    return QStringLiteral("Running commands is only supported on Windows.");
}
