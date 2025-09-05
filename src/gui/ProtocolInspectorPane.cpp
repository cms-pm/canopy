#include "gui/ProtocolInspectorPane.h"
#include <QVBoxLayout>
#include <QTreeWidget>
#include <QTextEdit>
#include <QLabel>
#include <QHeaderView>

ProtocolInspectorPane::ProtocolInspectorPane(QWidget* parent)
    : QWidget(parent)
    , protocol_tree_(nullptr)
    , details_text_(nullptr)
    , session_label_(nullptr)
{
    // Note: The UI elements are created by the .ui file
    // We need to find them using findChild once the UI is set up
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
        // Find UI elements created by the .ui file
        protocol_tree_ = findChild<QTreeWidget*>("protocolTreeWidget");
        details_text_ = findChild<QTextEdit*>("protocolDetailsTextEdit");
        session_label_ = findChild<QLabel*>("protocolSessionLabel");
        
        if (protocol_tree_) {
            setupTreeHeaders();
            connect(protocol_tree_, &QTreeWidget::itemSelectionChanged,
                    this, &ProtocolInspectorPane::onFrameSelectionChanged);
        }
    }
    
    if (!protocol_tree_ || !details_text_ || !session_label_) {
        return; // UI elements not found
    }
    
    // Enable UI elements
    protocol_tree_->setEnabled(true);
    details_text_->setEnabled(true);
    
    // Clear previous data
    protocol_tree_->clear();
    details_text_->clear();
    parsed_frames_.clear();
    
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
}

void ProtocolInspectorPane::onFrameSelectionChanged()
{
    if (!protocol_tree_ || !details_text_) return;
    
    QTreeWidgetItem* selectedItem = protocol_tree_->currentItem();
    if (!selectedItem) return;
    
    // Get frame number from the item data
    bool ok;
    int frameIndex = selectedItem->data(0, Qt::UserRole).toInt(&ok) - 1;
    
    if (ok && frameIndex >= 0 && frameIndex < static_cast<int>(parsed_frames_.size())) {
        const ParsedFrame& frame = parsed_frames_[frameIndex];
        QString details = formatFrameDetails(frame);
        details_text_->setPlainText(details);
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

ParsedFrame ProtocolInspectorPane::parseRawFrame(const RawFrame& raw_frame, int frame_number)
{
    ParsedFrame parsed;
    parsed.raw = raw_frame;
    parsed.is_valid = false;
    
    // Basic frame parsing (placeholder implementation)
    if (raw_frame.data.empty()) {
        parsed.frame_type = "Empty";
        parsed.status = "INVALID";
        parsed.details = "Empty frame";
        return parsed;
    }
    
    // Simple frame type detection based on first byte (placeholder logic)
    uint8_t firstByte = raw_frame.data[0];
    switch (firstByte) {
        case 0x01:
            parsed.frame_type = "Handshake";
            parsed.status = "OK";
            break;
        case 0x02:
            parsed.frame_type = "Prepare";
            parsed.status = "OK";
            break;
        case 0x03:
            parsed.frame_type = "Transfer";
            parsed.status = "OK";
            break;
        case 0x04:
            parsed.frame_type = "Verify";
            parsed.status = "OK";
            break;
        case 0xFF:
            parsed.frame_type = "Error";
            parsed.status = "ERROR";
            break;
        default:
            parsed.frame_type = "Unknown";
            parsed.status = "UNKNOWN";
            break;
    }
    
    parsed.is_valid = true;
    parsed.details = QString("Frame #%1: %2 bytes").arg(frame_number).arg(raw_frame.data.size());
    
    return parsed;
}

QString ProtocolInspectorPane::formatFrameDetails(const ParsedFrame& frame)
{
    QString details;
    
    details += QString("Frame Type: %1\n").arg(frame.frame_type);
    details += QString("Status: %1\n").arg(frame.status);
    details += QString("Direction: %1\n").arg(frame.raw.direction);
    details += QString("Timestamp: %1\n").arg(frame.raw.timestamp);
    details += QString("Data Size: %1 bytes\n\n").arg(frame.raw.data.size());
    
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