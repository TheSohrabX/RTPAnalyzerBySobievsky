#pragma once

#include <cstdint>
#include <memory>
#include <vector>

#include <QAudioSink>
#include <QIODevice>
#include <QObject>

namespace core::audio {

/// Live PCM audio output player wrapping Qt6 QAudioSink (48kHz stereo S16LE).
class AudioOutputPlayer : public QObject {
    Q_OBJECT

public:
    /// Constructs audio output player for normalized 48kHz stereo S16LE playback.
    explicit AudioOutputPlayer(QObject* parent = nullptr);

    /// Destructor stops audio sink cleanly.
    ~AudioOutputPlayer() override;

    /// Opens default system audio output device for live PCM writing.
    auto start() -> bool;

    /// Stops audio output and releases sink device.
    void stop();

    /// Writes normalized S16LE PCM bytes to the live output device.
    void writePcm(const std::vector<uint8_t>& pcmBytes);

    /// Sets playback volume in range [0.0, 1.0].
    void setVolume(float volume);

    /// Toggles audio mute state.
    void setMuted(bool muted);

    /// Returns latest normalized peak level [0.0, 1.0] for UI metering.
    [[nodiscard]] auto peakLevel() const noexcept -> float;

private:
    /// Computes normalized peak amplitude across S16LE PCM buffer.
    [[nodiscard]] static auto computePeakLevel(const std::vector<uint8_t>& pcmBytes) noexcept -> float;

    std::unique_ptr<QAudioSink> m_sink{nullptr};
    QIODevice* m_outputDevice{nullptr};
    float m_volume{1.0F};
    bool m_muted{false};
    float m_peakLevel{0.0F};
};

} // namespace core::audio
