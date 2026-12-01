#pragma once

#include <memory>

#include <QObject>

#include "core/Domain.h"

// Starts the optional completion command of a timer or alarm (.exe, .bat, .cmd, .ps1).
// Programs are started detached from this process and keep running if TimerTool exits.
// Windows only; other platforms report that running commands is not supported.
class CommandLauncher : public QObject
{
    Q_OBJECT

public:
    explicit CommandLauncher(QObject *parent = nullptr);
    ~CommandLauncher() override;

    // Returns an error message, or an empty string when the program was started.
    [[nodiscard]] QString launch(timertool::ItemType type, qint64 itemId,
                                 const timertool::CommandConfig &command);

signals:
    // A launched program ended. "error" is empty for exit code 0.
    void finished(timertool::ItemType type, qint64 itemId, const QString &error);

private:
    struct Implementation;
    std::unique_ptr<Implementation> m_impl;
};
