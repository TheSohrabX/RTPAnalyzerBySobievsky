#pragma once

#include <cstdint>
#include <memory>
#include <mutex>
#include <string>

#include <QByteArray>
#include <QIODevice>
#include <QString>
#include <QTimer>

#include <gst/app/gstappsink.h>
#include <gst/gst.h>

#include "RawAudioFrame.h"

namespace core::audio {

/// Configuration for audio file decoding and playback.
struct FileAudioConfig {
    QString filePath{};
    AudioFrameFormat format{};
    bool loop{true};
};

/// Custom QIODevice streaming decoded PCM audio from a media file via GStreamer.
class FileAudioDevice : public QIODevice {
    Q_OBJECT

public:
    /// Constructs file audio reader device.
    explicit FileAudioDevice(FileAudioConfig config, QObject* parent = nullptr);

    /// Destructor stops pipeline and releases GStreamer resources.
    ~FileAudioDevice() override;

    /// Starts GStreamer pipeline and opens device for reading.
    auto open(OpenMode mode) -> bool override;

    /// Closes device and releases pipeline.
    void close() override;

    /// Sequential device representing a real-time stream.
    [[nodiscard]] auto isSequential() const -> bool override;

    /// Returns unread bytes available in buffer.
    [[nodiscard]] auto bytesAvailable() const -> qint64 override;

    /// Checks if device reached end of file.
    [[nodiscard]] auto isEos() const noexcept -> bool;

protected:
    /// Reads decoded PCM bytes from internal buffer.
    auto readData(char* data, qint64 maxSize) -> qint64 override;

    /// Writing is unsupported on file audio device.
    auto writeData(const char* data, qint64 maxSize) -> qint64 override;

private slots:
    /// Polls GStreamer bus for EOS messages to trigger seamless looping.
    void pollBusMessages();

private:
    /// Builds GStreamer uridecodebin/audioconvert pipeline.
    auto buildPipeline() -> bool;

    /// Tears down GStreamer pipeline and bus timer.
    void tearDownPipeline();

    /// Handles end-of-stream by seeking to start when looping is enabled.
    void handleEndOfStream();

    /// Internal handler when a new sample is extracted from appsink.
    void onNewSample();

    /// GStreamer appsink callback trampoline.
    static auto onNewSampleTrampoline(GstElement* sink, gpointer userData) -> GstFlowReturn;

    FileAudioConfig m_config{};
    GstElement* m_pipeline{nullptr};
    GstElement* m_sink{nullptr};
    std::unique_ptr<QTimer> m_busTimer{nullptr};

    mutable std::mutex m_mutex{};
    QByteArray m_audioBuffer{};
    bool m_eosReached{false};
};

} // namespace core::audio
