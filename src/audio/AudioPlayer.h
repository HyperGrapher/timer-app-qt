#pragma once

#include <memory>

#include <QString>

// Plays one WAV or MP3 file at a time through miniaudio, in-process and with its own volume
// (the Windows system volume is never touched).
class AudioPlayer
{
public:
    AudioPlayer();
    ~AudioPlayer();
    AudioPlayer(const AudioPlayer &) = delete;
    AudioPlayer &operator=(const AudioPlayer &) = delete;

    [[nodiscard]] bool isAvailable() const;
    // Stops whatever plays and starts this file. An empty path plays nothing and succeeds.
    [[nodiscard]] bool play(const QString &path, bool loop);
    void stop();
    [[nodiscard]] bool isPlaying() const;
    void setVolume(int volume); // 0..100
    [[nodiscard]] QString lastError() const;

private:
    struct Implementation;
    std::unique_ptr<Implementation> m_impl;
};
