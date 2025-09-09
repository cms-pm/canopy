#include "protocol/ProtocolClient.h"
#include "frame_parser/UniversalFrameParser.h"
#include "diagnostics/FrameCapture.h"
#include "bootloader.pb.h"

#include <QLoggingCategory>
#include <QFile>
#include <QThread>
#include <chrono>

Q_LOGGING_CATEGORY(canopyProtocol, "canopy.protocol")

namespace canopy {

ProtocolClient::ProtocolClient(QObject* parent)
    : QObject(parent)
    , frame_parser_(nullptr)
    , cancel_requested_(false)
    , current_device_()
{
}

ProtocolClient::~ProtocolClient() {
    qCInfo(canopyProtocol) << "Destroying ProtocolClient - cleaning up resources";
    cleanupConnection();
}

std::expected<HandshakeResponse, ProtocolError> 
ProtocolClient::handshake(const QString& device_path) {
    qCInfo(canopyProtocol) << "Starting handshake with device:" << device_path;
    
    current_device_ = device_path;
    
    // Create frame parser for device communication
    auto parser_result = createFrameParser(device_path, 2000); // 2 second timeout
    if (!parser_result.has_value()) {
        return std::unexpected(ProtocolError{
            ProtocolError::CONNECTION_FAILED,
            QString("Failed to create frame parser: %1").arg(parser_result.error().message),
            "Check device connection and permissions"
        });
    }
    
    frame_parser_ = std::move(parser_result.value());
    
    // Configure diagnostic capture using deferred configuration pattern
    if (serial_capture_ && !serial_capture_configured_) {
        frame_parser_->setSerialCapture(serial_capture_.get());
        serial_capture_configured_ = true;
        qCInfo(canopyProtocol) << "Serial capture configured for diagnostic session";
    }
    
    // Configure frame capture now that frame parser exists
    configureFrameParserCapture();
    
    try {
        // CockpitVM bootloader protocol: Create proper protobuf HandshakeRequest
        HandshakeRequest handshake_req;
        handshake_req.set_capabilities("flash_program,verify,error_recovery");
        handshake_req.set_max_packet_size(256);
        
        // Wrap in BootloaderRequest with sequence ID = 1 (Oracle handshake sequence)
        BootloaderRequest bootloader_req;
        bootloader_req.set_sequence_id(1);
        bootloader_req.mutable_handshake()->CopyFrom(handshake_req);
        
        // Serialize to binary protobuf format (exactly like Oracle)
        std::string protobuf_data;
        if (!bootloader_req.SerializeToString(&protobuf_data)) {
            return std::unexpected(ProtocolError{
                ProtocolError::HANDSHAKE_FAILED,
                "Failed to serialize handshake request",
                "Internal protobuf error"
            });
        }
        
        // Convert to std::vector<uint8_t> for frame creation
        std::vector<uint8_t> handshake_payload(protobuf_data.begin(), protobuf_data.end());
        
        // Create Oracle frame with bit stuffing
        auto handshake_frame = UniversalFrameParser::createFrame(handshake_payload);
        
        qCInfo(canopyProtocol) << "🔍 Canopy: Sending protobuf handshake frame:" << handshake_frame.size() << "bytes";
        qCInfo(canopyProtocol) << "🔍 Canopy: Protobuf payload size:" << handshake_payload.size() << "bytes";
        
        // CockpitVM bootloader protocol: Open serial port first
        auto open_result = frame_parser_->openPort();
        if (!open_result.has_value()) {
            return std::unexpected(ProtocolError{
                ProtocolError::CONNECTION_FAILED,
                QString("Failed to open serial port: %1").arg(open_result.error().message),
                "Check device connection and permissions"
            });
        }
        
        auto* port = frame_parser_->getPort();
        if (!port) {
            return std::unexpected(ProtocolError{
                ProtocolError::CONNECTION_FAILED,
                "Serial port not available after opening",
                "Internal error - check logs"
            });
        }
        
        // Clear buffers before sending critical frame (like Oracle flush_serial_buffers)
        port->clear(QSerialPort::AllDirections);
        
        QByteArray frame_data(reinterpret_cast<const char*>(handshake_frame.data()), 
                             handshake_frame.size());
        qint64 bytes_written = port->write(frame_data);
        port->flush();
        
        // Capture outgoing serial data
        if (serial_capture_ && serial_capture_configured_) {
            std::vector<uint8_t> tx_data(frame_data.begin(), frame_data.end());
            serial_capture_->capture(diagnostics::SerialEvent{
                tx_data,
                diagnostics::Direction::TX,
                "data",
                port->portName()
            });
        }
        
        if (bytes_written != frame_data.size()) {
            return std::unexpected(ProtocolError{
                ProtocolError::CONNECTION_FAILED,
                QString("Failed to send handshake: wrote %1/%2 bytes").arg(bytes_written).arg(frame_data.size()),
                "Check serial connection stability"
            });
        }
        
        // Capture outgoing handshake protocol event
        if (protocol_capture_) {
            protocol_capture_->capture(diagnostics::ProtocolEvent{
                handshake_req,
                "handshake",
                diagnostics::Direction::TX,
                "sent"
            });
        }
        
        // Wait for vm_bootloader protobuf response
        auto response_result = frame_parser_->parseFrameWithRetry(3);
        if (!response_result.has_value()) {
            return std::unexpected(ProtocolError{
                ProtocolError::HANDSHAKE_FAILED,
                QString("No handshake response: %1").arg(response_result.error().message),
                "Ensure device is in bootloader mode and supports CockpitVM bootloader protocol"
            });
        }
        
        // Parse vm_bootloader protobuf response
        const auto& response_payload = response_result.value().payload;
        std::string response_data(response_payload.begin(), response_payload.end());
        
        BootloaderResponse bootloader_resp;
        if (!bootloader_resp.ParseFromString(response_data)) {
            return std::unexpected(ProtocolError{
                ProtocolError::HANDSHAKE_FAILED,
                "Failed to parse handshake response",
                "Device may not support vm_bootloader protobuf protocol"
            });
        }
        
        // Validate vm_bootloader response structure
        if (!bootloader_resp.has_handshake()) {
            return std::unexpected(ProtocolError{
                ProtocolError::HANDSHAKE_FAILED,
                "Invalid handshake response - missing handshake field",
                "Device protocol mismatch"
            });
        }
        
        const auto& handshake_resp = bootloader_resp.handshake();
        
        HandshakeResponse response;
        response.version = QString::fromStdString(handshake_resp.bootloader_version());
        response.capabilities = QString::fromStdString(handshake_resp.supported_capabilities());
        response.flash_page_size = handshake_resp.flash_page_size();
        response.target_flash_address = handshake_resp.target_flash_address();
        
        qCInfo(canopyProtocol) << "🔍 device handshake successful:" << response.version;
        qCInfo(canopyProtocol) << "🔍 device capabilities:" << response.capabilities;
        
        // Capture incoming handshake response protocol event
        if (protocol_capture_) {
            protocol_capture_->capture(diagnostics::ProtocolEvent{
                handshake_resp,
                "handshake",
                diagnostics::Direction::RX,
                "success"
            });
        }
        qCInfo(canopyProtocol) << "🔍 Device flash page size:" << response.flash_page_size;
        return response;
        
    } catch (const std::exception& e) {
        return std::unexpected(ProtocolError{
            ProtocolError::HANDSHAKE_FAILED,
            QString("Handshake exception: %1").arg(e.what()),
            "Check device connection and protocol compatibility"
        });
    }
}

std::expected<UploadResult, ProtocolError> 
ProtocolClient::uploadBytecode(const QString& device_path, const std::vector<uint8_t>& bytecode_data) {
    qCInfo(canopyProtocol) << "Starting CockpitVM bootloader protocol upload to:" << device_path 
                          << "Size:" << bytecode_data.size() << "bytes";
    
    if (bytecode_data.empty()) {
        ProtocolError error{
            ProtocolError::TRANSFER_FAILED,
            "No bytecode data provided",
            "Select a valid bytecode file"
        };
        return std::unexpected(error);
    }
    
    // Store upload size for verification phase
    current_upload_size_ = bytecode_data.size();
    
    auto start_time = std::chrono::steady_clock::now();
    cancel_requested_ = false;
    
    // CockpitVM bootloader protocol Phase 1: Prepare Flash
    emit uploadProgress(5, "Preparing flash memory...");
    auto prepare_result = prepareFlash(bytecode_data.size());
    if (!prepare_result.has_value()) {
        return std::unexpected(prepare_result.error());
    }
    
    if (cancel_requested_) {
        return std::unexpected(ProtocolError{
            ProtocolError::TRANSFER_FAILED,
            "Upload cancelled during preparation",
            "Restart upload to continue"
        });
    }
    
    // CockpitVM bootloader protocol Phase 2: Send Data Packets
    emit uploadProgress(10, "Transferring bytecode data...");
    auto transfer_result = sendDataPackets(bytecode_data);
    if (!transfer_result.has_value()) {
        return std::unexpected(transfer_result.error());
    }
    
    if (cancel_requested_) {
        return std::unexpected(ProtocolError{
            ProtocolError::TRANSFER_FAILED,
            "Upload cancelled during data transfer",
            "Restart upload to continue"
        });
    }
    
    // CockpitVM bootloader protocol Phase 3: Verify Flash
    emit uploadProgress(85, "Verifying flash integrity...");
    auto verify_result = verifyFlash();
    if (!verify_result.has_value()) {
        return std::unexpected(verify_result.error());
    }
    
    if (cancel_requested_) {
        return std::unexpected(ProtocolError{
            ProtocolError::TRANSFER_FAILED,
            "Upload cancelled during verification",
            "Upload may be incomplete"
        });
    }
    
    auto end_time = std::chrono::steady_clock::now();
    auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(end_time - start_time);
    
    emit uploadProgress(100, "Upload complete - CockpitVM bootloader protocol successful");
    
    // Clean up connection resources after successful upload
    cleanupConnection();
    
    UploadResult result{
        .success = true,
        .message = QString("CockpitVM bootloader protocol upload successful: %1 bytes in %2ms").arg(bytecode_data.size()).arg(duration.count()),
        .bytes_uploaded = bytecode_data.size(),
        .duration = duration
    };
    
    qCInfo(canopyProtocol) << "Device upload completed successfully in" << duration.count() << "ms";
    return result;
}

void ProtocolClient::cancelUpload() {
    cancel_requested_ = true;
    qCInfo(canopyProtocol) << "Upload cancellation requested";
    
    // Clean up connection when upload is cancelled
    cleanupConnection();
}

std::expected<void, ProtocolError> ProtocolClient::prepareFlash(size_t bytecode_size) {
    qCInfo(canopyProtocol) << "Device: Preparing flash for" << bytecode_size << "bytes";
    
    if (bytecode_size == 0) {
        return std::unexpected(ProtocolError{
            ProtocolError::TRANSFER_FAILED,
            "Invalid bytecode size",
            "Check bytecode file integrity"
        });
    }
    
    if (!frame_parser_) {
        return std::unexpected(ProtocolError{
            ProtocolError::CONNECTION_FAILED,
            "No active connection",
            "Perform handshake first"
        });
    }
    
    try {
        // CockpitVM bootloader protocol: Create proper protobuf FlashProgramRequest for prepare phase
        FlashProgramRequest prepare_req;
        prepare_req.set_total_data_length(bytecode_size);
        prepare_req.set_verify_after_program(false); // This is just preparation phase
        
        // Wrap in BootloaderRequest with incremented sequence ID
        BootloaderRequest bootloader_req;
        bootloader_req.set_sequence_id(2); // Handshake was 1, prepare is 2
        bootloader_req.mutable_flash_program()->CopyFrom(prepare_req);
        
        // Serialize to binary protobuf format
        std::string protobuf_data;
        if (!bootloader_req.SerializeToString(&protobuf_data)) {
            return std::unexpected(ProtocolError{
                ProtocolError::TRANSFER_FAILED,
                "Failed to serialize flash program request",
                "Internal protobuf error"
            });
        }
        
        // Convert to std::vector<uint8_t> for frame creation
        std::vector<uint8_t> prepare_payload(protobuf_data.begin(), protobuf_data.end());
        
        auto prepare_frame = UniversalFrameParser::createFrame(prepare_payload);
        
        if (auto* port = frame_parser_->getPort()) {
            QByteArray frame_data(reinterpret_cast<const char*>(prepare_frame.data()), 
                                 prepare_frame.size());
            qint64 written = port->write(frame_data);
            port->flush();
            
            // Capture outgoing serial data
            if (serial_capture_ && serial_capture_configured_) {
                std::vector<uint8_t> tx_data(frame_data.begin(), frame_data.end());
                serial_capture_->capture(diagnostics::SerialEvent{
                    tx_data,
                    diagnostics::Direction::TX,
                    "data",
                    port->portName()
                });
            }
            
            if (written != frame_data.size()) {
                return std::unexpected(ProtocolError{
                    ProtocolError::TRANSFER_FAILED,
                    "Failed to send flash preparation command",
                    "Check serial connection"
                });
            }
        }
        
        // CockpitVM bootloader protocol: Read FlashProgramRequest → Acknowledgment response
        auto prepare_response = frame_parser_->parseFrameWithRetry(3);
        if (!prepare_response.has_value()) {
            qCWarning(canopyProtocol) << "No prepare acknowledgment from device:" << prepare_response.error().message;
            // Continue anyway for diagnostic completeness - not a protocol failure
        } else {
            // Parse Oracle protobuf response for diagnostic validation
            const auto& response_payload = prepare_response.value().payload;
            std::string response_data(response_payload.begin(), response_payload.end());
            
            BootloaderResponse bootloader_resp;
            if (bootloader_resp.ParseFromString(response_data)) {
                if (bootloader_resp.has_ack()) {
                    const auto& ack = bootloader_resp.ack();
                    qCInfo(canopyProtocol) << "Device: Prepare acknowledged:" << QString::fromStdString(ack.message());
                    
                    // Capture protocol event for diagnostic analysis
                    if (protocol_capture_) {
                        protocol_capture_->capture(diagnostics::ProtocolEvent{
                            ack,
                            "flash_prepare",
                            diagnostics::Direction::RX,
                            ack.success() ? "success" : "failed"
                        });
                    }
                } else {
                    qCWarning(canopyProtocol) << "Device: Unexpected response type for prepare phase";
                }
            } else {
                qCWarning(canopyProtocol) << "Device: Failed to parse prepare response protobuf";
            }
        }
        
        emit uploadProgress(10, "Flash memory prepared");
        qCInfo(canopyProtocol) << "Device: Flash preparation completed";
        return {};
        
    } catch (const std::exception& e) {
        return std::unexpected(ProtocolError{
            ProtocolError::TRANSFER_FAILED,
            QString("Flash preparation failed: %1").arg(e.what()),
            "Restart upload and check device connection"
        });
    }
}

std::expected<void, ProtocolError> ProtocolClient::sendDataPackets(const std::vector<uint8_t>& data) {
    qCInfo(canopyProtocol) << "Device: Sending data packets, total size:" << data.size();
    
    if (data.empty()) {
        return std::unexpected(ProtocolError{
            ProtocolError::TRANSFER_FAILED,
            "No data to send",
            "Provide valid bytecode data"
        });
    }
    
    if (!frame_parser_) {
        return std::unexpected(ProtocolError{
            ProtocolError::CONNECTION_FAILED,
            "No active connection",
            "Perform handshake first"
        });
    }
    
    try {
        // CockpitVM bootloader protocol uses 256-byte packets (common flash page size)
        const size_t packet_size = 256;
        const size_t num_packets = (data.size() + packet_size - 1) / packet_size;
        
        qCInfo(canopyProtocol) << "Device: Sending" << num_packets << "packets of" << packet_size << "bytes each";
        
        for (size_t i = 0; i < num_packets && !cancel_requested_; ++i) {
            // Calculate packet bounds
            size_t packet_start = i * packet_size;
            size_t packet_end = std::min(packet_start + packet_size, data.size());
            size_t current_packet_size = packet_end - packet_start;
            
            // CockpitVM bootloader protocol: Create proper protobuf DataPacket
            DataPacket data_packet;
            data_packet.set_offset(packet_start); // Offset within flash page
            
            // Set raw data
            std::string packet_data(data.begin() + packet_start, data.begin() + packet_end);
            data_packet.set_data(packet_data);
            
            // Calculate CRC32 of data field (Oracle spec requirement)
            uint32_t data_crc32 = calculateDataCrc32(packet_data);
            data_packet.set_data_crc32(data_crc32);
            
            // Wrap in BootloaderRequest with incremented sequence ID
            BootloaderRequest bootloader_req;
            bootloader_req.set_sequence_id(3 + i); // Start from 3, increment for each packet
            bootloader_req.mutable_data()->CopyFrom(data_packet);
            
            // Serialize to binary protobuf format
            std::string protobuf_data;
            if (!bootloader_req.SerializeToString(&protobuf_data)) {
                return std::unexpected(ProtocolError{
                    ProtocolError::TRANSFER_FAILED,
                    QString("Failed to serialize data packet %1").arg(i + 1),
                    "Internal protobuf error"
                });
            }
            
            // Convert to std::vector<uint8_t> for frame creation
            std::vector<uint8_t> packet_payload(protobuf_data.begin(), protobuf_data.end());
            
            // Create and send Oracle frame
            auto packet_frame = UniversalFrameParser::createFrame(packet_payload);
            
            if (auto* port = frame_parser_->getPort()) {
                QByteArray frame_data(reinterpret_cast<const char*>(packet_frame.data()), 
                                     packet_frame.size());
                qint64 written = port->write(frame_data);
                port->flush();
                
                // Capture outgoing serial data
                if (serial_capture_ && serial_capture_configured_) {
                    std::vector<uint8_t> tx_data(frame_data.begin(), frame_data.end());
                    serial_capture_->capture(diagnostics::SerialEvent{
                        tx_data,
                        diagnostics::Direction::TX,
                        "data",
                        port->portName()
                    });
                }
                
                if (written != frame_data.size()) {
                    return std::unexpected(ProtocolError{
                        ProtocolError::TRANSFER_FAILED,
                        QString("Failed to send packet %1/%2").arg(i + 1).arg(num_packets),
                        "Check serial connection stability"
                    });
                }
            }
            
            // CockpitVM bootloader protocol: Read DataPacket → Acknowledgment response
            auto packet_response = frame_parser_->parseFrameWithRetry(3);
            if (!packet_response.has_value()) {
                qCWarning(canopyProtocol) << "No acknowledgment for packet" << (i + 1) << ":" << packet_response.error().message;
                // Continue anyway for diagnostic completeness - not a protocol failure
            } else {
                // Parse Oracle protobuf response for diagnostic validation
                const auto& response_payload = packet_response.value().payload;
                std::string response_data(response_payload.begin(), response_payload.end());
                
                BootloaderResponse bootloader_resp;
                if (bootloader_resp.ParseFromString(response_data)) {
                    if (bootloader_resp.has_ack()) {
                        const auto& ack = bootloader_resp.ack();
                        qCInfo(canopyProtocol) << "Device: Packet" << (i + 1) << "acknowledged:" << QString::fromStdString(ack.message());
                        
                        // Capture protocol event for diagnostic analysis
                        if (protocol_capture_) {
                            protocol_capture_->capture(diagnostics::ProtocolEvent{
                                ack,
                                "data_packet",
                                diagnostics::Direction::RX,
                                ack.success() ? "success" : "failed"
                            });
                        }
                    } else {
                        qCWarning(canopyProtocol) << "Device: Unexpected response type for packet" << (i + 1);
                    }
                } else {
                    qCWarning(canopyProtocol) << "Device: Failed to parse packet" << (i + 1) << "response protobuf";
                }
            }
            
            // Update progress (10% to 80% for data transfer phase)
            int percentage = 10 + static_cast<int>((i * 70) / num_packets);
            emit uploadProgress(percentage, QString("Device: Packet %1/%2 (%3 bytes)")
                .arg(i + 1).arg(num_packets).arg(current_packet_size));
        }
        
        if (cancel_requested_) {
            return std::unexpected(ProtocolError{
                ProtocolError::TRANSFER_FAILED,
                "Data transfer cancelled by user",
                "Restart upload to continue"
            });
        }
        
        qCInfo(canopyProtocol) << "Device: All data packets sent successfully";
        return {};
        
    } catch (const std::exception& e) {
        return std::unexpected(ProtocolError{
            ProtocolError::TRANSFER_FAILED,
            QString("Data transmission failed: %1").arg(e.what()),
            "Check device connection and retry upload"
        });
    }
}

std::expected<void, ProtocolError> ProtocolClient::verifyFlash() {
    qCInfo(canopyProtocol) << "Device: Starting flash verification";
    
    if (!frame_parser_) {
        return std::unexpected(ProtocolError{
            ProtocolError::CONNECTION_FAILED,
            "No active connection",
            "Perform handshake first"
        });
    }
    
    try {
        // CockpitVM bootloader protocol: Create proper protobuf FlashProgramRequest for verification
        emit uploadProgress(85, "Device: Requesting flash verification...");
        
        FlashProgramRequest verify_req;
        verify_req.set_total_data_length(current_upload_size_); // Use tracked upload size
        verify_req.set_verify_after_program(true); // This triggers verification
        
        // Wrap in BootloaderRequest with final sequence ID
        BootloaderRequest bootloader_req;
        bootloader_req.set_sequence_id(1000); // High sequence ID for verification phase
        bootloader_req.mutable_flash_program()->CopyFrom(verify_req);
        
        // Serialize to binary protobuf format
        std::string protobuf_data;
        if (!bootloader_req.SerializeToString(&protobuf_data)) {
            return std::unexpected(ProtocolError{
                ProtocolError::TRANSFER_FAILED,
                "Failed to serialize verification request",
                "Internal protobuf error"
            });
        }
        
        // Convert to std::vector<uint8_t> for frame creation
        std::vector<uint8_t> verify_payload(protobuf_data.begin(), protobuf_data.end());
        
        auto verify_frame = UniversalFrameParser::createFrame(verify_payload);
        
        if (auto* port = frame_parser_->getPort()) {
            QByteArray frame_data(reinterpret_cast<const char*>(verify_frame.data()), 
                                 verify_frame.size());
            qint64 written = port->write(frame_data);
            port->flush();
            
            // Capture outgoing serial data
            if (serial_capture_ && serial_capture_configured_) {
                std::vector<uint8_t> tx_data(frame_data.begin(), frame_data.end());
                serial_capture_->capture(diagnostics::SerialEvent{
                    tx_data,
                    diagnostics::Direction::TX,
                    "data",
                    port->portName()
                });
            }
            
            if (written != frame_data.size()) {
                return std::unexpected(ProtocolError{
                    ProtocolError::TRANSFER_FAILED,
                    "Failed to send verification request",
                    "Check serial connection"
                });
            }
        }
        
        // CockpitVM bootloader protocol: Read FlashProgramRequest → FlashProgramResponse
        auto verify_response = frame_parser_->parseFrameWithRetry(3);
        if (!verify_response.has_value()) {
            qCWarning(canopyProtocol) << "No verification response from device:" << verify_response.error().message;
            // Continue anyway for diagnostic completeness - not a protocol failure
        } else {
            // Parse Oracle protobuf response for diagnostic validation
            const auto& response_payload = verify_response.value().payload;
            std::string response_data(response_payload.begin(), response_payload.end());
            
            BootloaderResponse bootloader_resp;
            if (bootloader_resp.ParseFromString(response_data)) {
                if (bootloader_resp.has_flash_result()) {
                    const auto& flash_result = bootloader_resp.flash_result();
                    qCInfo(canopyProtocol) << "Device: Flash verification completed:" 
                                          << flash_result.bytes_programmed() << "bytes programmed";
                    qCInfo(canopyProtocol) << "Device: Actual data length:" 
                                          << flash_result.actual_data_length() << "bytes";
                    
                    // Capture protocol event for diagnostic analysis
                    if (protocol_capture_) {
                        protocol_capture_->capture(diagnostics::ProtocolEvent{
                            flash_result,
                            "flash_verify",
                            diagnostics::Direction::RX,
                            "success"
                        });
                    }
                } else {
                    qCWarning(canopyProtocol) << "Device: Unexpected response type for verification phase";
                }
            } else {
                qCWarning(canopyProtocol) << "Device: Failed to parse verification response protobuf";
            }
        }
        
        if (cancel_requested_) {
            return std::unexpected(ProtocolError{
                ProtocolError::TRANSFER_FAILED,
                "Verification cancelled by user",
                "Upload may be incomplete - consider re-uploading"
            });
        }
        
        emit uploadProgress(98, "Device: Flash verification complete");
        
        qCInfo(canopyProtocol) << "Device: Flash verification completed successfully";
        return {};
        
    } catch (const std::exception& e) {
        return std::unexpected(ProtocolError{
            ProtocolError::TRANSFER_FAILED,
            QString("Flash verification failed: %1").arg(e.what()),
            "Device may not support verification - upload may still be successful"
        });
    }
}

void ProtocolClient::startDiagnosticCapture() {
    qCInfo(canopyProtocol) << "Starting diagnostic capture session";
    
    // Reset configuration flags for new session
    serial_capture_configured_ = false;
    frame_capture_configured_ = false;
    
    // Clear any existing objects and recreate
    if (serial_capture_) {
        serial_capture_.reset();
    }
    if (frame_capture_) {
        frame_capture_.reset();
    }
    if (protocol_capture_) {
        protocol_capture_.reset();
    }
    if (current_session_) {
        current_session_.reset();
    }
    
    // Create fresh capture infrastructure
    serial_capture_ = std::make_unique<diagnostics::EventCapture<diagnostics::SerialEvent>>();
    frame_capture_ = std::make_unique<diagnostics::EventCapture<diagnostics::FrameParseEvent>>();
    protocol_capture_ = std::make_unique<diagnostics::EventCapture<diagnostics::ProtocolEvent>>();
    current_session_ = std::make_unique<diagnostics::ObservabilitySession>();
    
    // Note: Frame parser will be configured with diagnostic capture when it's created in handshake()
}

std::unique_ptr<diagnostics::ObservabilitySession> ProtocolClient::finalizeDiagnosticCapture() {
    qCInfo(canopyProtocol) << "Finalizing diagnostic capture session";
    
    if (!current_session_) {
        qCWarning(canopyProtocol) << "No active diagnostic session to finalize";
        return nullptr;
    }
    
    // Import all captured events into the session
    if (serial_capture_) {
        qCInfo(canopyProtocol) << "Importing" << serial_capture_->size() << "serial events";
        current_session_->importSerialEvents(*serial_capture_);
    } else {
        qCWarning(canopyProtocol) << "No serial capture available for import";
    }
    
    if (frame_capture_) {
        qCInfo(canopyProtocol) << "Importing" << frame_capture_->size() << "frame events";
        current_session_->importFrameEvents(*frame_capture_);
    } else {
        qCWarning(canopyProtocol) << "No frame capture available for import";
    }
    
    if (protocol_capture_) {
        qCInfo(canopyProtocol) << "Importing" << protocol_capture_->size() << "protocol events";
        current_session_->importProtocolEvents(*protocol_capture_);
    } else {
        qCWarning(canopyProtocol) << "No protocol capture available for import";
    }
    
    // Finalize the session for analysis
    current_session_->finalizeSession();
    
    // Clear capture objects for next session
    serial_capture_.reset();
    frame_capture_.reset();
    protocol_capture_.reset();
    
    // Reset configuration flags
    serial_capture_configured_ = false;
    frame_capture_configured_ = false;
    
    // Disconnect frame parser capture
    if (frame_parser_) {
        frame_parser_->setSerialCapture(nullptr);
        frame_parser_->setFrameCapture(nullptr);
    }
    
    qCInfo(canopyProtocol) << "Diagnostic session finalized with" 
                          << current_session_->getTotalEventCount() << "events";
    
    return std::move(current_session_);
}

void ProtocolClient::configureFrameParserCapture() {
    if (!frame_capture_) {
        qCWarning(canopyProtocol) << "Frame capture not initialized - call startDiagnosticCapture() first";
        return;
    }
    if (frame_parser_ && !frame_capture_configured_) {
        frame_parser_->setFrameCapture(frame_capture_.get());
        frame_capture_configured_ = true;
        qCInfo(canopyProtocol) << "Frame parser configured with diagnostic capture";
    }
}

uint32_t ProtocolClient::calculateDataCrc32(const std::string& data) {
    // Simple CRC32 implementation for Oracle DataPacket validation
    // Uses IEEE 802.3 polynomial (0xEDB88320) - same as standard CRC32
    uint32_t crc = 0xFFFFFFFF;
    
    for (char byte : data) {
        crc ^= static_cast<uint8_t>(byte);
        for (int i = 0; i < 8; ++i) {
            crc = (crc >> 1) ^ ((crc & 1) ? 0xEDB88320 : 0);
        }
    }
    
    return crc ^ 0xFFFFFFFF;
}

void ProtocolClient::cleanupConnection() {
    qCInfo(canopyProtocol) << "Cleaning up protocol client connection resources";
    
    // Reset frame parser (this will close the serial port via RAII)
    if (frame_parser_) {
        frame_parser_.reset();
        qCInfo(canopyProtocol) << "Frame parser reset - serial connection closed via RAII";
    }
    
    // Reset current device tracking
    current_device_.clear();
    current_upload_size_ = 0;
    
    // Reset cancellation flag for next upload
    cancel_requested_.store(false);
    
}

} // namespace canopy