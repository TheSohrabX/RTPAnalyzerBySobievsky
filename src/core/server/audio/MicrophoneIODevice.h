#pragma once

#include <cstdint>
#include <mutex>

#include <QAudioFormat>
#include <QAudioSource>
#include <QByteArray>
#include <QIODevice>
#include <QMediaDevices>

#include "RawAudioFrame.h"

namespace core::audio {

/// Custom QIODevice streaming live uncompressed PCM audio from the microphone.
class MicrophoneIODevice : public QIODevice {
    Q_OBJECT

public:
    /// Constructs microphone I/O device.
    explicit MicrophoneIODevice(AudioFrameFormat config, QObject* parent = nullptr);

    /// Destructor stops recording and releases hardware.
    ~MicrophoneIODevice() override;

    /// Starts microphone capture.
    auto open(OpenMode mode) -> bool override;

    /// Closes the device and stops recording.
    void close() override;

    /// Returns true since microphone streams continuously.
    [[nodiscard]] auto isSequential() const -> bool override;

    /// Returns available unread bytes in buffer.
    [[nodiscard]] auto bytesAvailable() const -> qint64 override;

protected:
    /// Reads up to maxSize bytes from the internal PCM buffer.
    auto readData(char* data, qint64 maxSize) -> qint64 override;

    /// Writing is unsupported on microphone device.
    auto writeData(const char* data, qint64 maxSize) -> qint64 override;

private:
    /// Initializes QAudioSource with format.
    void initializeAudioSource();

    /// Handles incoming PCM audio chunk from capture device.
    void handleAudioChunk();

    AudioFrameFormat m_config{};
    QAudioSource* m_audioSource{nullptr};
    QIODevice* m_sourceDevice{nullptr};

    mutable std::mutex m_mutex{};
    QByteArray m_audioBuffer{};
};

} // namespace core::audio
