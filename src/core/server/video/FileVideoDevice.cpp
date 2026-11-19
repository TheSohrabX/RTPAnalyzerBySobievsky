#include "FileVideoDevice.h"

#include <algorithm>
#include <QUrl>

namespace core::video {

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

/// Builds GStreamer uridecodebin/videoconvert pipeline.
auto FileVideoDevice::buildPipeline() -> bool {
    tearDownPipeline();

    const auto uri = QUrl::fromLocalFile(m_config.filePath).toString().toStdString();

    const auto pipeDesc = std::string{"uridecodebin uri=\""} + uri +
                          "\" ! videoconvert ! videoscale ! "
                          "video/x-raw,format=RGB,width=" +
                          std::to_string(m_config.width) +
                          ",height=" + std::to_string(m_config.height) +
                          ",framerate=" + std::to_string(m_config.frameRate) +
                          "/1 ! appsink name=sink emit-signals=true max-buffers=5 drop=true";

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

/// Tears down GStreamer pipeline.
void FileVideoDevice::tearDownPipeline() {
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

/// Starts GStreamer pipeline and opens device for reading.
auto FileVideoDevice::open(OpenMode mode) -> bool {
    if (mode != ReadOnly) {
        return false;
    }

    if (!buildPipeline()) {
        return false;
    }

    const auto stateRet = gst_element_set_state(m_pipeline, GST_STATE_PLAYING);

    if (stateRet == GST_STATE_CHANGE_FAILURE) {
        tearDownPipeline();

        return false;
    }

    m_eosReached = false;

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

/// Sequential device representing a real-time stream.
auto FileVideoDevice::isSequential() const -> bool {
    return true;
}

/// Returns unread bytes available in buffer.
auto FileVideoDevice::bytesAvailable() const -> qint64 {
    std::lock_guard<std::mutex> lock{m_mutex};

    return static_cast<qint64>(m_frameBuffer.size()) + QIODevice::bytesAvailable();
}

/// Checks if device reached end of file and not looping.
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

    GstBuffer* buffer = gst_sample_get_buffer(sample);

    if (buffer) {
        GstMapInfo mapInfo{};

        if (gst_buffer_map(buffer, &mapInfo, GST_MAP_READ)) {
            {
                std::lock_guard<std::mutex> lock{m_mutex};
                m_frameBuffer.append(reinterpret_cast<const char*>(mapInfo.data), static_cast<qsizetype>(mapInfo.size));
            }

            gst_buffer_unmap(buffer, &mapInfo);
            emit readyRead();
        }
    }

    gst_sample_unref(sample);
}

} // namespace core::video
