#pragma once

#include <QObject>
#include <QTimer>
#include <QUrl>
#include <QtQml/qqmlregistration.h>

#include "audio/AudioPlayer.h"

// One place for all sound: editor previews (play once) and completion alarms (loop until
// silenced, at most 15 minutes). Only one sound plays at a time and a completion always wins
// over a preview.
class SoundService : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("SoundService is created by the application.")
    Q_PROPERTY(bool previewing READ isPreviewing NOTIFY previewingChanged)
    Q_PROPERTY(bool completionPlaying READ isCompletionPlaying NOTIFY completionPlayingChanged)

public:
    explicit SoundService(QObject *parent = nullptr);

    [[nodiscard]] bool isPreviewing() const { return m_mode == Mode::Preview; }
    [[nodiscard]] bool isCompletionPlaying() const { return m_mode == Mode::Completion; }
    void setVolume(int volume);

    // Starts a looping completion sound. Returns an error text, or an empty string.
    QString playCompletion(const QString &path);
    Q_INVOKABLE void silence();

    // Plays a file once for the editor. Returns an error text, or an empty string.
    Q_INVOKABLE QString preview(const QString &path);
    Q_INVOKABLE void stopPreview();

    Q_INVOKABLE QString systemDefaultSoundPath() const { return systemDefaultSound(); }
    Q_INVOKABLE bool fileExists(const QString &path) const;
    Q_INVOKABLE QString toLocalPath(const QUrl &url) const;
    Q_INVOKABLE QUrl folderUrl(const QString &path) const;
    // Opens the native file picker (empty string when cancelled).
    Q_INVOKABLE QString browseFile(const QString &title, const QStringList &nameFilters, const QString &startPath) const;
    // Windows Media Alarm01.wav, else Windows Notify Calendar.wav, else empty.
    [[nodiscard]] static QString systemDefaultSound();

signals:
    void previewingChanged();
    void completionPlayingChanged();

private:
    enum class Mode { Idle, Preview, Completion };
    void setMode(Mode mode);
    void checkPreviewFinished();

    AudioPlayer m_player;
    Mode m_mode = Mode::Idle;
    QTimer m_previewWatch;
    QTimer m_completionLimit;
};
