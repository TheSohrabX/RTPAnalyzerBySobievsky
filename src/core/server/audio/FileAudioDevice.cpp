#include "FileAudioDevice.h"

#include <algorithm>
#include <cstring>

#include <QFileInfo>
#include <QUrl>

namespace core::audio {

namespace {

constexpr int kBusPollIntervalMs = 100;

} // namespace

/// Constructs file audio reader device.
FileAudioDevice::FileAudioDevice(FileAudioConfig config, QObject* parent)
    : QIODevice{parent}, m_config{std::move(config)} {
    if (!gst_is_initialized()) {
        gst_init(nullptr, nullptr);
    }
}

/// Destructor stops pipeline and releases GStreamer resources.
FileAudioDevice::~FileAudioDevice() {
    FileAudioDevice::close();
}

/// Builds GStreamer uridecodebin/audioconvert pipeline.
auto FileAudioDevice::buildPipeline() -> bool {
    tearDownPipeline();
    const auto uri = QUrl::fromLocalFile(m_config.filePath).toString().toStdString();

    const std::string pipeDesc = "uridecodebin uri=\"" + uri +
                                 "\" ! audioconvert ! audioresample ! audio/x-raw,format=S16LE,rate=" +
                                 std::to_string(m_config.format.sampleRate) +
                                 ",channels=" + std::to_string(m_config.format.channelCount) +
                                 ",layout=interleaved ! appsink name=sink sync=true emit-signals=true "
                                 "max-buffers=8 drop=true";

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
void FileAudioDevice::tearDownPipeline() {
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
auto FileAudioDevice::open(OpenMode mode) -> bool {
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
    connect(m_busTimer.get(), &QTimer::timeout, this, &FileAudioDevice::pollBusMessages);
    m_busTimer->start(kBusPollIntervalMs);
    return QIODevice::open(mode);
}

/// Closes device and releases pipeline.
void FileAudioDevice::close() {
    tearDownPipeline();

    {
        std::lock_guard<std::mutex> lock{m_mutex};
        m_audioBuffer.clear();
    }

    QIODevice::close();
}

/// Sequential device representing a real-time stream.
auto FileAudioDevice::isSequential() const -> bool {
    return true;
}

/// Returns unread bytes available in buffer.
auto FileAudioDevice::bytesAvailable() const -> qint64 {
    std::lock_guard<std::mutex> lock{m_mutex};
    return static_cast<qint64>(m_audioBuffer.size()) + QIODevice::bytesAvailable();
}

/// Checks if device reached end of file.
auto FileAudioDevice::isEos() const noexcept -> bool {
    return m_eosReached;
}

/// Reads decoded PCM bytes from internal buffer.
auto FileAudioDevice::readData(char* data, qint64 maxSize) -> qint64 {
    std::lock_guard<std::mutex> lock{m_mutex};

    if (m_audioBuffer.isEmpty()) {
        return 0;
    }

    const auto bytesToRead = std::min(maxSize, static_cast<qint64>(m_audioBuffer.size()));
    std::memcpy(data, m_audioBuffer.constData(), static_cast<size_t>(bytesToRead));
    m_audioBuffer.remove(0, static_cast<qsizetype>(bytesToRead));
    return bytesToRead;
}

/// Writing is unsupported on file audio device.
auto FileAudioDevice::writeData(const char* data, qint64 maxSize) -> qint64 {
    Q_UNUSED(data);
    Q_UNUSED(maxSize);
    return -1;
}

/// Polls GStreamer bus for EOS messages to trigger seamless looping.
void FileAudioDevice::pollBusMessages() {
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
void FileAudioDevice::handleEndOfStream() {
    if (m_config.loop && m_pipeline) {
        const auto flags = static_cast<GstSeekFlags>(GST_SEEK_FLAG_FLUSH | GST_SEEK_FLAG_KEY_UNIT);
        gst_element_seek_simple(m_pipeline, GST_FORMAT_TIME, flags, 0);
        return;
    }

    m_eosReached = true;
}

/// GStreamer appsink callback trampoline.
auto FileAudioDevice::onNewSampleTrampoline(GstElement* sink, gpointer userData) -> GstFlowReturn {
    Q_UNUSED(sink);
    auto* self = static_cast<FileAudioDevice*>(userData);

    if (self) {
        self->onNewSample();
    }

    return GST_FLOW_OK;
}

/// Internal handler when a new sample is extracted from appsink.
void FileAudioDevice::onNewSample() {
    GstSample* sample{nullptr};
    g_signal_emit_by_name(m_sink, "pull-sample", &sample);

    if (!sample) {
        return;
    }

    GstBuffer* buffer = gst_sample_get_buffer(sample);
    GstMapInfo mapInfo{};

    if (buffer && gst_buffer_map(buffer, &mapInfo, GST_MAP_READ)) {
        {
            std::lock_guard<std::mutex> lock{m_mutex};
            const auto maxBuf = static_cast<qsizetype>(m_config.format.expectedFrameBytes() * 10);

            if (m_audioBuffer.size() >= maxBuf) {
                m_audioBuffer.clear();
            }

            m_audioBuffer.append(reinterpret_cast<const char*>(mapInfo.data), static_cast<qsizetype>(mapInfo.size));
        }

        gst_buffer_unmap(buffer, &mapInfo);
        emit readyRead();
    }

    gst_sample_unref(sample);
}

} // namespace core::audio
