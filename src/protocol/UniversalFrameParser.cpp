#include "frame_parser/UniversalFrameParser.h"
#include "diagnostics/FrameCapture.h"
#include <QSerialPortInfo>
#include <QLoggingCategory>
#include <QThread>
#include <QFileInfo>
#include <QCoreApplication>
#include <QDateTime>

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
        
        // Capture frame parse attempt
        if (frame_capture_) {
            std::map<std::string, std::string> oracle_diagnostics;
            std::vector<uint8_t> complete_frame;
            
            if (result.has_value()) {
                oracle_diagnostics["parse_time"] = std::to_string(result.value().parse_time.count()) + "ms";
                oracle_diagnostics["bytes_consumed"] = std::to_string(result.value().bytes_consumed);
                oracle_diagnostics["payload_length"] = std::to_string(result.value().payload.size());
                oracle_diagnostics["attempt_number"] = std::to_string(attempt);
                
                // Construct complete frame for diagnostics
                complete_frame.push_back(FRAME_START);
                uint16_t length = static_cast<uint16_t>(result.value().payload.size());
                complete_frame.push_back((length >> 8) & 0xFF);
                complete_frame.push_back(length & 0xFF);
                complete_frame.insert(complete_frame.end(), result.value().payload.begin(), result.value().payload.end());
                // Note: CRC and END would be added here with full frame reconstruction
            }
            
            frame_capture_->capture(diagnostics::FrameParseEvent{
                std::move(oracle_diagnostics),
                std::move(complete_frame),
                diagnostics::Direction::RX,
                result.has_value() ? "success" : (attempt < max_attempts ? "retry" : "failed"),
                attempt
            });
        }
        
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

QSerialPort* UniversalFrameParser::getPort() const {
    return (isReady()) ? serial_port_.get() : nullptr;
}

std::expected<void, FrameError> UniversalFrameParser::openPort() {
    if (serial_port_->isOpen()) {
        return {}; // Already open
    }
    
    if (!serial_port_->open(QIODevice::ReadWrite)) {
        return std::unexpected(FrameError(FrameError::SERIAL_ERROR, 
            QString("Failed to open serial port: %1").arg(serial_port_->errorString())));
    }
    
    qCInfo(canopyFrameParser) << "Serial port opened successfully";
    return {};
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
    // Oracle implementation - exact match from frame_parser_universal.hpp
    uint16_t crc = CRC16_CCITT_INIT;
    for (uint8_t byte : data) {
        crc ^= (static_cast<uint16_t>(byte) << 8);
        for (int i = 0; i < 8; i++) {
            if (crc & 0x8000) {
                crc = (crc << 1) ^ CRC16_CCITT_POLY;
            } else {
                crc = crc << 1;
            }
            crc &= 0xFFFF;
        }
    }
    return crc;
}

std::vector<uint8_t> UniversalFrameParser::createFrame(const std::vector<uint8_t>& payload) {
    // Oracle implementation with bit stuffing - exact match to FrameBuilder.build_frame()
    if (payload.size() > MAX_PAYLOAD_SIZE) {
        qCWarning(canopyFrameParser) << "Payload too large:" << payload.size() << ">" << MAX_PAYLOAD_SIZE;
        return {};
    }
    
    std::vector<uint8_t> frame;
    frame.reserve(payload.size() + 10); // Reserve space for overhead
    
    // START marker (0x7E)
    frame.push_back(FRAME_START);
    
    // LENGTH field (big-endian)  
    uint16_t length = static_cast<uint16_t>(payload.size());
    frame.push_back((length >> 8) & 0xFF);
    frame.push_back(length & 0xFF);
    
    // PAYLOAD with Oracle bit stuffing
    for (uint8_t byte : payload) {
        // Check if we need to escape this byte
        if (byte == FRAME_START || byte == FRAME_END) {
            // Add escape byte (0x7D) followed by XOR with 0x20
            frame.push_back(0x7D);           // Escape marker
            frame.push_back(byte ^ 0x20);    // Escaped byte
        } else if (byte == 0x7D) {
            // Escape the escape byte itself  
            frame.push_back(0x7D);           // Escape marker
            frame.push_back(0x7D ^ 0x20);    // Escaped escape byte (0x5D)
        } else {
            // Normal byte, no escaping needed
            frame.push_back(byte);
        }
    }
    
    // Calculate CRC16 over LENGTH + PAYLOAD (before bit stuffing)
    std::vector<uint8_t> crc_data;
    crc_data.push_back((length >> 8) & 0xFF);
    crc_data.push_back(length & 0xFF);
    crc_data.insert(crc_data.end(), payload.begin(), payload.end());
    
    uint16_t crc = calculateCrc16Ccitt(crc_data);
    frame.push_back((crc >> 8) & 0xFF);
    frame.push_back(crc & 0xFF);
    
    // END marker (0x7F)
    frame.push_back(FRAME_END);
    
    qCDebug(canopyFrameParser) << "Oracle frame created:" << frame.size() << "bytes, payload:" << payload.size();
    return frame;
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
        qCInfo(canopyFrameParser) << "Received" << new_data.size() << "bytes, buffer size:" << buffer_.size();
        
        // Show complete buffer as hex when we have the final response
        if (buffer_.size() >= 60) {  // Likely complete response
            QByteArray complete_buffer(reinterpret_cast<const char*>(buffer_.data()), buffer_.size());
            qCInfo(canopyFrameParser) << "🔍 COMPLETE BUFFER (hex):" << complete_buffer.toHex(' ');
        }
    }
}

void UniversalFrameParser::onTimeout() {
    qCWarning(canopyFrameParser) << "Frame parsing timeout in state:" << static_cast<int>(state_);
    emit parseError(FrameError(FrameError::TIMEOUT, 
        QString("Timeout waiting for frame data in state %1").arg(static_cast<int>(state_))));
}

std::optional<std::vector<uint8_t>> UniversalFrameParser::readWithTimeout(size_t num_bytes) {
    // Oracle-compatible implementation - wait for exact number of bytes with timeout
    std::vector<uint8_t> result;
    result.reserve(num_bytes);
    
    auto start_time = std::chrono::steady_clock::now();
    
    while (result.size() < num_bytes) {
        // Check timeout
        auto current_time = std::chrono::steady_clock::now();
        auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
            current_time - start_time).count();
            
        if (elapsed > read_timeout_ms_) {
            qCWarning(canopyFrameParser) << "Read timeout after" << elapsed << "ms, got" 
                                        << result.size() << "/" << num_bytes << "bytes";
            
            // Capture timeout event
            if (serial_capture_) {
                serial_capture_->capture(diagnostics::SerialEvent{
                    result, // Partial data received
                    diagnostics::Direction::RX,
                    "timeout",
                    serial_port_->portName()
                });
            }
            
            return std::nullopt;
        }
        
        // Use bytes from buffer if available
        size_t needed = num_bytes - result.size();
        size_t available = std::min(needed, buffer_.size());
        
        if (available > 0) {
            result.insert(result.end(), buffer_.begin(), buffer_.begin() + available);
            buffer_.erase(buffer_.begin(), buffer_.begin() + available);
        } else {
            // Process pending events to handle incoming serial data
            QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
            
            // Wait for more data
            QThread::msleep(10);
        }
    }
    
    // Capture successful serial read
    if (serial_capture_ && !result.empty()) {
        serial_capture_->capture(diagnostics::SerialEvent{
            result,
            diagnostics::Direction::RX,
            "data",
            serial_port_->portName()
        });
    }
    
    return result;
}

bool UniversalFrameParser::findFrameStart(std::vector<uint8_t>& discarded_bytes) {
    // Oracle implementation - search for FRAME_START byte with timeout
    discarded_bytes.clear();
    auto start_time = std::chrono::steady_clock::now();
    
    while (true) {
        // Check timeout
        auto current_time = std::chrono::steady_clock::now();
        auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
            current_time - start_time).count();
            
        if (elapsed > read_timeout_ms_) {
            qCWarning(canopyFrameParser) << "Timeout searching for frame start after" << elapsed << "ms";
            return false;
        }
        
        // Check existing buffer first
        if (!buffer_.empty()) {
            auto timestamp = QDateTime::currentDateTime().toString("hh:mm:ss.zzz");
        qCInfo(canopyFrameParser) << "[" << timestamp << "] 🔍 Searching for FRAME_START(0x7E) in" << buffer_.size() << "bytes";
            
            // Debug: Show first 20 bytes as hex
            QByteArray debug_data(reinterpret_cast<const char*>(buffer_.data()), 
                                 std::min(size_t(20), buffer_.size()));
            qCInfo(canopyFrameParser) << "🔍 Buffer start (hex):" << debug_data.toHex(' ');
        }
        
        for (size_t i = 0; i < buffer_.size(); ++i) {
            if (buffer_[i] == FRAME_START) {
                // Found start byte, move any preceding bytes to discarded
                qCInfo(canopyFrameParser) << "🔍 Found FRAME_START at position" << i;
                discarded_bytes.assign(buffer_.begin(), buffer_.begin() + i);
                buffer_.erase(buffer_.begin(), buffer_.begin() + i);
                
                if (!discarded_bytes.empty()) {
                    qCDebug(canopyFrameParser) << "Discarded" << discarded_bytes.size() << "bytes before frame start";
                }
                
                return true;
            }
        }
        
        // If no start byte in buffer, move all to discarded and wait for more data
        if (!buffer_.empty()) {
            discarded_bytes.insert(discarded_bytes.end(), buffer_.begin(), buffer_.end());
            buffer_.clear();
            
            // Limit garbage logging to prevent memory issues
            if (discarded_bytes.size() > 100) {
                discarded_bytes.erase(discarded_bytes.begin(), discarded_bytes.begin() + 50);
            }
        }
        
        // Process any pending events to handle incoming serial data
        QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
        
        // Wait for more data
        QThread::msleep(10);
    }
}

std::expected<ParseResult, FrameError> UniversalFrameParser::parseFrameInternal() {
    // Oracle protocol implementation - based on frame_parser_universal.hpp
    auto start_time = std::chrono::steady_clock::now();
    
    qCInfo(canopyFrameParser) << "Starting Oracle frame parsing";
    
    try {
        // Step 1: Find frame start marker
        std::vector<uint8_t> discarded_bytes;
        if (!findFrameStart(discarded_bytes)) {
            return std::unexpected(FrameError(FrameError::TIMEOUT, "Frame start marker not found"));
        }
        
        // Step 1a: Consume the FRAME_START byte that findFrameStart found
        if (!buffer_.empty() && buffer_[0] == FRAME_START) {
            buffer_.erase(buffer_.begin());
            qCInfo(canopyFrameParser) << "✅ Consumed FRAME_START byte";
        }
        
        // Step 2: Read length field (2 bytes, big-endian)
        auto length_bytes = readWithTimeout(2);
        if (!length_bytes || length_bytes->size() != 2) {
            return std::unexpected(FrameError(FrameError::TIMEOUT, "Failed to read length field"));
        }
        
        uint16_t payload_length = ((*length_bytes)[0] << 8) | (*length_bytes)[1];
        auto timestamp = QDateTime::currentDateTime().toString("hh:mm:ss.zzz");
        qCInfo(canopyFrameParser) << "[" << timestamp << "] 📏 Length bytes:" 
                                 << QString("0x%1 0x%2").arg((*length_bytes)[0], 2, 16, QChar('0')).arg((*length_bytes)[1], 2, 16, QChar('0'))
                                 << "=> Payload length:" << payload_length;
        
        // Validate payload length
        if (payload_length > MAX_PAYLOAD_SIZE) {
            return std::unexpected(FrameError(FrameError::PAYLOAD_TOO_LARGE, 
                QString("Invalid payload length: %1").arg(payload_length)));
        }
        
        // Step 3: Read payload
        auto payload = readWithTimeout(payload_length);
        if (!payload || payload->size() != payload_length) {
            return std::unexpected(FrameError(FrameError::TIMEOUT, "Incomplete payload"));
        }
        
        // Step 4: Read CRC16 (2 bytes, big-endian)
        auto crc_bytes = readWithTimeout(2);
        if (!crc_bytes || crc_bytes->size() != 2) {
            return std::unexpected(FrameError(FrameError::TIMEOUT, "Failed to read CRC field"));
        }
        
        uint16_t received_crc = ((*crc_bytes)[0] << 8) | (*crc_bytes)[1];
        qCDebug(canopyFrameParser) << "Received CRC:" << QString("0x%1").arg(received_crc, 4, 16, QChar('0'));
        
        // Step 5: Read end marker
        auto end_bytes = readWithTimeout(1);
        if (!end_bytes || end_bytes->size() != 1 || (*end_bytes)[0] != FRAME_END) {
            return std::unexpected(FrameError(FrameError::INVALID_FRAME, "Invalid end marker"));
        }
        
        // Step 6: Validate CRC (over LENGTH + PAYLOAD)
        std::vector<uint8_t> frame_data = *length_bytes;
        frame_data.insert(frame_data.end(), payload->begin(), payload->end());
        uint16_t calculated_crc = calculateCrc16Ccitt(frame_data);
        
        qCDebug(canopyFrameParser) << "Calculated CRC:" << QString("0x%1").arg(calculated_crc, 4, 16, QChar('0'));
        
        if (received_crc != calculated_crc) {
            return std::unexpected(FrameError(FrameError::CRC_MISMATCH, 
                QString("CRC mismatch: received 0x%1, calculated 0x%2")
                    .arg(received_crc, 4, 16, QChar('0'))
                    .arg(calculated_crc, 4, 16, QChar('0'))));
        }
        
        // Success!
        auto end_time = std::chrono::steady_clock::now();
        auto parse_time = std::chrono::duration_cast<std::chrono::milliseconds>(end_time - start_time);
        
        ParseResult result(std::move(*payload));
        result.bytes_consumed = 3 + payload_length + 2 + 1; // START + LENGTH + PAYLOAD + CRC + END
        result.parse_time = parse_time;
        
        state_ = FrameParserState::COMPLETE;
        timeout_timer_->stop();
        
        qCInfo(canopyFrameParser) << "Frame parsed successfully in" << parse_time.count() << "ms";
        return result;
        
    } catch (const std::exception& e) {
        return std::unexpected(FrameError(FrameError::INVALID_FRAME, 
            QString("Parsing exception: %1").arg(e.what())));
    }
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

void UniversalFrameParser::setSerialCapture(diagnostics::EventCapture<diagnostics::SerialEvent>* capture) {
    serial_capture_ = capture;
    qCDebug(canopyFrameParser) << "Serial capture" << (capture ? "enabled" : "disabled");
}

void UniversalFrameParser::setFrameCapture(diagnostics::EventCapture<diagnostics::FrameParseEvent>* capture) {
    frame_capture_ = capture;
    qCDebug(canopyFrameParser) << "Frame capture" << (capture ? "enabled" : "disabled");
}

} // namespace canopy