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

/// Sets the input resolution.
void CameraIODevice::setResolution(int width, int height) {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_config.width = width;
    m_config.height = height;
    m_frameBuffer.clear();
}

/// Sets the input frame rate.
void CameraIODevice::setFrameRate(int frameRate) {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_config.frameRate = frameRate;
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
    QImage img = cloneFrame.toImage().convertToFormat(QImage::Format_RGB888);

    if (img.isNull()) {
        return;
    }

    storeLatestFrame(img);
    emit readyRead();
}

/// Stores the latest complete raw frame in the buffer.
void CameraIODevice::storeLatestFrame(const QImage& img) {
    const bool needsScale = (img.width() != m_config.width || img.height() != m_config.height);
    const QImage scaled = needsScale
                              ? img.scaled(m_config.width, m_config.height, Qt::IgnoreAspectRatio, Qt::FastTransformation)
                              : img;

    std::lock_guard<std::mutex> lock(m_mutex);
    m_frameBuffer.clear();

    for (int y = 0; y < scaled.height(); ++y) {
        m_frameBuffer.append(reinterpret_cast<const char*>(scaled.constScanLine(y)), m_config.width * 3);
    }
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

/// Restarts the active camera session if currently open.
void CameraIODevice::reconfigureCamera() {
    if (!m_camera) {
        return;
    }

    const bool wasActive = m_camera->isActive();
    m_camera->stop();

    if (wasActive) {
        m_camera->start();
    }
}

} // namespace core::video
