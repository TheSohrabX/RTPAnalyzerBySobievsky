#include "MicrophoneIODevice.h"

namespace core::audio {

/// Constructs microphone I/O device.
MicrophoneIODevice::MicrophoneIODevice(AudioFrameFormat config, QObject* parent)
    : QIODevice(parent), m_config{config} {
    initializeAudioSource();
}

/// Destructor stops recording and releases hardware.
MicrophoneIODevice::~MicrophoneIODevice() {
    close();
}

/// Starts microphone capture.
auto MicrophoneIODevice::open(OpenMode mode) -> bool {
    if (mode != QIODevice::ReadOnly || !m_audioSource) {
        return false;
    }

    m_sourceDevice = m_audioSource->start();

    if (!m_sourceDevice) {
        return false;
    }

    connect(m_sourceDevice, &QIODevice::readyRead, this, &MicrophoneIODevice::handleAudioChunk);
    return QIODevice::open(mode);
}

/// Handles incoming PCM audio chunk from capture device.
void MicrophoneIODevice::handleAudioChunk() {
    const QByteArray chunk = m_sourceDevice->readAll();

    if (!chunk.isEmpty()) {
        {
            std::lock_guard<std::mutex> lock(m_mutex);
            const auto maxAllowed = static_cast<qsizetype>(m_config.expectedFrameBytes() * 15);

            if (m_audioBuffer.size() > maxAllowed) {
                m_audioBuffer.remove(0, m_audioBuffer.size() - maxAllowed);
            }

            m_audioBuffer.append(chunk);
        }

        emit readyRead();
    }
}

/// Closes the device and stops recording.
void MicrophoneIODevice::close() {
    if (m_audioSource) {
        m_audioSource->stop();
        m_sourceDevice = nullptr;
    }

    {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_audioBuffer.clear();
    }

    QIODevice::close();
}

/// Returns true since microphone streams continuously.
auto MicrophoneIODevice::isSequential() const -> bool {
    return true;
}

/// Returns available unread bytes in buffer.
auto MicrophoneIODevice::bytesAvailable() const -> qint64 {
    std::lock_guard<std::mutex> lock(m_mutex);
    return static_cast<qint64>(m_audioBuffer.size()) + QIODevice::bytesAvailable();
}

/// Reads up to maxSize bytes from the internal PCM buffer.
auto MicrophoneIODevice::readData(char* data, qint64 maxSize) -> qint64 {
    std::lock_guard<std::mutex> lock(m_mutex);

    if (m_audioBuffer.isEmpty()) {
        return 0;
    }

    const qint64 bytesToRead = std::min(maxSize, static_cast<qint64>(m_audioBuffer.size()));
    std::memcpy(data, m_audioBuffer.constData(), static_cast<size_t>(bytesToRead));
    m_audioBuffer.remove(0, static_cast<qsizetype>(bytesToRead));

    return bytesToRead;
}

/// Writing is unsupported on microphone device.
auto MicrophoneIODevice::writeData(const char*, qint64) -> qint64 {
    return -1;
}

/// Initializes QAudioSource with format.
void MicrophoneIODevice::initializeAudioSource() {
    const auto defaultAudioInput = QMediaDevices::defaultAudioInput();

    if (defaultAudioInput.isNull()) {
        return;
    }

    QAudioFormat format;
    format.setSampleRate(static_cast<int>(m_config.sampleRate));
    format.setChannelCount(static_cast<int>(m_config.channelCount));
    format.setSampleFormat(QAudioFormat::Int16);
    m_audioSource = new QAudioSource(defaultAudioInput, format, this);
    m_audioSource->setBufferSize(static_cast<qsizetype>(m_config.expectedFrameBytes() * 10));
}

} // namespace core::audio
