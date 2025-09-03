#include "frame_parser/UniversalFrameParser.h"
#include <QSerialPortInfo>
#include <QLoggingCategory>
#include <QThread>
#include <QFileInfo>

Q_LOGGING_CATEGORY(canopyFrameParser, "canopy.frameparser")

namespace canopy {

UniversalFrameParser::UniversalFrameParser(
    const QString& device_path,
    uint32_t timeout_ms,
    QObject* parent)
    : QObject(parent)
    , serial_port_(std::make_unique<QSerialPort>(device_path, this))
    , timeout_timer_(std::make_unique<QTimer>(this))
    , read_timeout_ms_(timeout_ms)
    , state_(FrameParserState::IDLE)
    , expected_payload_length_(0)
    , received_crc_(0)
{
    // Configure serial port
    serial_port_->setBaudRate(QSerialPort::Baud115200);
    serial_port_->setDataBits(QSerialPort::Data8);
    serial_port_->setParity(QSerialPort::NoParity);
    serial_port_->setStopBits(QSerialPort::OneStop);
    serial_port_->setFlowControl(QSerialPort::NoFlowControl);
    
    // Configure timeout timer
    timeout_timer_->setSingleShot(true);
    connect(timeout_timer_.get(), &QTimer::timeout, this, &UniversalFrameParser::onTimeout);
    
    // Connect serial port signals
    connect(serial_port_.get(), &QSerialPort::readyRead, this, &UniversalFrameParser::onReadyRead);
    connect(serial_port_.get(), &QSerialPort::errorOccurred, this, [this](QSerialPort::SerialPortError error) {
        qCWarning(canopyFrameParser) << "Serial port error:" << error;
        emit parseError(FrameError(FrameError::SERIAL_ERROR, 
            QString("Serial port error: %1").arg(static_cast<int>(error))));
    });
    
    qCInfo(canopyFrameParser) << "Frame parser initialized for device:" << device_path;
}

std::expected<ParseResult, FrameError> UniversalFrameParser::parseFrame() {
    if (!serial_port_->isOpen()) {
        if (!serial_port_->open(QIODevice::ReadWrite)) {
            return std::unexpected(FrameError(FrameError::SERIAL_ERROR, 
                QString("Failed to open serial port: %1").arg(serial_port_->errorString())));
        }
    }
    
    resetParser();
    timeout_timer_->start(read_timeout_ms_);
    
    return parseFrameInternal();
}

std::expected<ParseResult, FrameError> UniversalFrameParser::parseFrameWithRetry(int max_attempts) {
    for (int attempt = 1; attempt <= max_attempts; ++attempt) {
        auto result = parseFrame();
        if (result.has_value()) {
            qCInfo(canopyFrameParser) << "Frame parsed successfully on attempt" << attempt;
            return result;
        }
        
        qCWarning(canopyFrameParser) << "Parse attempt" << attempt << "failed:" << result.error().message;
        
        if (attempt < max_attempts) {
            // Reset and try again
            resetParser();
            QThread::msleep(100);  // Brief delay before retry
        }
    }
    
    return std::unexpected(FrameError(FrameError::TIMEOUT, 
        QString("Frame parsing failed after %1 attempts").arg(max_attempts)));
}

bool UniversalFrameParser::isReady() const {
    return serial_port_ && serial_port_->isOpen();
}

void UniversalFrameParser::resetParser() {
    state_ = FrameParserState::IDLE;
    buffer_.clear();
    payload_buffer_.clear();
    expected_payload_length_ = 0;
    received_crc_ = 0;
    
    if (timeout_timer_->isActive()) {
        timeout_timer_->stop();
    }
}

uint16_t UniversalFrameParser::calculateCrc16Ccitt(const std::vector<uint8_t>& data) {
    uint16_t crc = CRC16_CCITT_INIT;
    
    for (uint8_t byte : data) {
        crc ^= (static_cast<uint16_t>(byte) << 8);
        for (int i = 0; i < 8; ++i) {
            if (crc & 0x8000) {
                crc = (crc << 1) ^ CRC16_CCITT_POLY;
            } else {
                crc <<= 1;
            }
        }
    }
    
    return crc;
}

void UniversalFrameParser::onReadyRead() {
    QByteArray new_data = serial_port_->readAll();
    if (!new_data.isEmpty()) {
        // Convert QByteArray to std::vector<uint8_t>
        buffer_.reserve(buffer_.size() + new_data.size());
        for (char byte : new_data) {
            buffer_.push_back(static_cast<uint8_t>(byte));
        }
        
        emit parseProgress(state_, buffer_.size());
        qCDebug(canopyFrameParser) << "Received" << new_data.size() << "bytes, buffer size:" << buffer_.size();
    }
}

void UniversalFrameParser::onTimeout() {
    qCWarning(canopyFrameParser) << "Frame parsing timeout in state:" << static_cast<int>(state_);
    emit parseError(FrameError(FrameError::TIMEOUT, 
        QString("Timeout waiting for frame data in state %1").arg(static_cast<int>(state_))));
}

std::optional<std::vector<uint8_t>> UniversalFrameParser::readWithTimeout(size_t num_bytes) {
    // For CANOPY-1.1.1: Simplified implementation
    // This will be enhanced in CANOPY-1.1.2 with actual Oracle protocol integration
    
    std::vector<uint8_t> result;
    auto start_time = std::chrono::steady_clock::now();
    auto timeout_duration = std::chrono::milliseconds(read_timeout_ms_);
    
    while (result.size() < num_bytes) {
        auto elapsed = std::chrono::steady_clock::now() - start_time;
        if (elapsed >= timeout_duration) {
            qCWarning(canopyFrameParser) << "Read timeout after" << elapsed.count() << "ms";
            return std::nullopt;
        }
        
        if (buffer_.size() > result.size()) {
            result.push_back(buffer_[result.size()]);
        } else {
            QThread::msleep(10);  // Brief wait for more data
        }
    }
    
    return result;
}

bool UniversalFrameParser::findFrameStart(std::vector<uint8_t>& discarded_bytes) {
    discarded_bytes.clear();
    
    for (size_t i = 0; i < buffer_.size(); ++i) {
        if (buffer_[i] == FRAME_START) {
            // Found start byte, move any preceding bytes to discarded
            discarded_bytes.assign(buffer_.begin(), buffer_.begin() + i);
            buffer_.erase(buffer_.begin(), buffer_.begin() + i);
            return true;
        }
    }
    
    // No start byte found, all data is discarded
    discarded_bytes = std::move(buffer_);
    buffer_.clear();
    return false;
}

std::expected<ParseResult, FrameError> UniversalFrameParser::parseFrameInternal() {
    // For CANOPY-1.1.1: Stub implementation that simulates frame parsing
    // This will be replaced with actual Oracle protocol implementation in CANOPY-1.1.2
    
    qCInfo(canopyFrameParser) << "Parsing frame (stub implementation)";
    
    // Simulate frame parsing delay
    QThread::msleep(100);
    
    // Create a mock parsed result
    std::vector<uint8_t> mock_payload = {0x01, 0x02, 0x03, 0x04};  // Mock handshake response
    
    ParseResult result(std::move(mock_payload));
    result.bytes_consumed = 8;  // Mock frame size
    result.parse_time = std::chrono::milliseconds(100);
    
    state_ = FrameParserState::COMPLETE;
    timeout_timer_->stop();
    
    qCInfo(canopyFrameParser) << "Frame parsing completed (stub)";
    return result;
}

std::expected<std::unique_ptr<UniversalFrameParser>, FrameError> 
createFrameParser(const QString& device_path, uint32_t timeout_ms) {
    // Check if device exists
    bool device_found = false;
    for (const auto& port_info : QSerialPortInfo::availablePorts()) {
        if (port_info.portName() == QFileInfo(device_path).baseName()) {
            device_found = true;
            break;
        }
    }
    
    if (!device_found) {
        return std::unexpected(FrameError(FrameError::SERIAL_ERROR,
            QString("Device not found: %1").arg(device_path)));
    }
    
    auto parser = std::make_unique<UniversalFrameParser>(device_path, timeout_ms);
    
    qCInfo(canopyFrameParser) << "Created frame parser for:" << device_path;
    return parser;
}

} // namespace canopy