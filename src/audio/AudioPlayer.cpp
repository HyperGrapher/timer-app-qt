#include "audio/AudioPlayer.h"

#include <QDebug>

// One translation unit holds the miniaudio implementation. Encoding, generators and FLAC
// are not needed for playing alarm sounds.
#define MINIAUDIO_IMPLEMENTATION
#define MA_NO_ENCODING
#define MA_NO_GENERATION
#define MA_NO_FLAC
#include <miniaudio.h>

#include <algorithm>

struct AudioPlayer::Implementation
{
    ma_engine engine{};
    ma_sound sound{};
    bool isEngineReady = false;
    bool isSoundReady = false;
    float volume = 0.8F;
    QString lastError;
};

// The audio device is opened on first use, not at startup: a missing or slow audio driver
// must never be able to delay or break starting the app.
AudioPlayer::AudioPlayer()
    : m_impl(std::make_unique<Implementation>())
{
}

static bool ensureEngine(AudioPlayer::Implementation &impl)
{
    if (impl.isEngineReady) {
        return true;
    }
    qInfo() << "opening audio device";
    const ma_result result = ma_engine_init(nullptr, &impl.engine);
    qInfo() << "audio device result" << static_cast<int>(result);
    impl.isEngineReady = result == MA_SUCCESS;
    if (!impl.isEngineReady) {
        impl.lastError = QString::fromUtf8(ma_result_description(result));
    }
    return impl.isEngineReady;
}

AudioPlayer::~AudioPlayer()
{
    stop();
    if (m_impl->isEngineReady) {
        ma_engine_uninit(&m_impl->engine);
    }
}

bool AudioPlayer::play(const QString &path, bool loop)
{
    stop();
    m_impl->lastError.clear();
    if (path.isEmpty()) {
        return true;
    }
    if (!ensureEngine(*m_impl)) {
        m_impl->lastError = QStringLiteral("The audio output device is unavailable (%1).").arg(m_impl->lastError);
        return false;
    }

#ifdef _WIN32
    const std::wstring widePath = path.toStdWString();
    const ma_result result = ma_sound_init_from_file_w(&m_impl->engine, widePath.c_str(), MA_SOUND_FLAG_STREAM,
                                                       nullptr, nullptr, &m_impl->sound);
#else
    const QByteArray utf8 = path.toUtf8();
    const ma_result result = ma_sound_init_from_file(&m_impl->engine, utf8.constData(), MA_SOUND_FLAG_STREAM,
                                                     nullptr, nullptr, &m_impl->sound);
#endif
    if (result != MA_SUCCESS) {
        m_impl->lastError = QString::fromUtf8(ma_result_description(result));
        return false;
    }
    m_impl->isSoundReady = true;
    ma_sound_set_volume(&m_impl->sound, m_impl->volume);
    ma_sound_set_looping(&m_impl->sound, loop ? MA_TRUE : MA_FALSE);
    const ma_result started = ma_sound_start(&m_impl->sound);
    if (started != MA_SUCCESS) {
        m_impl->lastError = QString::fromUtf8(ma_result_description(started));
        stop();
        return false;
    }
    return true;
}

void AudioPlayer::stop()
{
    if (!m_impl->isSoundReady) {
        return;
    }
    ma_sound_stop(&m_impl->sound);
    ma_sound_uninit(&m_impl->sound);
    m_impl->isSoundReady = false;
}

bool AudioPlayer::isPlaying() const
{
    return m_impl->isSoundReady && ma_sound_is_playing(&m_impl->sound) && !ma_sound_at_end(&m_impl->sound);
}

void AudioPlayer::setVolume(int volume)
{
    m_impl->volume = static_cast<float>(std::clamp(volume, 0, 100)) / 100.0F;
    if (m_impl->isSoundReady) {
        ma_sound_set_volume(&m_impl->sound, m_impl->volume);
    }
}

QString AudioPlayer::lastError() const
{
    return m_impl->lastError;
}
