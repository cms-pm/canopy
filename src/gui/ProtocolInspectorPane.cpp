#include "gui/ProtocolInspectorPane.h"
#include "diagnostics/FrameCapture.h"
#include <QVBoxLayout>
#include <QTreeWidget>
#include <QTextEdit>
#include <QLabel>
#include <QHeaderView>
#include <QLoggingCategory>
#include "bootloader.pb.h"

Q_LOGGING_CATEGORY(canopyProtocolPane, "canopy.protocol.pane")

ProtocolInspectorPane::ProtocolInspectorPane(QWidget* parent)
    : QWidget(parent)
    , protocol_tree_(nullptr)
    , details_text_(nullptr)
    , session_label_(nullptr)
{
    // UI elements will be set by MainWindow
}

void ProtocolInspectorPane::setUIElements(QTreeWidget* tree, QTextEdit* details_text, QLabel* session_label)
{
    protocol_tree_ = tree;
    details_text_ = details_text;
    session_label_ = session_label;
    
    if (protocol_tree_) {
        setupTreeHeaders();
        connect(protocol_tree_, &QTreeWidget::itemSelectionChanged,
                this, &ProtocolInspectorPane::onFrameSelectionChanged);
    }
}

void ProtocolInspectorPane::setupTreeHeaders()
{
    if (!protocol_tree_) return;
    
    protocol_tree_->setColumnCount(3);
    QStringList headers;
    headers << "Frame" << "Type" << "Status";
    protocol_tree_->setHeaderLabels(headers);
    
    protocol_tree_->setColumnWidth(0, 80);
    protocol_tree_->setColumnWidth(1, 120);
    protocol_tree_->setColumnWidth(2, 100);
    
    protocol_tree_->header()->setStretchLastSection(true);
}

void ProtocolInspectorPane::displayProtocolSession(const std::vector<RawFrame>& frames)
{
    if (!protocol_tree_ || !details_text_ || !session_label_) {
        return; // UI elements not set
    }
    
    // Enable UI elements
    protocol_tree_->setEnabled(true);
    details_text_->setEnabled(true);
    
    // Clear previous data
    protocol_tree_->clear();
    details_text_->clear();
    parsed_frames_.clear();
    using_diagnostic_data_ = false;
    
    // Update session label
    session_label_->setText(QString("Session: %1 frames captured").arg(frames.size()));
    
    // Parse and display frames
    for (size_t i = 0; i < frames.size(); ++i) {
        ParsedFrame parsed = parseRawFrame(frames[i], static_cast<int>(i + 1));
        parsed_frames_.push_back(parsed);
        addFrameToTree(parsed, static_cast<int>(i + 1));
    }
    
    // Expand all items
    protocol_tree_->expandAll();
    
    // Select first frame if available
    if (protocol_tree_->topLevelItemCount() > 0) {
        protocol_tree_->setCurrentItem(protocol_tree_->topLevelItem(0));
    }
}

void ProtocolInspectorPane::clearSession()
{
    if (protocol_tree_) {
        protocol_tree_->clear();
        protocol_tree_->setEnabled(false);
    }
    
    if (details_text_) {
        details_text_->clear();
        details_text_->setEnabled(false);
        details_text_->setPlaceholderText("Complete upload to view protocol frame details...");
    }
    
    if (session_label_) {
        session_label_->setText("Session: No upload completed");
    }
    
    parsed_frames_.clear();
    using_diagnostic_data_ = false;
}

void ProtocolInspectorPane::onFrameSelectionChanged()
{
    if (!protocol_tree_ || !details_text_) return;
    
    QTreeWidgetItem* selectedItem = protocol_tree_->currentItem();
    if (!selectedItem) return;
    
    // Get event number from the item data
    bool ok;
    int eventIndex = selectedItem->data(0, Qt::UserRole).toInt(&ok) - 1;
    
    // Handle both legacy mock data and real diagnostic events
    if (ok && eventIndex >= 0 && eventIndex < static_cast<int>(parsed_frames_.size())) {
        const ParsedFrame& frame = parsed_frames_[eventIndex];
        
        if (using_diagnostic_data_) {
            // Enhanced diagnostic display - simplified version
            QString details = QString("=== %1 Event Details ===\n\n").arg(frame.frame_type);
            details += QString("Direction: %1\n").arg(frame.raw.direction);
            details += QString("Status: %1\n").arg(frame.status);
            details += QString("Data Length: %1 bytes\n\n").arg(frame.raw.data.size());
            
            if (!frame.raw.data.empty()) {
                details += "Raw Data (Hex):\n";
                for (size_t i = 0; i < frame.raw.data.size(); ++i) {
                    if (i % 16 == 0) details += QString("%1: ").arg(i, 4, 16, QChar('0')).toUpper();
                    details += QString("%1 ").arg(frame.raw.data[i], 2, 16, QChar('0')).toUpper();
                    if ((i + 1) % 16 == 0) details += "\n";
                }
                if (frame.raw.data.size() % 16 != 0) details += "\n\n";
                
                // Add ASCII representation
                details += "ASCII Interpretation:\n";
                QString ascii_line;
                for (size_t i = 0; i < frame.raw.data.size(); ++i) {
                    char c = static_cast<char>(frame.raw.data[i]);
                    ascii_line += (c >= 32 && c < 127) ? c : '.';
                    if ((i + 1) % 16 == 0) {
                        details += ascii_line + "\n";
                        ascii_line.clear();
                    }
                }
                if (!ascii_line.isEmpty()) {
                    details += ascii_line + "\n";
                }
            }
            
            details_text_->setPlainText(details);
        } else {
            // Legacy mock data display
            QString details = formatFrameDetails(frame);
            details_text_->setPlainText(details);
        }
    }
}

void ProtocolInspectorPane::addFrameToTree(const ParsedFrame& frame, int frame_number)
{
    QTreeWidgetItem* item = new QTreeWidgetItem(protocol_tree_);
    
    item->setText(0, QString("#%1").arg(frame_number));
    item->setText(1, frame.frame_type);
    item->setText(2, frame.status);
    
    // Store frame number for selection handling
    item->setData(0, Qt::UserRole, frame_number);
    
    // Color coding based on status
    if (frame.status.contains("ERROR") || frame.status.contains("FAILED")) {
        for (int col = 0; col < 3; ++col) {
            item->setBackground(col, QColor(139, 69, 19, 50)); // Dark red
        }
    } else if (frame.status.contains("SUCCESS") || frame.status.contains("OK")) {
        for (int col = 0; col < 3; ++col) {
            item->setBackground(col, QColor(76, 175, 80, 50)); // Green
        }
    }
}

ParsedFrame ProtocolInspectorPane::parseRawFrame(const RawFrame& raw_frame, int /* frame_number */)
{
    ParsedFrame parsed;
    parsed.raw = raw_frame;
    parsed.is_valid = false;
    
    // Validate frame structure
    if (raw_frame.data.empty()) {
        parsed.frame_type = "Empty";
        parsed.status = "INVALID";
        parsed.details = "Empty frame - no data received";
        return parsed;
    }
    
    // CockpitVM protocol analysis
    if (raw_frame.data.size() < 4) {
        parsed.frame_type = "Fragment";
        parsed.status = "INCOMPLETE";
        parsed.details = QString("Frame too short (%1 bytes) - minimum 4 bytes required").arg(raw_frame.data.size());
        return parsed;
    }
    
    // Parse CockpitVM frame header [CMD][LEN][SEQ][FLAGS]
    uint8_t cmd = raw_frame.data[0];
    uint8_t len = raw_frame.data[1];
    uint8_t seq = raw_frame.data[2];
    uint8_t flags = raw_frame.data[3];
    
    // Validate frame length
    if (static_cast<size_t>(len + 4) != raw_frame.data.size()) {
        parsed.frame_type = "Malformed";
        parsed.status = "ERROR";
        parsed.details = QString("Length mismatch: header says %1 bytes, actual %2 bytes").arg(len).arg(raw_frame.data.size() - 4);
        parsed.is_valid = true; // Still valid for analysis
        return parsed;
    }
    
    // Analyze command type
    switch (cmd) {
        case 0x01:
            parsed.frame_type = "HANDSHAKE_REQ";
            parsed.status = (flags & 0x80) ? "ACK" : "REQUEST";
            parsed.details = QString("CockpitVM handshake %1, seq=%2").arg(parsed.status.toLower()).arg(seq);
            break;
        case 0x02:
            parsed.frame_type = "PREPARE_REQ";
            parsed.status = (flags & 0x80) ? "ACK" : "REQUEST";
            parsed.details = QString("Upload preparation %1, seq=%2, payload=%3 bytes").arg(parsed.status.toLower()).arg(seq).arg(len);
            break;
        case 0x03:
            parsed.frame_type = "TRANSFER_DATA";
            parsed.status = (flags & 0x80) ? "ACK" : "DATA";
            if (len > 0 && parsed.status == "DATA") {
                uint16_t block_id = (raw_frame.data.size() > 5) ? (raw_frame.data[4] | (raw_frame.data[5] << 8)) : 0;
                parsed.details = QString("Data block transfer, block_id=%1, seq=%2, %3 bytes").arg(block_id).arg(seq).arg(len);
            } else {
                parsed.details = QString("Transfer acknowledgment, seq=%2").arg(seq);
            }
            break;
        case 0x04:
            parsed.frame_type = "VERIFY_REQ";
            parsed.status = (flags & 0x80) ? "SUCCESS" : "REQUEST";
            if (len >= 4 && parsed.status == "REQUEST") {
                uint32_t checksum = 0;
                if (raw_frame.data.size() >= 8) {
                    checksum = raw_frame.data[4] | (raw_frame.data[5] << 8) | 
                              (raw_frame.data[6] << 16) | (raw_frame.data[7] << 24);
                }
                parsed.details = QString("Verification request, checksum=0x%1, seq=%2").arg(checksum, 8, 16, QChar('0')).arg(seq);
            } else {
                parsed.details = QString("Verification %1, seq=%2").arg(parsed.status.toLower()).arg(seq);
            }
            break;
        case 0x05:
            parsed.frame_type = "STATUS_REQ";
            parsed.status = (flags & 0x80) ? "RESPONSE" : "REQUEST";
            parsed.details = QString("Status %1, seq=%2").arg(parsed.status.toLower()).arg(seq);
            break;
        case 0xFE:
            parsed.frame_type = "NACK";
            parsed.status = "ERROR";
            if (len > 0 && raw_frame.data.size() > 4) {
                uint8_t error_code = raw_frame.data[4];
                QString error_desc = getErrorDescription(error_code);
                parsed.details = QString("Negative acknowledgment, error=0x%1 (%2), seq=%3")
                                  .arg(error_code, 2, 16, QChar('0')).arg(error_desc).arg(seq);
            } else {
                parsed.details = QString("Negative acknowledgment, seq=%1").arg(seq);
            }
            break;
        case 0xFF:
            parsed.frame_type = "ERROR";
            parsed.status = "CRITICAL";
            parsed.details = QString("Critical error frame, seq=%1, flags=0x%2").arg(seq).arg(flags, 2, 16, QChar('0'));
            break;
        default:
            parsed.frame_type = "UNKNOWN";
            parsed.status = "UNKNOWN";
            parsed.details = QString("Unknown command 0x%1, seq=%2, len=%3, flags=0x%4")
                              .arg(cmd, 2, 16, QChar('0')).arg(seq).arg(len).arg(flags, 2, 16, QChar('0'));
            break;
    }
    
    // Additional analysis for direction-specific details
    if (raw_frame.direction == "TX") {
        parsed.details += " [HOST->DEVICE]";
    } else if (raw_frame.direction == "RX") {
        parsed.details += " [DEVICE->HOST]";
    }
    
    parsed.is_valid = true;
    return parsed;
}

QString ProtocolInspectorPane::getErrorDescription(uint8_t error_code)
{
    switch (error_code) {
        case 0x01: return "Invalid command";
        case 0x02: return "Invalid length";
        case 0x03: return "Invalid sequence";
        case 0x04: return "Checksum error";
        case 0x05: return "Timeout";
        case 0x10: return "Device not ready";
        case 0x11: return "Buffer overflow";
        case 0x20: return "Flash write error";
        case 0x21: return "Flash verify error";
        case 0x30: return "Protocol version mismatch";
        default: return "Unknown error";
    }
}

QString ProtocolInspectorPane::formatFrameDetails(const ParsedFrame& frame)
{
    QString details;
    
    details += QString("Frame Type: %1\n").arg(frame.frame_type);
    details += QString("Status: %1\n").arg(frame.status);
    details += QString("Direction: %1\n").arg(frame.raw.direction);
    details += QString("Timestamp: %1\n").arg(frame.raw.timestamp);
    details += QString("Data Size: %1 bytes\n").arg(frame.raw.data.size());
    details += QString("Analysis: %1\n\n").arg(frame.details);
    
    // CockpitVM Protocol Structure Analysis
    if (frame.raw.data.size() >= 4) {
        details += "CockpitVM Protocol Header:\n";
        details += QString("  Command:  0x%1 (%2)\n").arg(frame.raw.data[0], 2, 16, QChar('0')).arg(frame.frame_type);
        details += QString("  Length:   %1 bytes\n").arg(frame.raw.data[1]);
        details += QString("  Sequence: %1\n").arg(frame.raw.data[2]);
        details += QString("  Flags:    0x%1").arg(frame.raw.data[3], 2, 16, QChar('0'));
        
        // Decode flags
        QString flag_desc;
        if (frame.raw.data[3] & 0x80) flag_desc += " ACK";
        if (frame.raw.data[3] & 0x40) flag_desc += " NACK";
        if (frame.raw.data[3] & 0x20) flag_desc += " RETRY";
        if (frame.raw.data[3] & 0x10) flag_desc += " FINAL";
        if (!flag_desc.isEmpty()) {
            details += QString(" (%1)").arg(flag_desc.trimmed());
        }
        details += "\n\n";
        
        // Show payload if present
        if (frame.raw.data.size() > 4) {
            details += QString("Payload (%1 bytes):\n").arg(frame.raw.data.size() - 4);
        }
    }
    
    // Hex dump
    details += "Raw Data (Hex):\n";
    const auto& data = frame.raw.data;
    for (size_t i = 0; i < data.size(); ++i) {
        if (i > 0 && i % 16 == 0) {
            details += "\n";
        } else if (i > 0 && i % 8 == 0) {
            details += "  ";
        } else if (i > 0) {
            details += " ";
        }
        details += QString("%1").arg(data[i], 2, 16, QChar('0')).toUpper();
    }
    
    if (!data.empty()) {
        details += "\n\nASCII Representation:\n";
        for (size_t i = 0; i < data.size(); ++i) {
            char c = static_cast<char>(data[i]);
            if (c >= 32 && c <= 126) {
                details += c;
            } else {
                details += '.';
            }
            
            if ((i + 1) % 64 == 0) {
                details += "\n";
            }
        }
    }
    
    return details;
}

void ProtocolInspectorPane::displayDiagnosticSession(const diagnostics::ObservabilitySession& session)
{
    qCInfo(canopyProtocolPane) << "=== displayDiagnosticSession called ===";
    
    if (!protocol_tree_ || !details_text_ || !session_label_) {
        qCWarning(canopyProtocolPane) << "UI elements not initialized - protocol_tree_:" << (protocol_tree_ != nullptr) 
                                      << "details_text_:" << (details_text_ != nullptr) 
                                      << "session_label_:" << (session_label_ != nullptr);
        return; // UI elements not set
    }
    
    // Enable UI elements
    protocol_tree_->setEnabled(true);
    details_text_->setEnabled(true);
    
    // Clear previous data
    protocol_tree_->clear();
    details_text_->clear();
    parsed_frames_.clear();
    
    // Get comprehensive event timeline from diagnostic session
    auto timeline = session.getTimelineView();
    qCInfo(canopyProtocolPane) << "Timeline contains" << timeline.size() << "events";
    
    // Update session label with comprehensive statistics
    session_label_->setText(QString("Diagnostic Session: %1 total events (%2 timeline)")
        .arg(session.getTotalEventCount())
        .arg(timeline.size()));
    
    // Check if we have any events to display
    if (timeline.empty()) {
        qCWarning(canopyProtocolPane) << "No timeline events to display - adding placeholder";
        QTreeWidgetItem* placeholder = new QTreeWidgetItem(protocol_tree_);
        placeholder->setText(0, "#1");
        placeholder->setText(1, "No diagnostic data captured");
        placeholder->setText(2, "Upload may have failed before protocol communication");
        placeholder->setBackground(0, QColor(255, 255, 200)); // Light yellow
        details_text_->setText("No diagnostic events were captured during the upload operation.\n\nThis typically means:\n- Upload failed before establishing serial communication\n- No device was connected\n- Serial port could not be opened\n\nTry connecting a CockpitVM device and ensure the serial port is accessible.");
        return;
    }
    
    // Set flag to indicate we're using diagnostic data
    using_diagnostic_data_ = true;
    
    // Store timeline events in parsed_frames_ using a conversion approach
    parsed_frames_.clear();
    for (size_t i = 0; i < timeline.size(); ++i) {
        std::visit([this, i](const auto& event) {
            this->addDiagnosticEventToTree(event, static_cast<int>(i + 1));
            
            // Convert diagnostic event to ParsedFrame for storage
            ParsedFrame frame;
            frame.raw.timestamp = QString::fromStdString("captured");
            using T = std::decay_t<decltype(event)>;
            
            if constexpr (std::is_same_v<T, diagnostics::SerialEvent>) {
                frame.frame_type = "Serial";
                frame.status = event.event_type;
                frame.raw.direction = event.direction == diagnostics::Direction::TX ? "TX" : "RX";
                frame.raw.data = event.raw_data;
            } else if constexpr (std::is_same_v<T, diagnostics::FrameParseEvent>) {
                frame.frame_type = "Frame";
                frame.status = event.parse_status;
                frame.raw.direction = event.direction == diagnostics::Direction::TX ? "TX" : "RX";
                frame.raw.data = event.complete_frame;
            } else if constexpr (std::is_same_v<T, diagnostics::ProtocolEvent>) {
                frame.frame_type = "Protocol";
                frame.status = event.operation_status;
                frame.raw.direction = "TX"; // Protocol events are typically outgoing
            }
            
            parsed_frames_.push_back(frame);
        }, timeline[i]);
    }
    
    // Expand all items for complete visibility
    protocol_tree_->expandAll();
    
    // Select first event if available
    if (protocol_tree_->topLevelItemCount() > 0) {
        protocol_tree_->setCurrentItem(protocol_tree_->topLevelItem(0));
    }
}


template<typename EventType>
void ProtocolInspectorPane::addDiagnosticEventToTree(const EventType& event, int event_number)
{
    if (!protocol_tree_) return;
    
    QTreeWidgetItem* item = new QTreeWidgetItem(protocol_tree_);
    
    if constexpr (std::is_same_v<EventType, diagnostics::SerialEvent>) {
        item->setText(0, QString("#%1").arg(event_number));
        item->setText(1, QString("Serial %1").arg(QString::fromStdString(event.direction == diagnostics::Direction::TX ? "TX" : "RX")));
        
        // Better status description based on data size and direction
        QString status_desc;
        if (event.event_type == "timeout") {
            status_desc = "timeout";
        } else if (event.direction == diagnostics::Direction::TX) {
            status_desc = QString("sent %1 bytes").arg(event.raw_data.size());
        } else {
            status_desc = QString("recv %1 bytes").arg(event.raw_data.size());
        }
        item->setText(2, status_desc);
        item->setData(0, Qt::UserRole, event_number);
        
        // Color coding for better visibility
        if (event.event_type == "timeout") {
            item->setBackground(1, QColor(255, 200, 200)); // Light red for errors
        } else if (event.direction == diagnostics::Direction::TX) {
            item->setBackground(1, QColor(200, 255, 200)); // Light green for TX
        } else {
            item->setBackground(1, QColor(200, 200, 255)); // Light blue for RX
        }
        
    } else if constexpr (std::is_same_v<EventType, diagnostics::FrameParseEvent>) {
        item->setText(0, QString("#%1").arg(event_number));
        item->setText(1, QString("Frame %1").arg(QString::fromStdString(event.direction == diagnostics::Direction::TX ? "TX" : "RX")));
        item->setText(2, event.parse_status);
        item->setData(0, Qt::UserRole, event_number);
        
        // Color coding based on parse status
        if (event.parse_status == "success") {
            item->setBackground(2, QColor(200, 255, 200)); // Light green for success
        } else if (event.parse_status == "retry") {
            item->setBackground(2, QColor(255, 255, 200)); // Light yellow for retry
        } else if (event.parse_status == "failed") {
            item->setBackground(2, QColor(255, 200, 200)); // Light red for failure
        }
        
    } else if constexpr (std::is_same_v<EventType, diagnostics::ProtocolEvent>) {
        item->setText(0, QString("#%1").arg(event_number));
        
        // Better type description
        QString type_desc = QString("Protocol %1 %2").arg(
            QString::fromStdString(event.operation_name),
            QString::fromStdString(event.direction == diagnostics::Direction::TX ? "TX" : "RX"));
        item->setText(1, type_desc);
        item->setText(2, event.operation_status);
        item->setData(0, Qt::UserRole, event_number);
        
        // Color coding for protocol operations
        if (event.operation_status == "success") {
            item->setBackground(0, QColor(220, 255, 220)); // Light green background
        } else if (event.operation_status == "sent") {
            item->setBackground(0, QColor(220, 220, 255)); // Light blue background
        }
    }
}

