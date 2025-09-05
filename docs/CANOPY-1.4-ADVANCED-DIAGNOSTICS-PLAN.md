# CANOPY-1.4: Advanced Diagnostics Panel - Complete Implementation Plan

## Architecture Strategy

### Progressive Population Pattern
- **Bytecode file selection** → populates Bytecode Analysis pane only
- **Device selection** → populates Device Information pane only  
- **Upload completion** → populates Protocol Inspector pane only
- Each action replaces previous data in that specific pane (clean slate)

### Tab Access Control
- Advanced tab **locked during uploads** (Simple tab upload in progress)
- Post-mortem analysis only - no live updates during protocol operations
- Tab becomes accessible again when upload completes/fails

### Empty State Design (Hybrid Approach)
- **Structural elements**: Always visible but disabled when no data
- **Placeholder text**: "Select bytecode file to view analysis..." etc.
- **Visual consistency**: Maintains layout structure across all states

## Implementation Chunks

### **CANOPY-1.4.1: Advanced Tab UI Framework** (2 hours)
Create the foundational UI structure with three sub-panes:

```cpp
class AdvancedTabWidget : public QWidget {
private:
    QSplitter* main_splitter_;
    BytecodeAnalysisPane* bytecode_pane_;
    ProtocolInspectorPane* protocol_pane_;
    DeviceInformationPane* device_pane_;
    
public:
    void lockDuringUpload(bool locked);
    void clearPane(PaneType pane);
};
```

**UI Layout**: Horizontal splitter with three equal sections, professional styling consistent with Simple tab

### **CANOPY-1.4.2: Bytecode Analysis Pane** (3 hours)
Bytecode file introspection and metadata display:

```cpp
class BytecodeAnalysisPane : public QWidget {
private:
    QTreeWidget* file_structure_;
    QTextEdit* hex_viewer_;
    QLabel* metadata_display_;
    
public:
    void analyzeBytecodeFile(const QString& filepath);
    void clearAnalysis();
};
```

**Features**: File structure tree, hex viewer, size/checksum metadata, format validation

### **CANOPY-1.4.3: Protocol Inspector Pane** (4 hours) 
Post-mortem protocol frame analysis using Oracle frame parser:

```cpp
class ProtocolInspectorPane : public QWidget {
private:
    QTreeWidget* frame_tree_;
    QTextEdit* frame_details_;
    std::vector<ParsedFrame> captured_frames_;
    
public:
    void displayProtocolSession(const std::vector<RawFrame>& frames);
    void clearSession();
};
```

**Oracle Integration**: Runtime-configurable diagnostic capture using policy-based design for DRY frame parsing

### **CANOPY-1.4.4: Device Information Pane** (2 hours)
Hardware and firmware details from device handshake:

```cpp
class DeviceInformationPane : public QWidget {
private:
    QFormLayout* info_layout_;
    QPushButton* query_button_;
    
public:
    void queryDeviceInfo(const QString& port);
    void displayDeviceInfo(const DeviceInfo& info);
};
```

**Features**: Serial port details, firmware version, hardware capabilities, extended device queries

### **CANOPY-1.4.5: Background Processing & Data Flow** (1 hour)
Non-blocking analysis with proper Qt threading:

```cpp
class DiagnosticDataManager : public QObject {
Q_OBJECT
private:
    QtConcurrent::run() // For file analysis
    QThread worker_thread_; // For device queries
    
signals:
    void bytecodeAnalysisComplete(BytecodeAnalysis result);
    void deviceQueryComplete(DeviceInfo info);
};
```

**Threading**: QtConcurrent for CPU-bound analysis, QThread for I/O operations

## Technical Implementation Details

### DRY Oracle Frame Parser Integration
Uses policy-based design with runtime configuration:
```cpp
template<typename CapturePolicy>
class FrameProcessor {
    CapturePolicy capture_policy_;
    
    void processFrame(const RawFrame& frame) {
        auto parsed = oracle_parser_.parse(frame);
        capture_policy_.capture(parsed); // No-op in production, stores for diagnostics
    }
};
```

### Data Flow Architecture
1. **MainWindow** coordinates between Simple tab actions and Advanced tab updates
2. **DiagnosticDataManager** handles background processing
3. **Individual panes** manage their own data display and empty states
4. **Clean separation** between upload operations and diagnostic display

## User Feedback Integration

### Key Requirements from Ambiguity Reduction
- **Progressive Population**: Each user action updates only its corresponding pane
- **Clean Slate Replacement**: New actions replace previous data in that pane
- **Post-Mortem Only**: No live updates during uploads, final results only
- **Tab Locking**: Advanced tab inaccessible during Simple tab upload operations
- **Always Available**: Advanced tab populates based on whatever info is available

### Technical Paradigms for DRY Oracle Integration
- **Policy-Based Design**: Runtime-configurable diagnostic capture
- **Template Specialization**: Compile-time optimization for production vs diagnostic builds
- **RAII Resource Management**: Automatic cleanup of diagnostic resources
- **std::variant Integration**: Type-safe frame data representation

## Validation Criteria
- Advanced tab locks/unlocks properly during uploads
- Each pane populates independently based on user actions
- Empty states provide clear guidance to users
- No performance impact on upload operations
- Oracle frame parser integration maintains DRY principles
- Professional appearance consistent with Simple tab styling

**Total Implementation Time**: 12 hours across 5 chunks
**Ambiguity Level**: <1% (all technical boundaries clearly defined)