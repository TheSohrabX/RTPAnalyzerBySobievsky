#pragma once

#include <cstdint>
#include <mutex>
#include <string>

#include <QByteArray>
#include <QIODevice>
#include <QString>

#include <gst/gst.h>
#include <gst/app/gstappsink.h>

#include "RawVideoFrame.h"

namespace core::video {

/// Configuration for file video decoding and playback rate.
struct FileVideoConfig {
    QString filePath{};
    int width{640};
    int height{480};
    int frameRate{30};
    bool loop{true};

    constexpr std::size_t
    expectedFrameBytes(std::size_t layerCount = 3) const noexcept
    {
        return static_cast<std::size_t>(width) * height * layerCount;
    }
};

/// Custom QIODevice that streams decoded uncompressed RGB frames from a video file via GStreamer.
class FileVideoDevice : public QIODevice {
    Q_OBJECT

public:
    /// Constructs file video reader device.
    explicit FileVideoDevice(FileVideoConfig config, QObject* parent = nullptr);

    /// Destructor stops pipeline and releases GStreamer resources.
    ~FileVideoDevice() override;

    /// Starts GStreamer pipeline and opens device for reading.
    auto open(OpenMode mode) -> bool override;

    /// Closes device and releases pipeline.
    void close() override;

    /// Sequential device representing a real-time stream.
    [[nodiscard]] auto isSequential() const -> bool override;

    /// Returns unread bytes available in buffer.
    [[nodiscard]] auto bytesAvailable() const -> qint64 override;

    /// Checks if device reached end of file and not looping.
    [[nodiscard]] auto isEos() const noexcept -> bool;

protected:
    /// Reads decoded RGB bytes from internal buffer.
    auto readData(char* data, qint64 maxSize) -> qint64 override;

    /// Writing is unsupported on file video device.
    auto writeData(const char* data, qint64 maxSize) -> qint64 override;

private:
    /// Builds GStreamer uridecodebin/videoconvert pipeline.
    auto buildPipeline() -> bool;

    /// Tears down GStreamer pipeline.
    void tearDownPipeline();

    /// Internal handler when a new sample is extracted from appsink.
    void onNewSample();

    /// GStreamer appsink callback trampoline.
    static auto onNewSampleTrampoline(GstElement* sink, gpointer userData) -> GstFlowReturn;

    FileVideoConfig m_config{};
    GstElement* m_pipeline{nullptr};
    GstElement* m_sink{nullptr};

    mutable std::mutex m_mutex{};
    QByteArray m_frameBuffer{};
    bool m_eosReached{false};
};

} // namespace core::video
