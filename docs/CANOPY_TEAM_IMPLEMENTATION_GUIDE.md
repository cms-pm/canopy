# Canopy Team Implementation Guide - Enhanced Protocol V2.0

**Document Version**: 1.0  
**Target Platform**: Qt6 C++ GUI Application  
**Date**: 2025-09-07  
**Status**: Implementation Ready

## Overview

This guide provides specific implementation details for the Canopy team to integrate Enhanced Protocol V2.0 features into the Canopy GUI application, focusing on the Device Information Pane and enhanced verification workflows.

## Architecture Integration

### Shared Protocol Library Integration
```cpp
// Add to CMakeLists.txt
find_package(PkgConfig REQUIRED)
pkg_check_modules(BOOTLOADER_PROTOCOL REQUIRED bootloader-protocol)

target_link_libraries(canopy 
    ${BOOTLOADER_PROTOCOL_LIBRARIES}
)

target_include_directories(canopy PRIVATE
    ${BOOTLOADER_PROTOCOL_INCLUDE_DIRS}
)
```

### Enhanced ProtocolClient Implementation
```cpp
// include/protocol/EnhancedProtocolClient.h
#include <bootloader_protocol/protocol_client.h>
#include "enhanced_bootloader.pb.h"

class EnhancedProtocolClient : public ProtocolClient {
public:
    // NEW V2.0 DEVICE OPERATIONS
    std::expected<DeviceInfo, ProtocolError> queryDeviceInformation(
        bool include_memory_layout = true,
        bool include_device_id = true);
    
    // NEW V2.0 FLASH READBACK
    std::expected<std::vector<uint8_t>, ProtocolError> readFlashRegion(
        uint32_t address, 
        uint32_t length,
        std::function<void(int)> progress_callback = nullptr);
    
    // ENHANCED UPLOAD WITH VERIFICATION
    std::expected<UploadResult, ProtocolError> uploadBytecodeWithVerification(
        const QString& device_path, 
        const std::vector<uint8_t>& bytecode_data,
        bool enable_readback_verification = true);

private:
    // Session-based device info caching
    std::optional<DeviceInfo> cached_device_info_;
    QString current_device_session_;
    
    // Chunked read implementation
    std::expected<std::vector<uint8_t>, ProtocolError> performChunkedRead(
        uint32_t start_address, uint32_t total_length);
    
    // Enhanced verification
    struct VerificationReport {
        bool hash_verified;           // SHA-256 match
        bool crc_verified;           // CRC32 match  
        bool readback_verified;      // Byte-by-byte match
        QByteArray first_difference; // First 16 bytes that differ
        uint32_t difference_offset;  // Byte offset of first difference
        QString verification_status; // Human-readable status
    };
    
    std::expected<VerificationReport, ProtocolError> performFullVerification(
        const std::vector<uint8_t>& original_bytecode);
};

struct DeviceInfo {
    QString device_model;         // "STM32G431CB"
    QString bootloader_version;   // "4.6.0-enhanced-20250107"
    uint32_t flash_total_size;    // 131072
    uint32_t flash_page_size;     // 2048
    uint32_t test_page_address;   // 0x0801F800
    QByteArray unique_device_id;  // 12 bytes STM32G4 UID
    QString hardware_revision;    // Hardware board revision
    
    struct MemoryRegion {
        QString name;             // "Bootloader", "Hypervisor", "Bytecode"  
        uint32_t start_address;   
        uint32_t end_address;
        uint32_t size_bytes;
        QString description;
    };
    std::vector<MemoryRegion> memory_regions;
};
```

## Device Information Pane Implementation

### Main UI Component
```cpp
// include/gui/DeviceInformationPane.h
class DeviceInformationPane : public QWidget {
    Q_OBJECT

public:
    explicit DeviceInformationPane(QWidget* parent = nullptr);
    ~DeviceInformationPane() = default;

public slots:
    void onDeviceChanged(const QString& device_path);
    void onBytecodeUploaded(); // Refresh verification status

private slots:
    void onQueryDeviceClicked();
    void onReadFlashClicked(); 
    void onVerifyBytecodeClicked();
    void onTestHandshakeClicked();

private:
    void setupUI();
    void setupDeviceIdentitySection();
    void setupMemoryLayoutSection();
    void setupFlashInspectionSection();
    void setupProtocolTestSection();
    
    void populateDeviceInfo(const DeviceInfo& info);
    void displayFlashContents(const std::vector<uint8_t>& data, uint32_t address);
    void displayVerificationResults(const VerificationReport& report);
    void logProtocolResult(const QString& command, const QString& result);
    void clearCachedInfo();

    // UI Components
    QVBoxLayout* main_layout_;
    
    // Device Identity Section
    QGroupBox* device_identity_group_;
    QLabel* device_model_label_;
    QLabel* bootloader_version_label_;
    QLabel* unique_id_label_;
    QLabel* hardware_revision_label_;
    
    // Memory Layout Section
    QGroupBox* memory_layout_group_;
    QTreeWidget* memory_regions_tree_;   
    QProgressBar* flash_usage_bar_;
    QLabel* flash_usage_label_;
    
    // Flash Inspection Section  
    QGroupBox* flash_inspection_group_;
    QComboBox* read_region_selector_;    // Bootloader/Hypervisor/Bytecode/Test
    QSpinBox* read_address_input_;       // Custom address input
    QSpinBox* read_length_input_;        // Read length input
    QPushButton* read_flash_button_;
    QHexEdit* flash_hex_viewer_;         // Raw flash contents display
    QProgressBar* read_progress_bar_;
    
    // Protocol Testing Section
    QGroupBox* protocol_test_group_;
    QPushButton* test_handshake_button_;
    QPushButton* query_device_button_;
    QTextEdit* protocol_log_;            // Command results log
    
    // Verification Section
    QGroupBox* verification_group_;
    QLabel* verification_status_icon_;   // Green checkmark / Red X
    QLabel* verification_status_text_;   // "Verified" / "Failed" / "Not Available"
    QPushButton* verify_bytecode_button_;
    QTextEdit* verification_details_;    // Detailed verification report
    
    // Backend
    std::shared_ptr<EnhancedProtocolClient> protocol_client_;
    QString current_device_path_;
    std::optional<DeviceInfo> current_device_info_;
    std::vector<uint8_t> last_uploaded_bytecode_; // For verification
};
```

### Device Information Display Implementation
```cpp
// src/gui/DeviceInformationPane.cpp
void DeviceInformationPane::populateDeviceInfo(const DeviceInfo& info) {
    // Update device identity
    device_model_label_->setText(info.device_model);
    bootloader_version_label_->setText(info.bootloader_version);
    
    // Format unique ID as hex string
    QString uid_hex = info.unique_device_id.toHex(':').toUpper();
    unique_id_label_->setText(uid_hex);
    
    hardware_revision_label_->setText(info.hardware_revision);
    
    // Populate memory layout tree
    memory_regions_tree_->clear();
    for (const auto& region : info.memory_regions) {
        QTreeWidgetItem* item = new QTreeWidgetItem(memory_regions_tree_);
        item->setText(0, region.name);
        item->setText(1, QString("0x%1").arg(region.start_address, 8, 16, QChar('0')));
        item->setText(2, QString("0x%1").arg(region.end_address, 8, 16, QChar('0')));
        item->setText(3, QString("%1 KB").arg(region.size_bytes / 1024));
        item->setText(4, region.description);
        
        // Color code regions
        if (region.name == "Bootloader") {
            item->setBackground(0, QColor(255, 200, 200));  // Light red
        } else if (region.name == "Hypervisor") {
            item->setBackground(0, QColor(200, 200, 255));  // Light blue
        } else if (region.name == "Bytecode") {
            item->setBackground(0, QColor(200, 255, 200));  // Light green
        }
    }
    
    // Update flash usage bar
    uint32_t used_flash = 0; // Calculate based on regions
    int usage_percentage = (used_flash * 100) / info.flash_total_size;
    flash_usage_bar_->setValue(usage_percentage);
    flash_usage_label_->setText(QString("Flash Usage: %1 KB / %2 KB (%3%)")
        .arg(used_flash / 1024)
        .arg(info.flash_total_size / 1024)
        .arg(usage_percentage));
}
```

### Flash Reading Implementation
```cpp
void DeviceInformationPane::onReadFlashClicked() {
    if (!protocol_client_) return;
    
    // Get read parameters from UI
    uint32_t address = read_address_input_->value();
    uint32_t length = read_length_input_->value();
    
    // Validate parameters
    if (length > 2048) {  // Limit to one page
        QMessageBox::warning(this, "Invalid Length", 
            "Read length cannot exceed 2048 bytes (one flash page)");
        return;
    }
    
    read_progress_bar_->setValue(0);
    read_flash_button_->setEnabled(false);
    
    // Perform chunked read with progress updates
    auto progress_callback = [this](int progress) {
        read_progress_bar_->setValue(progress);
    };
    
    auto future = std::async(std::launch::async, [this, address, length, progress_callback]() {
        return protocol_client_->readFlashRegion(address, length, progress_callback);
    });
    
    // Wait for completion and update UI
    auto result = future.get();
    read_flash_button_->setEnabled(true);
    
    if (result.has_value()) {
        displayFlashContents(result.value(), address);
        logProtocolResult("Flash Read", 
            QString("Successfully read %1 bytes from 0x%2")
                .arg(result.value().size())
                .arg(address, 8, 16, QChar('0')));
    } else {
        QMessageBox::warning(this, "Flash Read Failed", result.error().message);
        logProtocolResult("Flash Read", QString("Failed: %1").arg(result.error().message));
    }
}

void DeviceInformationPane::displayFlashContents(const std::vector<uint8_t>& data, uint32_t address) {
    // Convert to QByteArray for hex editor
    QByteArray flash_data(reinterpret_cast<const char*>(data.data()), data.size());
    
    // Update hex editor with flash contents
    flash_hex_viewer_->setData(flash_data);
    flash_hex_viewer_->setBaseAddress(address);
    
    // Add ASCII interpretation
    flash_hex_viewer_->setReadOnly(true);
    flash_hex_viewer_->setHighlightingEnabled(true);
}
```

### Enhanced Verification Implementation
```cpp
void DeviceInformationPane::onVerifyBytecodeClicked() {
    if (last_uploaded_bytecode_.empty()) {
        verification_status_text_->setText("No bytecode to verify");
        verification_status_icon_->setPixmap(QIcon(":/icons/warning.svg").pixmap(16));
        return;
    }
    
    verify_bytecode_button_->setEnabled(false);
    verification_status_text_->setText("Verifying...");
    verification_status_icon_->setPixmap(QIcon(":/icons/loading.gif").pixmap(16));
    
    auto future = std::async(std::launch::async, [this]() {
        return protocol_client_->performFullVerification(last_uploaded_bytecode_);
    });
    
    auto result = future.get();
    verify_bytecode_button_->setEnabled(true);
    
    if (result.has_value()) {
        displayVerificationResults(result.value());
    } else {
        verification_status_text_->setText("Verification failed");
        verification_status_icon_->setPixmap(QIcon(":/icons/error.svg").pixmap(16));
        verification_details_->setText(QString("Error: %1").arg(result.error().message));
    }
}

void DeviceInformationPane::displayVerificationResults(const VerificationReport& report) {
    // Update status icon and text
    if (report.hash_verified && report.crc_verified && report.readback_verified) {
        verification_status_text_->setText("✅ Verified");
        verification_status_icon_->setPixmap(QIcon(":/icons/success.svg").pixmap(16));
        verification_status_icon_->setStyleSheet("color: green;");
    } else {
        verification_status_text_->setText("❌ Verification Failed");
        verification_status_icon_->setPixmap(QIcon(":/icons/error.svg").pixmap(16));
        verification_status_icon_->setStyleSheet("color: red;");
    }
    
    // Detailed verification report
    QString details;
    details += QString("Hash Verification: %1\n").arg(report.hash_verified ? "✅ PASS" : "❌ FAIL");
    details += QString("CRC32 Verification: %1\n").arg(report.crc_verified ? "✅ PASS" : "❌ FAIL");
    details += QString("Readback Verification: %1\n").arg(report.readback_verified ? "✅ PASS" : "❌ FAIL");
    
    if (!report.readback_verified && !report.first_difference.isEmpty()) {
        details += QString("\nFirst difference at offset 0x%1:\n")
            .arg(report.difference_offset, 8, 16, QChar('0'));
        details += QString("Expected: %1\n").arg(report.first_difference.left(8).toHex(' '));
        details += QString("Actual:   %1\n").arg(report.first_difference.right(8).toHex(' '));
    }
    
    details += QString("\nOverall Status: %1").arg(report.verification_status);
    verification_details_->setText(details);
}
```

## Integration with Main Application

### MainWindow Integration
```cpp
// src/gui/MainWindow.cpp - Updated upload workflow
void MainWindow::onUploadComplete() {
    // Store bytecode for verification  
    if (device_info_pane_) {
        device_info_pane_->onBytecodeUploaded();
    }
    
    // Update status
    status_label_->setText("Upload complete - verification available");
}

void MainWindow::onDeviceSelectionChanged(const QString& device_path) {
    // Notify device info pane of device change
    if (device_info_pane_) {
        device_info_pane_->onDeviceChanged(device_path);
    }
}
```

### Enhanced Diagnostic Integration
```cpp
// The Device Information Pane operates independently from diagnostic capture
// but can display diagnostic session results for correlation

void DeviceInformationPane::onDiagnosticSessionComplete(
    const std::unique_ptr<diagnostics::ObservabilitySession>& session) {
    
    // Log enhanced protocol messages
    auto events = session->getTimelineView();
    for (const auto& event : events) {
        if (auto protocol_event = std::get_if<diagnostics::ProtocolEvent>(&event)) {
            // Check for DeviceInfoResponse, FlashReadResponse messages
            QString event_desc = QString("Protocol: %1 %2")
                .arg(protocol_event->operation_name)
                .arg(protocol_event->direction == diagnostics::Direction::TX ? "→" : "←");
            logProtocolResult("Diagnostic", event_desc);
        }
    }
}
```

## UI Resource Integration

### Qt Designer Integration (.ui files)
```xml
<!-- resources/device_information_pane.ui -->
<?xml version="1.0" encoding="UTF-8"?>
<ui version="4.0">
 <class>DeviceInformationPane</class>
 <widget class="QWidget" name="DeviceInformationPane">
  <!-- Device Identity Group -->
  <widget class="QGroupBox" name="deviceIdentityGroup">
   <property name="title">
    <string>Device Identity</string>
   </property>
   <!-- ... device identity controls ... -->
  </widget>
  
  <!-- Memory Layout Group -->
  <widget class="QGroupBox" name="memoryLayoutGroup">
   <property name="title">
    <string>Memory Layout</string>
   </property>
   <!-- ... memory layout tree and progress bar ... -->
  </widget>
  
  <!-- Flash Inspection Group -->
  <widget class="QGroupBox" name="flashInspectionGroup">
   <property name="title">
    <string>Flash Memory Inspection</string>
   </property>
   <!-- ... flash read controls and hex viewer ... -->
  </widget>
  
  <!-- Verification Group -->
  <widget class="QGroupBox" name="verificationGroup">
   <property name="title">
    <string>Bytecode Verification</string>
   </property>
   <!-- ... verification status and controls ... -->
  </widget>
 </widget>
</ui>
```

### Icon Resources
```qrc
<!-- resources/canopy.qrc - Add new icons for device info -->
<RCC>
    <qresource prefix="/icons">
        <!-- ... existing icons ... -->
        <file>device-info.svg</file>
        <file>memory-chip.svg</file>
        <file>flash-read.svg</file>
        <file>verification-success.svg</file>
        <file>verification-failed.svg</file>
        <file>protocol-test.svg</file>
    </qresource>
</RCC>
```

## Testing Integration

### Unit Test Framework
```cpp
// tests/test_device_information_pane.cpp
class TestDeviceInformationPane : public QObject {
    Q_OBJECT

private slots:
    void testDeviceInfoDisplay();
    void testFlashReadOperation();
    void testVerificationWorkflow();
    void testProtocolCommandTesting();

private:
    std::unique_ptr<DeviceInformationPane> device_pane_;
    std::shared_ptr<MockEnhancedProtocolClient> mock_client_;
};
```

## Compliance Checklist

### Implementation Verification
- [ ] Device Information Pane displays all required device details
- [ ] Flash reading supports chunked operations with progress indication
- [ ] Enhanced verification compares hash, CRC32, and readback data
- [ ] Protocol testing interface allows manual command execution
- [ ] Session-based device info caching works correctly
- [ ] UI updates reflect real-time protocol operation status
- [ ] Error handling provides clear user feedback
- [ ] Integration with diagnostic capture maintains independence

### User Experience Requirements
- [ ] Device information loads within 2 seconds of device selection
- [ ] Flash reading shows progress for operations > 1 second  
- [ ] Verification results display immediately with clear pass/fail status
- [ ] Protocol test log maintains history for debugging
- [ ] Memory layout visualization helps identify target regions
- [ ] Hex viewer allows inspection of flash contents
- [ ] All operations can be cancelled by user

---

**Implementation Authority**: Enhanced bootloader protocol specification  
**Status**: Ready for Canopy Claude agent implementation