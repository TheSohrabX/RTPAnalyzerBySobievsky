#pragma once

#include <cstdint>
#include <mutex>

#include <QByteArray>
#include <QCamera>
#include <QCameraDevice>
#include <QIODevice>
#include <QImage>
#include <QMediaCaptureSession>
#include <QVideoSink>
#include <QVideoFrame>

namespace core::video {

/// Configuration for camera resolution and frame rate.
struct CameraDeviceConfig {
    int width{640};
    int height{480};
    int frameRate {30};

    constexpr std::size_t
    expectedFrameBytes(std::size_t layerCount = 3) const noexcept
    {
        return width * height * layerCount;
    }
};

/// Custom QIODevice that streams uncompressed RGB frames from a physical camera.
class CameraIODevice : public QIODevice {
    Q_OBJECT

public:
    /// Constructs camera I/O device.
    explicit CameraIODevice(CameraDeviceConfig config, QObject* parent = nullptr);

    /// Destructor stops capture session and releases hardware.
    ~CameraIODevice() override;

    /// Starts camera capture and opens the device for reading.
    auto open(OpenMode mode) -> bool override;

    /// Closes the device and stops the camera.
    void close() override;

    /// Returns true since camera streams indefinitely.
    [[nodiscard]] auto isSequential() const -> bool override;

    /// Returns available unread bytes in buffer.
    [[nodiscard]] auto bytesAvailable() const -> qint64 override;

    /// Sets the input resolution
    void               setResolution(int width, int height);

    /// Sets the input frame rate
    void               setFrameRate(int frameRate);

protected:
    /// Reads up to maxSize bytes from the internal frame buffer.
    auto readData(char* data, qint64 maxSize) -> qint64 override;

    /// Writing is unsupported on camera input device.
    auto writeData(const char* data, qint64 maxSize) -> qint64 override;

private slots:
    /// Slot invoked when a new frame is delivered by QVideoSink.
    void onVideoFrameChanged(const QVideoFrame& frame);

private:
    /// Configures QCamera and formats.
    void initializeCamera();

    /// Re-Configures the camera with new resolution and frame rate.
    void                  reconfigureCamera();

    /// Stores the latest complete raw frame in the buffer.
    void storeLatestFrame(const QImage& img);

    CameraDeviceConfig m_config{};
    QCamera* m_camera{nullptr};
    QMediaCaptureSession* m_session{nullptr};
    QVideoSink* m_videoSink{nullptr};

    mutable std::mutex m_mutex{};
    QByteArray m_frameBuffer{};
};

} // namespace core::video
