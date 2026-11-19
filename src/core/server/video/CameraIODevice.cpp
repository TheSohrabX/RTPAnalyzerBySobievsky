#include "CameraIODevice.h"

#include <QMediaDevices>

namespace core::video {

/// Constructs camera I/O device.
CameraIODevice::CameraIODevice(CameraDeviceConfig config, QObject* parent)
    : QIODevice(parent), m_config{config} {
    initializeCamera();
}

/// Destructor stops capture session and releases hardware.
CameraIODevice::~CameraIODevice() {
    close();
}

/// Starts camera capture and opens the device for reading.
auto CameraIODevice::open(OpenMode mode) -> bool {
    if (mode != QIODevice::ReadOnly) {
        return false;
    }

    if (m_camera) {
        m_camera->start();
    }

    return QIODevice::open(mode);
}

/// Closes the device and stops the camera.
void CameraIODevice::close() {
    if (m_camera) {
        m_camera->stop();
    }

    {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_frameBuffer.clear();
    }

    QIODevice::close();
}

/// Returns true since camera streams indefinitely.
auto CameraIODevice::isSequential() const -> bool {
    return true;
}

/// Returns available unread bytes in buffer.
auto CameraIODevice::bytesAvailable() const -> qint64 {
    std::lock_guard<std::mutex> lock(m_mutex);
    return static_cast<qint64>(m_frameBuffer.size()) + QIODevice::bytesAvailable();
}

/// Reads up to maxSize bytes from the internal frame buffer.
auto CameraIODevice::readData(char* data, qint64 maxSize) -> qint64 {
    std::lock_guard<std::mutex> lock(m_mutex);

    if (m_frameBuffer.isEmpty()) {
        return 0;
    }

    const qint64 bytesToRead = std::min(maxSize, static_cast<qint64>(m_frameBuffer.size()));
    std::memcpy(data, m_frameBuffer.constData(), static_cast<size_t>(bytesToRead));
    m_frameBuffer.remove(0, static_cast<qsizetype>(bytesToRead));

    return bytesToRead;
}

/// Writing is unsupported on camera input device.
auto CameraIODevice::writeData(const char*, qint64) -> qint64 {
    return -1;
}

/// Slot invoked when a new frame is delivered by QVideoSink.
void CameraIODevice::onVideoFrameChanged(const QVideoFrame& frame) {
    if (!frame.isValid()) {
        return;
    }

    QVideoFrame cloneFrame = frame;
    QImage image = cloneFrame.toImage().convertToFormat(QImage::Format_RGB888);

    if (image.isNull()) {
        return;
    }

    if (image.width() != m_config.width || image.height() != m_config.height) {
        image = image.scaled(m_config.width, m_config.height, Qt::IgnoreAspectRatio, Qt::FastTransformation);
    }

    const auto frameBytes = static_cast<qsizetype>(image.sizeInBytes());

    {
        std::lock_guard<std::mutex> lock(m_mutex);

        // Keep buffer bounded to at most 2 frames to eliminate latency drift
        if (m_frameBuffer.size() > frameBytes * 2) {
            m_frameBuffer.clear();
        }

        m_frameBuffer.append(reinterpret_cast<const char*>(image.constBits()), frameBytes);
    }

    emit readyRead();
}

/// Configures QCamera and formats.
void CameraIODevice::initializeCamera() {
    const auto defaultCamera = QMediaDevices::defaultVideoInput();
    m_camera = new QCamera(defaultCamera, this);
    m_session = new QMediaCaptureSession(this);
    m_videoSink = new QVideoSink(this);

    m_session->setCamera(m_camera);
    m_session->setVideoSink(m_videoSink);

    connect(m_videoSink, &QVideoSink::videoFrameChanged, this, &CameraIODevice::onVideoFrameChanged);
}

} // namespace core::video
