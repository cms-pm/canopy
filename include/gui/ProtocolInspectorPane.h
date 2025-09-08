#pragma once

#include <QWidget>
#include <QTreeWidget>
#include <QTextEdit>
#include <QLabel>
#include <QString>
#include <vector>
#include <memory>
#include <variant>

// Forward declaration for diagnostics integration
namespace diagnostics {
    class ObservabilitySession;
}

struct RawFrame {
    std::vector<uint8_t> data;
    QString timestamp;
    QString direction; // "TX" or "RX"
};

struct ParsedFrame {
    RawFrame raw;
    QString frame_type;
    QString status;
    QString details;
    bool is_valid;
};

class ProtocolInspectorPane : public QWidget
{
    Q_OBJECT

public:
    explicit ProtocolInspectorPane(QWidget* parent = nullptr);
    ~ProtocolInspectorPane() = default;

    void setUIElements(QTreeWidget* tree, QTextEdit* details_text, QLabel* session_label);
    void displayProtocolSession(const std::vector<RawFrame>& frames); // Legacy mock data support
    void displayDiagnosticSession(const diagnostics::ObservabilitySession& session); // Real captured data
    void clearSession();

private slots:
    void onFrameSelectionChanged();

private:
    void setupTreeHeaders();
    void addFrameToTree(const ParsedFrame& frame, int frame_number);
    ParsedFrame parseRawFrame(const RawFrame& raw_frame, int frame_number);
    QString formatFrameDetails(const ParsedFrame& frame);
    QString getErrorDescription(uint8_t error_code);
    
    // Real diagnostic data integration  
    template<typename EventType>
    void addDiagnosticEventToTree(const EventType& event, int event_number);
    

private:
    QTreeWidget* protocol_tree_;
    QTextEdit* details_text_;
    QLabel* session_label_;
    
    std::vector<ParsedFrame> parsed_frames_;
    bool using_diagnostic_data_ = false; // Flag to indicate which data type we're using
};