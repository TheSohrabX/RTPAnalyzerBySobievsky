#include "FileVideoDevice.h"

#include <algorithm>
#include <cstring>

#include <QFileInfo>
#include <QUrl>
#include <gst/video/video.h>

namespace core::video {

namespace {

constexpr int kBusPollIntervalMs = 100;

/// Copies tightly packed RGB24 rows from a mapped GStreamer video buffer.
void appendPackedRgbRows(QByteArray& dest, GstSample* sample, int width, int height) {
    GstCaps* caps = gst_sample_get_caps(sample);
    GstBuffer* buffer = gst_sample_get_buffer(sample);
    GstVideoInfo info{};
    GstMapInfo map{};

    if (!caps || !buffer || !gst_video_info_from_caps(&info, caps) || !gst_buffer_map(buffer, &map, GST_MAP_READ)) {
        return;
    }

    const int rowBytes = width * 3;
    const size_t stride = static_cast<size_t>(GST_VIDEO_INFO_PLANE_STRIDE(&info, 0));

    for (int y = 0; y < height; ++y) {
        dest.append(reinterpret_cast<const char*>(map.data + (static_cast<size_t>(y) * stride)), rowBytes);
    }

    gst_buffer_unmap(buffer, &map);
}

} // namespace

/// Constructs file video reader device.
FileVideoDevice::FileVideoDevice(FileVideoConfig config, QObject* parent)
    : QIODevice{parent}, m_config{std::move(config)} {
    if (!gst_is_initialized()) {
        gst_init(nullptr, nullptr);
    }
}

/// Destructor stops pipeline and releases GStreamer resources.
FileVideoDevice::~FileVideoDevice() {
    FileVideoDevice::close();
}

/// Builds GStreamer uridecodebin/videoconvert/videoscale pipeline without videorate stall.
auto FileVideoDevice::buildPipeline() -> bool {
    tearDownPipeline();
    const auto uri = QUrl::fromLocalFile(m_config.filePath).toString().toStdString();

    const std::string pipeDesc = "uridecodebin uri=\"" + uri +
                                 "\" ! videoconvert ! videoscale add-borders=true ! video/x-raw,format=RGB,width=" +
                                 std::to_string(m_config.width) + ",height=" + std::to_string(m_config.height) +
                                 ",pixel-aspect-ratio=1/1 ! appsink name=sink sync=true emit-signals=true "
                                 "max-buffers=3 drop=true";

    GError* error{nullptr};
    m_pipeline = gst_parse_launch(pipeDesc.c_str(), &error);

    if (!m_pipeline || error) {
        if (error) {
            g_error_free(error);
        }

        return false;
    }

    m_sink = gst_bin_get_by_name(GST_BIN(m_pipeline), "sink");

    if (!m_sink) {
        tearDownPipeline();
        return false;
    }

    g_signal_connect(m_sink, "new-sample", G_CALLBACK(onNewSampleTrampoline), this);
    return true;
}

/// Tears down GStreamer pipeline and bus timer.
void FileVideoDevice::tearDownPipeline() {
    if (m_busTimer) {
        m_busTimer->stop();
        m_busTimer.reset();
    }

    if (m_pipeline) {
        gst_element_set_state(m_pipeline, GST_STATE_NULL);
        gst_object_unref(m_pipeline);
        m_pipeline = nullptr;
    }

    if (m_sink) {
        gst_object_unref(m_sink);
        m_sink = nullptr;
    }
}

/// Validates file path, starts GStreamer pipeline, and opens device for reading.
auto FileVideoDevice::open(OpenMode mode) -> bool {
    const QFileInfo fileInfo{m_config.filePath};

    if (mode != ReadOnly || m_config.filePath.isEmpty() || !fileInfo.exists() || !fileInfo.isFile()) {
        return false;
    }

    if (!buildPipeline()) {
        return false;
    }

    if (gst_element_set_state(m_pipeline, GST_STATE_PLAYING) == GST_STATE_CHANGE_FAILURE) {
        tearDownPipeline();
        return false;
    }

    m_eosReached = false;
    m_busTimer = std::make_unique<QTimer>(this);
    connect(m_busTimer.get(), &QTimer::timeout, this, &FileVideoDevice::pollBusMessages);
    m_busTimer->start(kBusPollIntervalMs);
    return QIODevice::open(mode);
}

/// Closes device and releases pipeline.
void FileVideoDevice::close() {
    tearDownPipeline();

    {
        std::lock_guard<std::mutex> lock{m_mutex};
        m_frameBuffer.clear();
    }

    QIODevice::close();
}

/// Returns true since file stream behaves sequentially in real time.
auto FileVideoDevice::isSequential() const -> bool {
    return true;
}

/// Returns unread bytes available in buffer.
auto FileVideoDevice::bytesAvailable() const -> qint64 {
    std::lock_guard<std::mutex> lock{m_mutex};
    return static_cast<qint64>(m_frameBuffer.size()) + QIODevice::bytesAvailable();
}

/// Checks if device reached end of file and is not looping.
auto FileVideoDevice::isEos() const noexcept -> bool {
    return m_eosReached;
}

/// Reads decoded RGB bytes from internal buffer.
auto FileVideoDevice::readData(char* data, qint64 maxSize) -> qint64 {
    std::lock_guard<std::mutex> lock{m_mutex};

    if (m_frameBuffer.isEmpty()) {
        return 0;
    }

    const auto bytesToRead = std::min(maxSize, static_cast<qint64>(m_frameBuffer.size()));
    std::memcpy(data, m_frameBuffer.constData(), static_cast<size_t>(bytesToRead));
    m_frameBuffer.remove(0, static_cast<qsizetype>(bytesToRead));
    return bytesToRead;
}

/// Writing is unsupported on file video device.
auto FileVideoDevice::writeData(const char* data, qint64 maxSize) -> qint64 {
    Q_UNUSED(data);
    Q_UNUSED(maxSize);
    return -1;
}

/// Polls GStreamer bus for EOS messages to trigger seamless looping.
void FileVideoDevice::pollBusMessages() {
    if (!m_pipeline) {
        return;
    }

    GstBus* bus = gst_element_get_bus(m_pipeline);

    if (!bus) {
        return;
    }

    GstMessage* msg = gst_bus_pop_filtered(bus, static_cast<GstMessageType>(GST_MESSAGE_EOS | GST_MESSAGE_ERROR));

    if (msg) {
        if (GST_MESSAGE_TYPE(msg) == GST_MESSAGE_EOS) {
            handleEndOfStream();
        }

        gst_message_unref(msg);
    }

    gst_object_unref(bus);
}

/// Handles end-of-stream by seeking to start when looping is enabled.
void FileVideoDevice::handleEndOfStream() {
    if (m_config.loop && m_pipeline) {
        const auto flags = static_cast<GstSeekFlags>(GST_SEEK_FLAG_FLUSH | GST_SEEK_FLAG_KEY_UNIT);
        gst_element_seek_simple(m_pipeline, GST_FORMAT_TIME, flags, 0);
        return;
    }

    m_eosReached = true;
}

/// GStreamer appsink callback trampoline.
auto FileVideoDevice::onNewSampleTrampoline(GstElement* sink, gpointer userData) -> GstFlowReturn {
    Q_UNUSED(sink);
    auto* self = static_cast<FileVideoDevice*>(userData);

    if (self) {
        self->onNewSample();
    }

    return GST_FLOW_OK;
}

/// Internal handler when a new sample is extracted from appsink.
void FileVideoDevice::onNewSample() {
    GstSample* sample{nullptr};
    g_signal_emit_by_name(m_sink, "pull-sample", &sample);

    if (!sample) {
        return;
    }

    {
        std::lock_guard<std::mutex> lock{m_mutex};
        const auto maxBuf = static_cast<qsizetype>(m_config.expectedFrameBytes() * 2);

        if (m_frameBuffer.size() >= maxBuf) {
            m_frameBuffer.clear();
        }

        appendPackedRgbRows(m_frameBuffer, sample, m_config.width, m_config.height);
    }

    gst_sample_unref(sample);
    emit readyRead();
}

} // namespace core::video
