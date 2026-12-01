#include "app/SoundService.h"

#include <QDir>
#include <QFileDialog>
#include <QFileInfo>

namespace {

constexpr int kCompletionLimitMs = 15 * 60 * 1000;

} // namespace

SoundService::SoundService(QObject *parent)
    : QObject(parent)
{
    m_previewWatch.setInterval(200);
    connect(&m_previewWatch, &QTimer::timeout, this, &SoundService::checkPreviewFinished);
    m_completionLimit.setSingleShot(true);
    m_completionLimit.setInterval(kCompletionLimitMs);
    connect(&m_completionLimit, &QTimer::timeout, this, &SoundService::silence);
}

void SoundService::setVolume(int volume)
{
    m_player.setVolume(volume);
}

void SoundService::setMode(Mode mode)
{
    if (mode == m_mode) {
        return;
    }
    const bool wasPreview = isPreviewing();
    const bool wasCompletion = isCompletionPlaying();
    m_mode = mode;
    if (wasPreview != isPreviewing()) {
        emit previewingChanged();
    }
    if (wasCompletion != isCompletionPlaying()) {
        emit completionPlayingChanged();
    }
}

QString SoundService::playCompletion(const QString &path)
{
    m_previewWatch.stop();
    m_completionLimit.stop();
    if (path.isEmpty()) {
        m_player.stop();
        setMode(Mode::Idle);
        return {};
    }
    if (!QFileInfo(path).isFile()) {
        m_player.stop();
        setMode(Mode::Idle);
        return QStringLiteral("Sound file is missing; this notification is silent.");
    }
    if (!m_player.play(path, true)) {
        setMode(Mode::Idle);
        return m_player.lastError();
    }
    setMode(Mode::Completion);
    m_completionLimit.start(); // stops the sound but leaves the notification visible
    return {};
}

void SoundService::silence()
{
    m_completionLimit.stop();
    if (isCompletionPlaying()) {
        m_player.stop();
        setMode(Mode::Idle);
    }
}

QString SoundService::preview(const QString &path)
{
    if (isCompletionPlaying()) {
        return {}; // a real notification has priority
    }
    stopPreview();
    if (path.isEmpty()) {
        return {};
    }
    if (!QFileInfo(path).isFile()) {
        return QStringLiteral("The selected sound file does not exist.");
    }
    if (!m_player.play(path, false)) {
        return m_player.lastError();
    }
    setMode(Mode::Preview);
    m_previewWatch.start();
    return {};
}

void SoundService::stopPreview()
{
    if (!isPreviewing()) {
        return;
    }
    m_previewWatch.stop();
    m_player.stop();
    setMode(Mode::Idle);
}

void SoundService::checkPreviewFinished()
{
    if (isPreviewing() && !m_player.isPlaying()) {
        stopPreview();
    }
}

bool SoundService::fileExists(const QString &path) const
{
    return QFileInfo(path).isFile();
}

QString SoundService::toLocalPath(const QUrl &url) const
{
    return url.isLocalFile() ? QDir::toNativeSeparators(url.toLocalFile()) : url.toString();
}

QString SoundService::browseFile(const QString &title, const QStringList &nameFilters,
                                 const QString &startPath) const
{
    const QString folder = folderUrl(startPath).toLocalFile();
    const QString filter = nameFilters.join(QStringLiteral(";;"));
    const QString chosen = QFileDialog::getOpenFileName(nullptr, title, folder, filter);
    return chosen.isEmpty() ? QString() : QDir::toNativeSeparators(chosen);
}

QUrl SoundService::folderUrl(const QString &path) const
{
    if (path.isEmpty()) {
        const QString windows = qEnvironmentVariable("WINDIR");
        return windows.isEmpty() ? QUrl() : QUrl::fromLocalFile(QDir(windows).filePath(QStringLiteral("Media")));
    }
    const QFileInfo info(path);
    const QString folder = info.isDir() ? path : info.absolutePath();
    return QUrl::fromLocalFile(folder);
}

QString SoundService::systemDefaultSound()
{
#ifdef Q_OS_WIN
    const QString windows = qEnvironmentVariable("WINDIR", QStringLiteral("C:/Windows"));
    for (const char *name : {"Alarm01.wav", "Windows Notify Calendar.wav"}) {
        const QString candidate = QDir(windows).filePath(QStringLiteral("Media/") + QLatin1String(name));
        if (QFileInfo(candidate).isFile()) {
            return QDir::toNativeSeparators(candidate);
        }
    }
#endif
    return {};
}
