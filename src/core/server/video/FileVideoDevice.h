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

#include "RawVideoFrame.h"

namespace core::video {

/// Configuration for file video decoding and playback rate.
struct FileVideoConfig {
    QString filePath{};
    int width{640};
    int height{480};
    int frameRate{30};
    bool loop{true};

    /// Computes byte size of one uncompressed RGB frame.
    [[nodiscard]] constexpr auto expectedFrameBytes(std::size_t layerCount = 3) const noexcept -> std::size_t {
        return static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * layerCount;
    }
};

/// Custom QIODevice streaming decoded RGB frames from a video file via GStreamer.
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

    /// Returns true since file stream behaves sequentially in real time.
    [[nodiscard]] auto isSequential() const -> bool override;

    /// Returns unread bytes available in buffer.
    [[nodiscard]] auto bytesAvailable() const -> qint64 override;

    /// Checks if device reached end of file and is not looping.
    [[nodiscard]] auto isEos() const noexcept -> bool;

protected:
    /// Reads decoded RGB bytes from internal buffer.
    auto readData(char* data, qint64 maxSize) -> qint64 override;

    /// Writing is unsupported on file video device.
    auto writeData(const char* data, qint64 maxSize) -> qint64 override;

private slots:
    /// Polls GStreamer bus for EOS messages to trigger seamless looping.
    void pollBusMessages();

private:
    /// Builds GStreamer uridecodebin/videoconvert/videorate pipeline.
    auto buildPipeline() -> bool;

    /// Tears down GStreamer pipeline and bus timer.
    void tearDownPipeline();

    /// Handles end-of-stream by seeking to start when looping is enabled.
    void handleEndOfStream();

    /// Internal handler when a new sample is extracted from appsink.
    void onNewSample();

    /// GStreamer appsink callback trampoline.
    static auto onNewSampleTrampoline(GstElement* sink, gpointer userData) -> GstFlowReturn;

    FileVideoConfig m_config{};
    GstElement* m_pipeline{nullptr};
    GstElement* m_sink{nullptr};
    std::unique_ptr<QTimer> m_busTimer{nullptr};

    mutable std::mutex m_mutex{};
    QByteArray m_frameBuffer{};
    bool m_eosReached{false};
};

} // namespace core::video
