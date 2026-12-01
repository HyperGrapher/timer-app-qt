#include "platform/CommandLauncher.h"

#include <QDir>
#include <QFileInfo>
#include <QVector>
#include <QWinEventNotifier>

// windows.h first, with NOMINMAX so it does not define min/max macros.
#define NOMINMAX
#include <windows.h>

#include "core/Validation.h"

namespace {

QString quoted(const QString &value)
{
    return QLatin1Char('"') + value + QLatin1Char('"');
}

QString windowsErrorText(DWORD error)
{
    wchar_t *raw = nullptr;
    const DWORD length = FormatMessageW(FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM
                                            | FORMAT_MESSAGE_IGNORE_INSERTS,
                                        nullptr, error, 0, reinterpret_cast<wchar_t *>(&raw), 0, nullptr);
    QString text = length && raw ? QString::fromWCharArray(raw, static_cast<qsizetype>(length)).trimmed()
                                 : QStringLiteral("Windows error");
    if (raw) {
        LocalFree(raw);
    }
    return QStringLiteral("%1 (%2)").arg(text).arg(error);
}

QString systemDirectory()
{
    wchar_t buffer[MAX_PATH]{};
    GetSystemDirectoryW(buffer, MAX_PATH);
    return QString::fromWCharArray(buffer);
}

} // namespace

struct CommandLauncher::Implementation
{
    struct Running
    {
        timertool::ItemType type;
        qint64 itemId;
        HANDLE process;
        QWinEventNotifier *notifier;
    };
    QVector<Running> running;
};

CommandLauncher::CommandLauncher(QObject *parent)
    : QObject(parent)
    , m_impl(std::make_unique<Implementation>())
{
}

CommandLauncher::~CommandLauncher()
{
    // The programs keep running; only our handles are released.
    for (const auto &entry : std::as_const(m_impl->running)) {
        delete entry.notifier;
        CloseHandle(entry.process);
    }
}

QString CommandLauncher::launch(timertool::ItemType type, qint64 itemId, const timertool::CommandConfig &command)
{
    if (!command.isEnabled) {
        return {};
    }

    const QString target = QDir::toNativeSeparators(timertool::expandEnvironment(command.target.trimmed()));
    const QString suffix = QFileInfo(target).suffix().toLower();
    QString executable;
    QString commandLine;
    const QString arguments = command.arguments.trimmed();

    if (suffix == QLatin1String("exe")) {
        executable = target;
        commandLine = quoted(target);
    } else if (suffix == QLatin1String("bat") || suffix == QLatin1String("cmd")) {
        executable = systemDirectory() + QStringLiteral("\\cmd.exe");
        commandLine = quoted(executable) + QStringLiteral(" /d /s /c \"") + quoted(target);
    } else if (suffix == QLatin1String("ps1")) {
        executable = systemDirectory() + QStringLiteral("\\WindowsPowerShell\\v1.0\\powershell.exe");
        commandLine = quoted(executable) + QStringLiteral(" -NoProfile -File ") + quoted(target);
    } else {
        return QStringLiteral("Unsupported command type.");
    }
    if (!arguments.isEmpty()) {
        commandLine += QLatin1Char(' ') + arguments;
    }
    if (suffix == QLatin1String("bat") || suffix == QLatin1String("cmd")) {
        commandLine += QLatin1Char('"');
    }

    const QString workingText = command.workingDirectory.trimmed().isEmpty()
                                    ? QFileInfo(target).absolutePath()
                                    : timertool::expandEnvironment(command.workingDirectory.trimmed());
    const std::wstring workingDirectory = QDir::toNativeSeparators(workingText).toStdWString();
    const std::wstring executablePath = executable.toStdWString();
    std::wstring writableCommandLine = commandLine.toStdWString();

    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    startup.dwFlags = STARTF_USESHOWWINDOW;
    startup.wShowWindow = command.shouldShowWindow ? SW_SHOWNORMAL : SW_HIDE;
    PROCESS_INFORMATION process{};
    const DWORD flags = command.shouldShowWindow ? 0 : CREATE_NO_WINDOW;

    if (!CreateProcessW(executablePath.c_str(), writableCommandLine.data(), nullptr, nullptr, FALSE, flags,
                        nullptr, workingDirectory.empty() ? nullptr : workingDirectory.c_str(), &startup,
                        &process)) {
        return windowsErrorText(GetLastError());
    }
    CloseHandle(process.hThread);

    auto *notifier = new QWinEventNotifier(process.hProcess, this);
    m_impl->running.append({type, itemId, process.hProcess, notifier});
    connect(notifier, &QWinEventNotifier::activated, this, [this, notifier](HANDLE handle) {
        DWORD exitCode = 0;
        GetExitCodeProcess(handle, &exitCode);
        for (int i = 0; i < m_impl->running.size(); ++i) {
            if (m_impl->running[i].notifier != notifier) {
                continue;
            }
            const auto entry = m_impl->running[i];
            m_impl->running.removeAt(i);
            notifier->setEnabled(false);
            notifier->deleteLater();
            CloseHandle(entry.process);
            emit finished(entry.type, entry.itemId,
                          exitCode == 0 ? QString() : QStringLiteral("Command exited with code %1.").arg(exitCode));
            return;
        }
    });
    return {};
}
