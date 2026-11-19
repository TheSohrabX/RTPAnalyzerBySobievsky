#include "FileAudioDevice.h"

#include <algorithm>
#include <QUrl>

namespace core::audio {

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

    const auto pipeDesc = std::string{"uridecodebin uri=\""} + uri +
                          "\" ! audioconvert ! audioresample ! "
                          "audio/x-raw,format=S16LE,rate=" +
                          std::to_string(m_config.format.sampleRate) +
                          ",channels=" + std::to_string(m_config.format.channelCount) +
                          ",layout=interleaved ! appsink name=sink emit-signals=true max-buffers=10 drop=true";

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
void FileAudioDevice::tearDownPipeline() {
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
auto FileAudioDevice::open(OpenMode mode) -> bool {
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

    if (buffer) {
        GstMapInfo mapInfo{};

        if (gst_buffer_map(buffer, &mapInfo, GST_MAP_READ)) {
            {
                std::lock_guard<std::mutex> lock{m_mutex};
                m_audioBuffer.append(reinterpret_cast<const char*>(mapInfo.data), static_cast<qsizetype>(mapInfo.size));
            }

            gst_buffer_unmap(buffer, &mapInfo);
            emit readyRead();
        }
    }

    gst_sample_unref(sample);
}

} // namespace core::audio
