#include "CameraIODevice.h"

#include <cmath>

#include <QCameraFormat>
#include <QMediaDevices>

namespace core::video {

namespace {

/// Scores a QCameraFormat to prefer >= 30 fps and crisp 720p/1080p hardware capture.
auto scoreCameraFormat(const QCameraFormat& fmt, const CameraDeviceConfig& cfg) noexcept -> double {
    const int prefW = std::max(cfg.width, 1280);
    const int prefH = std::max(cfg.height, 720);
    const double fpsBonus = (fmt.maxFrameRate() >= static_cast<float>(cfg.frameRate)) ? 10'000.0 : 0.0;
    const double fpsScore = static_cast<double>(fmt.maxFrameRate()) * 100.0;
    const double resDiff = std::abs(fmt.resolution().width() - prefW) +
                           std::abs(fmt.resolution().height() - prefH);

    return fpsBonus + fpsScore - (resDiff * 0.25);
}

/// Selects the highest-framerate camera format best matching configured dimensions.
auto selectPreferredCameraFormat(const QCameraDevice& device, const CameraDeviceConfig& cfg) -> QCameraFormat {
    const auto formats = device.videoFormats();
    QCameraFormat best{};
    double bestScore = -1e9;

    for (const auto& fmt : formats) {
        const double score = scoreCameraFormat(fmt, cfg);

        if (score > bestScore) {
            bestScore = score;
            best = fmt;
        }
    }

    return best;
}

/// Scales and center-crops frame to target dimensions without aspect distortion.
auto fitImagePreservingAspect(const QImage& img, int targetW, int targetH) -> QImage {
    if (img.width() == targetW && img.height() == targetH) {
        return img;
    }

    const QImage expanded = img.scaled(targetW, targetH, Qt::KeepAspectRatioByExpanding, Qt::FastTransformation);
    const int offsetX = (expanded.width() - targetW) / 2;
    const int offsetY = (expanded.height() - targetH) / 2;
    return expanded.copy(offsetX, offsetY, targetW, targetH);
}

} // namespace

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
    if (mode != QIODevice::ReadOnly || !m_camera) {
        return false;
    }

    m_camera->start();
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
        m_pendingFrame = {};
        m_hasPendingFrame = false;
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

    const qint64 buffered = !m_frameBuffer.isEmpty()
                                ? static_cast<qint64>(m_frameBuffer.size())
                                : (m_hasPendingFrame ? static_cast<qint64>(m_config.expectedFrameBytes(3)) : 0);

    return buffered + QIODevice::bytesAvailable();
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
    {
        std::lock_guard<std::mutex> lock(m_mutex);

        if (!m_frameBuffer.isEmpty()) {
            const qint64 bytesToRead = std::min(maxSize, static_cast<qint64>(m_frameBuffer.size()));
            std::memcpy(data, m_frameBuffer.constData(), static_cast<size_t>(bytesToRead));
            m_frameBuffer.remove(0, static_cast<qsizetype>(bytesToRead));
            return bytesToRead;
        }
    }

    return materializePendingFrame(data, maxSize);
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

    {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_pendingFrame = frame;
        m_hasPendingFrame = true;
    }

    emit readyRead();
}

/// Copies packed RGB888 rows from an image into a contiguous byte buffer.
void CameraIODevice::copyRgbRows(const QImage& rgb, char* dest) noexcept {
    const int rowBytes = rgb.width() * 3;

    for (int y = 0; y < rgb.height(); ++y) {
        std::memcpy(dest + (static_cast<size_t>(y) * static_cast<size_t>(rowBytes)), rgb.constScanLine(y),
                    static_cast<size_t>(rowBytes));
    }
}

/// Extracts pending frame and target dimensions under mutex.
auto CameraIODevice::takePendingFrame(int& targetW, int& targetH) -> QVideoFrame {
    std::lock_guard<std::mutex> lock(m_mutex);

    if (!m_hasPendingFrame) {
        return {};
    }

    QVideoFrame pending = std::move(m_pendingFrame);
    m_hasPendingFrame = false;
    targetW = m_config.width;
    targetH = m_config.height;
    return pending;
}

/// Converts and fits a pending QVideoFrame into target RGB888 dimensions.
auto CameraIODevice::materializePendingFrame(char* data, qint64 maxSize) -> qint64 {
    int targetW{0};
    int targetH{0};
    const QVideoFrame pending = takePendingFrame(targetW, targetH);

    if (!pending.isValid()) {
        return 0;
    }

    const QImage raw = pending.toImage();

    if (raw.isNull()) {
        return 0;
    }

    const QImage rgb = fitImagePreservingAspect(raw, targetW, targetH).convertToFormat(QImage::Format_RGB888);
    return writeRgbImage(rgb, data, maxSize);
}

/// Copies a packed RGB888 image into caller buffer, buffering any remainder.
auto CameraIODevice::writeRgbImage(const QImage& rgb, char* data, qint64 maxSize) -> qint64 {
    const qint64 frameBytes = static_cast<qint64>(rgb.width()) * static_cast<qint64>(rgb.height()) * 3;

    if (maxSize >= frameBytes) {
        copyRgbRows(rgb, data);
        return frameBytes;
    }

    std::lock_guard<std::mutex> lock(m_mutex);
    m_frameBuffer.resize(static_cast<qsizetype>(frameBytes));
    copyRgbRows(rgb, m_frameBuffer.data());
    const qint64 bytesToRead = std::min(maxSize, frameBytes);
    std::memcpy(data, m_frameBuffer.constData(), static_cast<size_t>(bytesToRead));
    m_frameBuffer.remove(0, static_cast<qsizetype>(bytesToRead));
    return bytesToRead;
}

/// Configures QCamera and formats.
void CameraIODevice::initializeCamera() {
    const auto defaultCamera = QMediaDevices::defaultVideoInput();

    if (defaultCamera.isNull()) {
        return;
    }

    m_camera = new QCamera(defaultCamera, this);
    const QCameraFormat bestFormat = selectPreferredCameraFormat(defaultCamera, m_config);

    if (!bestFormat.isNull()) {
        m_camera->setCameraFormat(bestFormat);
    }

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
