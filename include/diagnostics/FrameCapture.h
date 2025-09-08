#pragma once

#include <vector>
#include <string>
#include <optional>
#include <variant>
#include <chrono>
#include <map>
#include <memory>
#include <QString>

// Forward declarations for Oracle integration
struct ParseResult;
struct RawFrame;

// Include protobuf headers for frame types
#include "bootloader.pb.h"

namespace diagnostics {

enum class Direction {
    TX,  // Transmitted by host
    RX   // Received by host
};

// Layer 1: Serial Events (QSerialPort level)
struct SerialEvent {
    std::vector<uint8_t> raw_data;
    Direction direction;
    std::chrono::steady_clock::time_point timestamp;
    QString event_type;     // "data", "error", "timeout"
    QString error_details;  // QSerialPort error descriptions
    QString serial_port;    // Port identifier
    
    SerialEvent(std::vector<uint8_t> data, Direction dir, QString type, QString port)
        : raw_data(std::move(data))
        , direction(dir)
        , timestamp(std::chrono::steady_clock::now())
        , event_type(std::move(type))
        , serial_port(std::move(port)) {}
};

// Layer 2: Frame Parse Events (Oracle UniversalFrameParser level)
struct FrameParseEvent {
    std::map<std::string, std::string> oracle_diagnostics; // Oracle ParseResult diagnostics
    std::vector<uint8_t> complete_frame;                   // Full frame: START|LEN|PAYLOAD|CRC|END
    Direction direction;
    std::chrono::steady_clock::time_point timestamp;
    QString parse_status;                                  // "success", "retry", "failed"
    int attempt_number;                                    // Retry attempt tracking
    std::optional<QString> error_reason;                   // Parse failure details
    
    FrameParseEvent(std::map<std::string, std::string> diagnostics, 
                   std::vector<uint8_t> frame, Direction dir, QString status, int attempt)
        : oracle_diagnostics(std::move(diagnostics))
        , complete_frame(std::move(frame))
        , direction(dir)
        , timestamp(std::chrono::steady_clock::now())
        , parse_status(std::move(status))
        , attempt_number(attempt) {}
};

// Layer 3: Protocol Events (ProtocolClient level)
struct ProtocolEvent {
    std::variant<
        HandshakeRequest, HandshakeResponse,
        FlashProgramRequest, FlashProgramResponse,
        DataPacket, ErrorRecoveryRequest,
        Acknowledgment
    > protobuf_data;
    
    std::string operation_name;                            // "handshake", "prepare", "transfer", "verify"
    Direction direction;
    std::chrono::steady_clock::time_point timestamp;
    QString operation_status;                              // "success", "timeout", "error"
    QString error_message;                                 // High-level error context
    
    template<typename T>
    ProtocolEvent(T&& data, std::string operation, Direction dir, QString status)
        : protobuf_data(std::forward<T>(data))
        , operation_name(std::move(operation))
        , direction(dir)
        , timestamp(std::chrono::steady_clock::now())
        , operation_status(std::move(status)) {}
};

// Template for high-performance capture
template<typename EventType>
class EventCapture {
private:
    std::vector<EventType> events_;
    bool enabled_ = true;

public:
    void capture(EventType&& event) {
        if (enabled_) {
            events_.emplace_back(std::forward<EventType>(event));
        }
    }
    
    const std::vector<EventType>& getEvents() const { 
        return events_; 
    }
    
    void clear() { 
        events_.clear(); 
    }
    
    void setEnabled(bool enabled) { 
        enabled_ = enabled; 
    }
    
    size_t size() const { 
        return events_.size(); 
    }
    
    bool empty() const { 
        return events_.empty(); 
    }
};

// Variant for flexible display and analysis
using DiagnosticEvent = std::variant<SerialEvent, FrameParseEvent, ProtocolEvent>;

// Session aggregator for unified timeline and analysis
class ObservabilitySession {
private:
    std::vector<DiagnosticEvent> unified_timeline_;
    std::map<std::string, std::vector<DiagnosticEvent>> categorized_events_;
    std::chrono::steady_clock::time_point session_start_;
    std::chrono::steady_clock::time_point session_end_;

public:
    ObservabilitySession() 
        : session_start_(std::chrono::steady_clock::now()) {}
    
    void importSerialEvents(const EventCapture<SerialEvent>& capture);
    void importFrameEvents(const EventCapture<FrameParseEvent>& capture);
    void importProtocolEvents(const EventCapture<ProtocolEvent>& capture);
    
    void finalizeSession() {
        session_end_ = std::chrono::steady_clock::now();
        buildCategorizedViews();
    }
    
    // Analysis and filtering methods
    std::vector<DiagnosticEvent> getTimelineView() const;
    std::vector<DiagnosticEvent> getErrorsOnly() const;
    std::vector<DiagnosticEvent> getRetryAttempts() const;
    std::vector<DiagnosticEvent> getOperationType(const std::string& operation) const;
    
    // Session metrics
    std::chrono::milliseconds getTotalDuration() const;
    size_t getTotalEventCount() const;
    size_t getErrorCount() const;
    size_t getRetryCount() const;
    
    // Conversion for existing GUI
    std::vector<RawFrame> convertToGUIFrames() const;
    
private:
    void buildCategorizedViews();
    std::chrono::steady_clock::time_point getEventTimestamp(const DiagnosticEvent& event) const;
};

// Utility functions for timestamp handling
QString formatTimestamp(const std::chrono::steady_clock::time_point& timestamp);
std::chrono::milliseconds calculateDuration(
    const std::chrono::steady_clock::time_point& start,
    const std::chrono::steady_clock::time_point& end
);

} // namespace diagnostics