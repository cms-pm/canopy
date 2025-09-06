#include "diagnostics/FrameCapture.h"
#include "gui/ProtocolInspectorPane.h" // For RawFrame definition
#include <QTime>
#include <algorithm>

namespace diagnostics {

void ObservabilitySession::importSerialEvents(const EventCapture<SerialEvent>& capture) {
    const auto& events = capture.getEvents();
    for (const auto& event : events) {
        unified_timeline_.emplace_back(event);
    }
}

void ObservabilitySession::importFrameEvents(const EventCapture<FrameParseEvent>& capture) {
    const auto& events = capture.getEvents();
    for (const auto& event : events) {
        unified_timeline_.emplace_back(event);
    }
}

void ObservabilitySession::importProtocolEvents(const EventCapture<ProtocolEvent>& capture) {
    const auto& events = capture.getEvents();
    for (const auto& event : events) {
        unified_timeline_.emplace_back(event);
    }
}

void ObservabilitySession::buildCategorizedViews() {
    // Sort timeline by timestamp
    std::sort(unified_timeline_.begin(), unified_timeline_.end(),
        [this](const DiagnosticEvent& a, const DiagnosticEvent& b) {
            return getEventTimestamp(a) < getEventTimestamp(b);
        });
    
    // Build categorized views
    categorized_events_.clear();
    
    for (const auto& event : unified_timeline_) {
        std::visit([this](const auto& e) {
            using T = std::decay_t<decltype(e)>;
            if constexpr (std::is_same_v<T, SerialEvent>) {
                categorized_events_["serial"].push_back(DiagnosticEvent{e});
                if (e.event_type != "data") {
                    categorized_events_["errors"].push_back(DiagnosticEvent{e});
                }
            } else if constexpr (std::is_same_v<T, FrameParseEvent>) {
                categorized_events_["frames"].push_back(DiagnosticEvent{e});
                if (e.parse_status != "success") {
                    categorized_events_["errors"].push_back(DiagnosticEvent{e});
                }
                if (e.attempt_number > 1) {
                    categorized_events_["retries"].push_back(DiagnosticEvent{e});
                }
            } else if constexpr (std::is_same_v<T, ProtocolEvent>) {
                categorized_events_["protocol"].push_back(DiagnosticEvent{e});
                categorized_events_[e.operation_name].push_back(DiagnosticEvent{e});
                if (e.operation_status != "success") {
                    categorized_events_["errors"].push_back(DiagnosticEvent{e});
                }
            }
        }, event);
    }
}

std::vector<DiagnosticEvent> ObservabilitySession::getTimelineView() const {
    return unified_timeline_;
}

std::vector<DiagnosticEvent> ObservabilitySession::getErrorsOnly() const {
    auto it = categorized_events_.find("errors");
    return (it != categorized_events_.end()) ? it->second : std::vector<DiagnosticEvent>{};
}

std::vector<DiagnosticEvent> ObservabilitySession::getRetryAttempts() const {
    auto it = categorized_events_.find("retries");
    return (it != categorized_events_.end()) ? it->second : std::vector<DiagnosticEvent>{};
}

std::vector<DiagnosticEvent> ObservabilitySession::getOperationType(const std::string& operation) const {
    auto it = categorized_events_.find(operation);
    return (it != categorized_events_.end()) ? it->second : std::vector<DiagnosticEvent>{};
}

std::chrono::milliseconds ObservabilitySession::getTotalDuration() const {
    return std::chrono::duration_cast<std::chrono::milliseconds>(session_end_ - session_start_);
}

size_t ObservabilitySession::getTotalEventCount() const {
    return unified_timeline_.size();
}

size_t ObservabilitySession::getErrorCount() const {
    return getErrorsOnly().size();
}

size_t ObservabilitySession::getRetryCount() const {
    return getRetryAttempts().size();
}

std::vector<RawFrame> ObservabilitySession::convertToGUIFrames() const {
    std::vector<RawFrame> gui_frames;
    
    for (const auto& event : unified_timeline_) {
        std::visit([&gui_frames](const auto& e) {
            using T = std::decay_t<decltype(e)>;
            
            if constexpr (std::is_same_v<T, FrameParseEvent>) {
                // Convert frame parse events to GUI frames
                RawFrame frame;
                frame.data = e.complete_frame;
                frame.direction = (e.direction == Direction::TX) ? "TX" : "RX";
                frame.timestamp = formatTimestamp(e.timestamp);
                gui_frames.push_back(frame);
                
            } else if constexpr (std::is_same_v<T, SerialEvent>) {
                // Convert significant serial events to GUI frames
                if (e.event_type == "data" && !e.raw_data.empty()) {
                    RawFrame frame;
                    frame.data = e.raw_data;
                    frame.direction = (e.direction == Direction::TX) ? "TX" : "RX";
                    frame.timestamp = formatTimestamp(e.timestamp);
                    gui_frames.push_back(frame);
                }
            }
            // Note: ProtocolEvent doesn't directly convert to RawFrame,
            // but its data is reflected in the associated FrameParseEvents
        }, event);
    }
    
    return gui_frames;
}

std::chrono::steady_clock::time_point ObservabilitySession::getEventTimestamp(const DiagnosticEvent& event) const {
    return std::visit([](const auto& e) {
        return e.timestamp;
    }, event);
}

QString formatTimestamp(const std::chrono::steady_clock::time_point& timestamp) {
    // Convert steady_clock to system_clock for display
    auto now_steady = std::chrono::steady_clock::now();
    auto now_system = std::chrono::system_clock::now();
    auto system_time = now_system + (timestamp - now_steady);
    
    auto time_t = std::chrono::system_clock::to_time_t(system_time);
    auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
        system_time.time_since_epoch()) % 1000;
    
    QTime qt_time = QTime::fromMSecsSinceStartOfDay(
        (time_t % (24 * 60 * 60)) * 1000 + ms.count());
    
    return qt_time.toString("hh:mm:ss.zzz");
}

std::chrono::milliseconds calculateDuration(
    const std::chrono::steady_clock::time_point& start,
    const std::chrono::steady_clock::time_point& end) {
    return std::chrono::duration_cast<std::chrono::milliseconds>(end - start);
}

} // namespace diagnostics