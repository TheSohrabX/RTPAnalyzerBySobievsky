#include "AudioOutputPlayer.h"

#include <algorithm>
#include <cmath>
#include <cstring>

#include <QAudioDevice>
#include <QAudioFormat>
#include <QMediaDevices>

namespace core::audio {

namespace {

constexpr int kOutputSampleRate = 48'000;
constexpr int kOutputChannels = 2;
constexpr int kOutputBufferBytes = (kOutputSampleRate * kOutputChannels * 2 * 120) / 1000;

} // namespace

/// Constructs audio output player for normalized 48kHz stereo S16LE playback.
AudioOutputPlayer::AudioOutputPlayer(QObject* parent) : QObject{parent} {
}

/// Destructor stops audio sink cleanly.
AudioOutputPlayer::~AudioOutputPlayer() {
    stop();
}

/// Opens default system audio output device for live PCM writing.
auto AudioOutputPlayer::start() -> bool {
    stop();
    const auto outputDev = QMediaDevices::defaultAudioOutput();

    if (outputDev.isNull()) {
        return false;
    }

    QAudioFormat fmt{};
    fmt.setSampleRate(kOutputSampleRate);
    fmt.setChannelCount(kOutputChannels);
    fmt.setSampleFormat(QAudioFormat::Int16);
    m_sink = std::make_unique<QAudioSink>(outputDev, fmt, this);
    m_sink->setBufferSize(kOutputBufferBytes);
    m_sink->setVolume(m_muted ? 0.0F : m_volume);
    m_outputDevice = m_sink->start();
    return m_outputDevice != nullptr;
}

/// Stops audio output and releases sink device.
void AudioOutputPlayer::stop() {
    if (m_sink) {
        m_sink->stop();
        m_sink.reset();
    }

    m_outputDevice = nullptr;
    m_peakLevel = 0.0F;
}

/// Writes normalized S16LE PCM bytes to the live output device.
void AudioOutputPlayer::writePcm(const std::vector<uint8_t>& pcmBytes) {
    if (pcmBytes.empty()) {
        return;
    }

    m_peakLevel = computePeakLevel(pcmBytes);

    if (m_sink && m_sink->state() == QAudio::StoppedState && m_sink->error() != QAudio::NoError) {
        start();
    }

    if (m_outputDevice) {
        m_outputDevice->write(reinterpret_cast<const char*>(pcmBytes.data()), static_cast<qint64>(pcmBytes.size()));
    }
}

/// Sets playback volume in range [0.0, 1.0].
void AudioOutputPlayer::setVolume(float volume) {
    m_volume = std::clamp(volume, 0.0F, 1.0F);

    if (m_sink && !m_muted) {
        m_sink->setVolume(m_volume);
    }
}

/// Toggles audio mute state.
void AudioOutputPlayer::setMuted(bool muted) {
    m_muted = muted;

    if (m_sink) {
        m_sink->setVolume(m_muted ? 0.0F : m_volume);
    }
}

/// Returns latest normalized peak level [0.0, 1.0] for UI metering.
auto AudioOutputPlayer::peakLevel() const noexcept -> float {
    return m_peakLevel;
}

/// Computes normalized peak amplitude across S16LE PCM buffer.
auto AudioOutputPlayer::computePeakLevel(const std::vector<uint8_t>& pcmBytes) noexcept -> float {
    int32_t maxAbs = 0;

    for (size_t i = 0; i + 1 < pcmBytes.size(); i += 2) {
        int16_t sample{0};
        std::memcpy(&sample, pcmBytes.data() + i, sizeof(int16_t));
        maxAbs = std::max(maxAbs, std::abs(static_cast<int32_t>(sample)));
    }

    return std::clamp(static_cast<float>(maxAbs) / 32768.0F, 0.0F, 1.0F);
}

} // namespace core::audio
