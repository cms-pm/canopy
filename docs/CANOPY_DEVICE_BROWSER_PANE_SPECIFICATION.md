# Canopy Device Information/Browser Pane Specification

**Document Version**: 1.0  
**Target Platform**: Qt6 C++ GUI Application - Advanced Tab  
**Date**: 2025-09-07  
**Status**: Implementation Ready

## Executive Summary

The Device Information/Browser Pane is a comprehensive systems integrator tool that provides complete visibility into CockpitVM device state, memory layout, and bytecode contents. This pane leverages Enhanced Bootloader Protocol V2.0 to enable field deployment troubleshooting, bytecode verification, and device forensics without requiring SWD/debug interfaces.

## Design Philosophy and User Intent

### Primary Use Cases

1. **Systems Integration Verification**
   - Validate device identity and capabilities before deployment
   - Confirm correct bootloader version and hardware configuration
   - Verify memory layout matches expected deployment target

2. **Field Deployment Troubleshooting**  
   - Diagnose upload failures through comprehensive device inspection
   - Compare expected vs actual bytecode in flash memory
   - Identify device-specific issues in production environments

3. **Bytecode Forensics and Analysis**
   - Browse uploaded bytecode in human-readable format
   - Verify bytecode integrity through multiple verification methods
   - Analyze bytecode patterns for debugging and optimization

4. **Production Quality Assurance**
   - Ensure consistent device configuration across production batches
   - Validate flash programming success with cryptographic verification
   - Document device state for compliance and audit trails

### Design Principles

- **Progressive Disclosure**: Essential information first, detailed analysis on demand
- **Systems Integrator Focus**: Professional-grade verification tools, not end-user features  
- **Non-Intrusive Operation**: Device inspection without affecting operational state
- **Comprehensive Verification**: Multi-layer validation (hash, CRC, readback)
- **Visual Data Representation**: Hex dumps, memory maps, verification status indicators

## Pane Architecture and Layout

### Main UI Structure
```
┌─────────────────────────────────────────────────────────────────┐
│                    Device Information/Browser                    │
├─────────────────────────────────────────────────────────────────┤
│  ┌─────────────────┐  ┌─────────────────┐  ┌─────────────────┐  │
│  │  Device Identity │  │  Memory Layout  │  │ Protocol Testing│  │
│  │                 │  │                 │  │                 │  │
│  │ • Model         │  │ • Region Map    │  │ • Handshake     │  │
│  │ • Bootloader    │  │ • Usage Chart   │  │ • Device Query  │  │
│  │ • Unique ID     │  │ • Target Page   │  │ • Manual Cmds   │  │
│  │ • Hardware Rev  │  │                 │  │                 │  │
│  └─────────────────┘  └─────────────────┘  └─────────────────┘  │
├─────────────────────────────────────────────────────────────────┤
│                    Bytecode Browser & Verification              │
│  ┌─────────────────────────────────────────┐  ┌─────────────────┐│
│  │            Flash Memory Viewer          │  │  Verification   ││
│  │                                         │  │     Center     ││
│  │  Address    Hex Data         ASCII      │  │                 ││
│  │  -------    --------         -----      │  │ Status: ✅ PASS ││
│  │  0x1F800:   01 23 45 67 89  .#Eg.      │  │                 ││
│  │  0x1F805:   AB CD EF 01 23  .....      │  │ Hash:    ✅     ││
│  │  0x1F80A:   45 67 89 AB CD  Eg...      │  │ CRC32:   ✅     ││
│  │  ...                                    │  │ Readback: ✅    ││
│  │                                         │  │                 ││
│  │  [Read Region] [Export] [Compare]       │  │ [Verify Now]    ││
│  └─────────────────────────────────────────┘  └─────────────────┘│
└─────────────────────────────────────────────────────────────────┘
```

## Component Specifications

### 1. Device Identity Section

#### Purpose
Display comprehensive device identification and configuration information for systems integration validation.

#### Data Sources
- **Enhanced Bootloader Protocol V2.0**: `DeviceInfoRequest`/`DeviceInfoResponse`
- **Session Caching**: Device info cached per device connection
- **Hardware Integration**: STM32G4 unique device ID extraction

#### UI Components
```cpp
class DeviceIdentityWidget : public QGroupBox {
    Q_OBJECT
    
public:
    explicit DeviceIdentityWidget(QWidget* parent = nullptr);
    
    void updateDeviceInfo(const DeviceInfo& info);
    void clearDeviceInfo();
    
private:
    QLabel* device_model_label_;        // "STM32G431CB WeAct Studio"
    QLabel* bootloader_version_label_;  // "4.6.0-enhanced-20250107"
    QLabel* unique_device_id_label_;    // "AB:CD:EF:01:23:45:67:89:AB:CD:EF:01"
    QLabel* hardware_revision_label_;   // "Rev 1.2" or "Unknown"
    QLabel* flash_size_label_;          // "128 KB Flash, 32 KB RAM"
    QPushButton* refresh_info_button_;
    QPushButton* export_info_button_;   // Export device info as JSON
};
```

#### Display Format
```
Device Model:      STM32G431CB WeAct Studio CoreBoard
Bootloader:        4.6.0-enhanced-20250107  
Unique Device ID:  AB:CD:EF:01:23:45:67:89:AB:CD:EF:01
Hardware Rev:      Rev 1.2
Flash Memory:      128 KB total, 2 KB pages
Connection:        /dev/ttyUSB0 @ 115200 baud
Last Updated:      2025-09-07 14:23:17
```

### 2. Memory Layout Section

#### Purpose
Visual representation of device memory organization with focus on bytecode target regions and usage analysis.

#### Data Sources
- **Memory Region Boundaries**: From `DeviceInfoResponse`
- **Usage Calculation**: Based on known bootloader/hypervisor sizes
- **Target Highlighting**: Emphasize Page 63 test region (0x0801F800)

#### UI Components
```cpp
class MemoryLayoutWidget : public QGroupBox {
    Q_OBJECT
    
public:
    explicit MemoryLayoutWidget(QWidget* parent = nullptr);
    
    void updateMemoryLayout(const DeviceInfo& info);
    QTreeWidget* getMemoryTree() { return memory_tree_; }
    
signals:
    void regionSelected(uint32_t start_address, uint32_t length);
    
private:
    QTreeWidget* memory_tree_;          // Hierarchical memory map
    QProgressBar* flash_usage_bar_;     // Overall flash utilization  
    QLabel* usage_summary_label_;       // "98 KB used, 30 KB free"
    QPushButton* export_map_button_;    // Export memory map
    
    void setupMemoryTree();
    void addMemoryRegion(const QString& name, uint32_t start, uint32_t end, 
                        const QString& description, const QColor& color);
};
```

#### Memory Tree Structure
```
📁 STM32G431CB Flash Memory (128 KB)
├── 🔧 Bootloader Region (16 KB)
│   ├── Start: 0x08000000
│   ├── End: 0x08003FFF  
│   └── Status: Protected
├── ⚙️ Hypervisor Region (48 KB)
│   ├── Start: 0x08004000
│   ├── End: 0x0800FFFF
│   └── Status: System
└── 💾 Bytecode Region (64 KB)
    ├── Start: 0x08010000
    ├── End: 0x0801FFFF
    ├── Pages 32-62: User Code Area
    └── 🎯 Page 63 (Test Target): 0x0801F800-0x0801FFFF
```

### 3. Protocol Testing Section

#### Purpose
Interactive protocol command testing for systems integrator debugging and device validation.

#### Data Sources
- **Live Protocol Commands**: Direct `EnhancedProtocolClient` integration
- **Command History**: Persistent log of protocol interactions
- **Performance Metrics**: Command execution timing and success rates

#### UI Components
```cpp
class ProtocolTestingWidget : public QGroupBox {
    Q_OBJECT
    
public:
    explicit ProtocolTestingWidget(QWidget* parent = nullptr);
    
public slots:
    void onTestHandshakeClicked();
    void onQueryDeviceInfoClicked();
    void onSendCustomCommandClicked();
    
private:
    QPushButton* test_handshake_button_;
    QPushButton* query_device_button_;
    QPushButton* custom_command_button_;
    QTextEdit* protocol_log_;           // Command history and results
    QLabel* connection_status_label_;   // "Connected" / "Disconnected"
    QLabel* last_command_time_label_;   // Performance timing
    
    void logProtocolResult(const QString& command, const QString& result, 
                          int duration_ms, bool success);
};
```

#### Protocol Log Format
```
[14:23:17.123] HANDSHAKE → Success (87ms)
  Request:  HandshakeRequest { capabilities: "flash_program,verify,error_recovery" }
  Response: HandshakeResponse { version: "4.6.0-enhanced", capabilities: "..." }

[14:23:18.456] DEVICE_INFO → Success (42ms)  
  Request:  DeviceInfoRequest { include_memory_layout: true, include_device_id: true }
  Response: DeviceInfoResponse { device_model: "STM32G431CB", flash_total_size: 131072 }

[14:23:19.789] FLASH_READ → Success (156ms)
  Request:  FlashReadRequest { address: 0x0801F800, length: 256, chunk_sequence: 0 }
  Response: FlashReadResponse { actual_length: 256, chunk_sequence: 0, has_more: false }
```

### 4. Bytecode Browser & Verification Center

#### Purpose
Comprehensive bytecode inspection and verification tools for production quality assurance and forensic analysis.

#### Data Sources
- **Flash Readback**: Via `FlashReadRequest`/`FlashReadResponse` protocol
- **Original Bytecode**: Cached from last upload operation
- **Verification Data**: Hash, CRC32, readback comparison results
- **Analysis Metadata**: File size, upload timestamp, verification status

#### Flash Memory Viewer Component
```cpp
class FlashMemoryViewer : public QWidget {
    Q_OBJECT
    
public:
    explicit FlashMemoryViewer(QWidget* parent = nullptr);
    
    void displayFlashData(const QByteArray& data, uint32_t base_address);
    void highlightDifferences(const QByteArray& expected, const QByteArray& actual);
    void setReadOnlyMode(bool readonly);
    
signals:
    void addressSelected(uint32_t address);
    void dataExportRequested(const QByteArray& data);
    
private:
    QHexEdit* hex_editor_;              // Primary hex/ASCII display
    QLabel* address_range_label_;       // "0x0801F800 - 0x0801FFFF"
    QLabel* data_size_label_;           // "2048 bytes loaded"
    QProgressBar* read_progress_bar_;   // For chunked read operations
    QPushButton* read_region_button_;
    QPushButton* export_data_button_;
    QPushButton* compare_button_;       // Compare with expected
    QComboBox* region_selector_;        // Quick region selection
    
    struct ReadOptions {
        uint32_t start_address;
        uint32_t length;
        QString region_name;
    };
    
    void setupRegionSelector();
    void performFlashRead(uint32_t address, uint32_t length);
};
```

#### Verification Center Component
```cpp
class VerificationCenter : public QWidget {
    Q_OBJECT
    
public:
    explicit VerificationCenter(QWidget* parent = nullptr);
    
    void updateVerificationStatus(const VerificationReport& report);
    void setExpectedBytecode(const QByteArray& bytecode);
    void clearVerificationData();
    
signals:
    void verificationRequested();
    void detailedReportRequested();
    
private:
    QLabel* overall_status_icon_;       // ✅❌⚠️ icons
    QLabel* overall_status_text_;       // "VERIFIED" / "FAILED" / "PENDING"
    QLabel* hash_status_label_;         // "Hash: ✅ PASS"
    QLabel* crc_status_label_;          // "CRC32: ✅ PASS"  
    QLabel* readback_status_label_;     // "Readback: ❌ FAIL"
    QPushButton* verify_now_button_;
    QPushButton* detailed_report_button_;
    QLabel* last_verification_time_;    // "Last verified: 14:23:45"
    
    // Detailed verification data
    QTextEdit* verification_details_;   // Hidden by default, shown on request
    QString verification_summary_;      // Cached detailed report
    
    void updateStatusIndicators(bool hash_ok, bool crc_ok, bool readback_ok);
    void showDetailedReport();
};
```

#### Verification Status Display
```
┌─────────────────────┐
│   Verification      │
│      Center         │
│                     │
│ Status: ✅ VERIFIED │
│                     │
│ Hash (SHA-256): ✅  │
│ CRC32:          ✅  │  
│ Readback:       ✅  │
│                     │
│ Verified: 256/256   │
│ bytes match         │
│                     │
│ Last check:         │
│ 14:23:45 (2s ago)   │
│                     │
│ [Verify Now]        │
│ [Detailed Report]   │
└─────────────────────┘
```

## Integration with Enhanced Protocol V2.0

### Protocol Command Mapping

#### Device Information Refresh
```cpp
void DeviceInformationBrowserPane::refreshDeviceInfo() {
    if (!protocol_client_) return;
    
    auto future = std::async(std::launch::async, [this]() {
        return protocol_client_->queryDeviceInformation(true, true);
    });
    
    // Update UI on completion
    auto device_info = future.get();
    if (device_info.has_value()) {
        device_identity_widget_->updateDeviceInfo(device_info.value());
        memory_layout_widget_->updateMemoryLayout(device_info.value());
        cached_device_info_ = device_info.value();
    } else {
        showError("Device Info Query Failed", device_info.error().message);
    }
}
```

#### Flash Region Reading
```cpp
void DeviceInformationBrowserPane::readFlashRegion(uint32_t address, uint32_t length) {
    flash_memory_viewer_->setReadProgress(0);
    
    auto progress_callback = [this](int progress) {
        QMetaObject::invokeMethod(this, [this, progress]() {
            flash_memory_viewer_->setReadProgress(progress);
        });
    };
    
    auto future = std::async(std::launch::async, [=]() {
        return protocol_client_->readFlashRegion(address, length, progress_callback);
    });
    
    auto flash_data = future.get();
    if (flash_data.has_value()) {
        QByteArray data(reinterpret_cast<const char*>(flash_data.value().data()), 
                       flash_data.value().size());
        flash_memory_viewer_->displayFlashData(data, address);
        
        // Auto-trigger verification if this is the test page
        if (address == 0x0801F800 && !last_uploaded_bytecode_.isEmpty()) {
            performBytecodeVerification();
        }
    } else {
        showError("Flash Read Failed", flash_data.error().message);
    }
}
```

#### Comprehensive Verification
```cpp
void DeviceInformationBrowserPane::performBytecodeVerification() {
    if (last_uploaded_bytecode_.isEmpty()) {
        verification_center_->updateVerificationStatus(VerificationReport{
            .hash_verified = false,
            .crc_verified = false, 
            .readback_verified = false,
            .verification_status = "No bytecode available for verification"
        });
        return;
    }
    
    verification_center_->setVerifying(true);
    
    auto future = std::async(std::launch::async, [this]() {
        return protocol_client_->performFullVerification(last_uploaded_bytecode_);
    });
    
    auto verification_result = future.get();
    verification_center_->setVerifying(false);
    
    if (verification_result.has_value()) {
        verification_center_->updateVerificationStatus(verification_result.value());
        
        // If there are differences, highlight them in the hex viewer
        if (!verification_result.value().readback_verified) {
            highlightVerificationDifferences(verification_result.value());
        }
    } else {
        showError("Verification Failed", verification_result.error().message);
    }
}
```

## User Workflow Integration

### Workflow 1: Initial Device Connection
```
1. User selects serial device in Simple tab
2. Device Information/Browser pane automatically queries device info
3. Memory layout displayed with current usage statistics
4. Connection status updated in Protocol Testing section
5. Verification Center shows "No bytecode to verify" state
```

### Workflow 2: Post-Upload Verification
```
1. User uploads bytecode via Simple tab
2. Device Browser pane receives upload completion signal
3. Flash memory viewer automatically reads test page (0x0801F800)
4. Verification Center performs comprehensive verification
5. Results displayed with pass/fail status and detailed breakdown
6. If verification fails, differences highlighted in hex viewer
```

### Workflow 3: Systems Integration Debugging
```
1. Systems integrator encounters field deployment issue
2. Connects to suspect device via Canopy Advanced tab
3. Reviews Device Identity for version/configuration mismatches
4. Examines Memory Layout for unexpected usage patterns
5. Uses Protocol Testing to validate communication
6. Reads flash regions to inspect actual programmed content
7. Compares against expected bytecode using Verification Center
8. Exports diagnostic data for further analysis
```

### Workflow 4: Production Quality Assurance
```
1. QA engineer connects to production device
2. Captures complete device fingerprint (ID, version, memory map)
3. Verifies uploaded bytecode matches golden reference
4. Documents verification results for compliance records
5. Exports device state and verification report
6. Validates consistency across production batch
```

## Performance and User Experience Requirements

### Response Time Targets
- **Device Info Query**: <2 seconds for complete device information
- **Flash Read (256 bytes)**: <500ms including UI update
- **Flash Read (2KB page)**: <3 seconds with progress indication
- **Verification**: <5 seconds for complete hash/CRC/readback verification
- **UI Updates**: <100ms for all local UI state changes

### Visual Feedback Requirements
- **Progress Indicators**: All operations >1 second show progress bars
- **Status Indicators**: Clear ✅/❌/⚠️ icons for verification states
- **Error Handling**: User-friendly error messages with recovery suggestions
- **Loading States**: Spinners/progress for all async operations
- **Data Freshness**: Timestamps for cached data and last operations

### Accessibility and Usability
- **Keyboard Navigation**: Full tab/arrow key navigation support
- **Screen Reader Support**: Proper ARIA labels and descriptions
- **High Contrast**: Compatible with system high contrast modes
- **Responsive Layout**: Adapts to different pane sizes and orientations
- **Context Menus**: Right-click menus for common operations

## Testing and Validation Requirements

### Functional Testing
- [ ] Device information displays correctly for all supported STM32G4 variants
- [ ] Memory layout visualization matches actual device configuration  
- [ ] Flash reading supports all valid address ranges with proper bounds checking
- [ ] Verification correctly identifies mismatches at byte level
- [ ] Protocol testing logs all commands with accurate timing
- [ ] Export functionality generates valid JSON/binary files

### Integration Testing
- [ ] Seamless integration with Simple tab upload workflow
- [ ] Proper session management across device connections
- [ ] Diagnostic capture integration maintains independence
- [ ] Performance requirements met under various device conditions
- [ ] Error recovery maintains UI consistency

### User Experience Testing
- [ ] Systems integrator workflow validation with real deployment scenarios
- [ ] Production QA workflow validation with batch testing
- [ ] UI responsiveness under slow serial connections
- [ ] Error message clarity and actionability
- [ ] Data export format usability for external analysis tools

---

**Implementation Authority**: Enhanced bootloader protocol specification + Canopy UI architecture  
**Status**: Ready for Canopy Claude agent implementation of CANOPY-1.4.4 Device Information/Browser Pane