#include "gui/MainWindow.h"
#include "ui_MainWindow.h"
#include "protocol/ProtocolClient.h"
#include "hardware/DeviceDiscovery.h"
#include "gui/BytecodeAnalysisPane.h"
#include "gui/ProtocolInspectorPane.h"
#include "gui/DeviceInformationPane.h"
#include "diagnostics/FrameCapture.h"

#include <QApplication>
#include <QFileDialog>
#include <QMessageBox>
#include <QStandardPaths>
#include <QDir>
#include <QLoggingCategory>
#include <QTime>
#include <QTimer>
#include <QFileInfo>

Q_LOGGING_CATEGORY(canopyGui, "canopy.gui")

namespace canopy {

MainWindow::MainWindow(QWidget* parent)
    : QMainWindow(parent)
    , ui_(new Ui::MainWindow)
    , protocol_client_(std::make_unique<ProtocolClient>(this))
    , device_discovery_(std::make_unique<DeviceDiscovery>(this))
    , worker_thread_(nullptr)
    , bytecode_pane_(nullptr)
    , protocol_pane_(nullptr)
    , device_pane_(nullptr)
    , selected_file_path_()
    , upload_in_progress_(false)
{
    ui_->setupUi(this);
    setupUI();
    setupAdvancedTab();
    updateUIState();
    
    // Delay initial device discovery to ensure everything is properly initialized
    QTimer::singleShot(100, this, [this]() {
        startDeviceDiscovery();
    });
    
    // Connect protocol client signals
    connect(protocol_client_.get(), &ProtocolClient::uploadProgress,
            this, &MainWindow::onUploadProgress);
    connect(protocol_client_.get(), &ProtocolClient::uploadComplete,
            this, [this](const UploadResult& result) {
                onUploadComplete(result.success, result.message);
            });
    
    // Connect device discovery signals
    connect(device_discovery_.get(), &DeviceDiscovery::deviceDiscovered,
            this, &MainWindow::onDeviceDiscovered);
    connect(device_discovery_.get(), &DeviceDiscovery::deviceRemoved,
            this, [this](const DeviceInfo& device) {
                // Remove device from combo box
                for (int i = 0; i < ui_->deviceComboBox->count(); ++i) {
                    if (ui_->deviceComboBox->itemData(i).toString() == device.device_path) {
                        ui_->deviceComboBox->removeItem(i);
                        break;
                    }
                }
                updateUIState();
            });
    
    qCInfo(canopyGui) << "Canopy main window initialized with UI form";
}

MainWindow::~MainWindow() {
    delete ui_;
}

void MainWindow::setupUI() {
    // Connect button signals
    connect(ui_->selectFileButton, &QPushButton::clicked, this, &MainWindow::onSelectFileClicked);
    connect(ui_->refreshDevicesButton, &QPushButton::clicked, this, &MainWindow::onRefreshDevicesClicked);
    connect(ui_->uploadButton, &QPushButton::clicked, this, &MainWindow::onUploadClicked);
    connect(ui_->cancelButton, &QPushButton::clicked, this, &MainWindow::onCancelUploadClicked);
    connect(ui_->deviceComboBox, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &MainWindow::onDeviceSelectionChanged);
    
    // Connect menu actions
    connect(ui_->actionSelectFile, &QAction::triggered, this, &MainWindow::onSelectFileClicked);
    connect(ui_->actionAbout, &QAction::triggered, [this]() {
        QMessageBox::about(this, "About Canopy",
            "Canopy v1.0.0\n\n"
            "CockpitVM Bytecode Uploader GUI\n"
            "Built with Qt6 and modern C++ patterns\n\n"
            "© 2025 CockpitVM Project");
    });
    
    // Set initial states
    ui_->deviceComboBox->setEnabled(false);
    ui_->cancelButton->setVisible(false);
    ui_->progressBar->setVisible(false);
    
    // Initialize status
    ui_->statusbar->showMessage("Ready");
    ui_->statusTextEdit->append(QString("[%1] Application started").arg(QTime::currentTime().toString()));
    
    qCInfo(canopyGui) << "UI setup completed with professional styling";
}

void MainWindow::updateUIState() {
    bool has_file = !selected_file_path_.isEmpty();
    bool has_device = ui_->deviceComboBox->count() > 1; // More than "Scanning..." item
    bool can_upload = has_file && has_device && !upload_in_progress_;
    
    ui_->uploadButton->setEnabled(can_upload);
    ui_->deviceComboBox->setEnabled(has_device);
    
    if (has_file) {
        QFileInfo file_info(selected_file_path_);
        ui_->selectedFileLabel->setText(file_info.fileName());
        ui_->selectedFileLabel->setStyleSheet("QLabel { color: #4CAF50; font-style: normal; font-weight: bold; }");
    } else {
        ui_->selectedFileLabel->setText("No file selected");
        ui_->selectedFileLabel->setStyleSheet("QLabel { color: #888; font-style: italic; }");
    }
    
    ui_->progressBar->setVisible(upload_in_progress_);
    ui_->cancelButton->setVisible(upload_in_progress_);
    
    qCDebug(canopyGui) << "UI state updated - File:" << has_file << "Device:" << has_device << "Upload:" << can_upload;
}

void MainWindow::startDeviceDiscovery() {
    ui_->deviceComboBox->clear();
    ui_->deviceComboBox->addItem("Scanning for devices...");
    ui_->statusTextEdit->append(QString("[%1] Starting device discovery...").arg(QTime::currentTime().toString()));
    
    device_discovery_->startDiscovery();
    
    // Give discovery a moment to complete, then finalize the UI
    QTimer::singleShot(500, this, [this]() {
        finalizeDeviceDiscovery();
    });
}

void MainWindow::onSelectFileClicked() {
    QString initial_dir = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
    if (!selected_file_path_.isEmpty()) {
        initial_dir = QDir(selected_file_path_).absolutePath();
    }
    
    QString file_path = QFileDialog::getOpenFileName(
        this,
        "Select Bytecode File",
        initial_dir,
        "All Files (*);;Binary Files (*.bin *.hex *.elf)"
    );
    
    if (!file_path.isEmpty()) {
        selected_file_path_ = file_path;
        ui_->statusTextEdit->append(QString("[%1] Selected file: %2").arg(QTime::currentTime().toString(), QFileInfo(file_path).fileName()));
        updateUIState();
        
        // Populate Advanced tab - Bytecode Analysis pane
        populateBytecodeAnalysis(file_path);
    }
}

void MainWindow::onRefreshDevicesClicked() {
    ui_->statusTextEdit->append(QString("[%1] Refreshing devices...").arg(QTime::currentTime().toString()));
    startDeviceDiscovery();
}

void MainWindow::onUploadClicked() {
    if (selected_file_path_.isEmpty()) {
        QMessageBox::warning(this, "No File Selected", "Please select a bytecode file first.");
        return;
    }
    
    if (ui_->deviceComboBox->count() <= 1) {
        QMessageBox::warning(this, "No Device Selected", "Please select a target device first.");
        return;
    }
    
    QString selected_device = ui_->deviceComboBox->currentData().toString();
    if (selected_device.isEmpty()) {
        selected_device = ui_->deviceComboBox->currentText();
    }
    
    ui_->statusTextEdit->append(QString("[%1] Starting upload to device: %2").arg(QTime::currentTime().toString(), selected_device));
    ui_->statusbar->showMessage("Uploading...");
    
    // Start diagnostic capture BEFORE handshake for comprehensive protocol observability
    protocol_client_->startDiagnosticCapture();
    ui_->statusTextEdit->append(QString("[%1] Started diagnostic capture for protocol analysis").arg(QTime::currentTime().toString()));
    
    // Test handshake first
    auto handshake_result = protocol_client_->handshake(selected_device);
    if (!handshake_result.has_value()) {
        QMessageBox::critical(this, "Connection Failed", 
            QString("Failed to connect to device %1:\n%2\n\nSuggestion: %3")
                .arg(selected_device)
                .arg(handshake_result.error().message)
                .arg(handshake_result.error().recovery_suggestion));
        ui_->statusbar->showMessage("Connection failed");
        return;
    }
    
    ui_->statusTextEdit->append(QString("[%1] ✅ Handshake successful: %2").arg(QTime::currentTime().toString(), handshake_result.value().version));
    
    // Read bytecode file
    QFile file(selected_file_path_);
    if (!file.open(QIODevice::ReadOnly)) {
        QMessageBox::critical(this, "File Error", QString("Could not read file: %1").arg(file.errorString()));
        ui_->statusbar->showMessage("File error");
        return;
    }
    
    QByteArray file_data = file.readAll();
    std::vector<uint8_t> bytecode_data(file_data.begin(), file_data.end());
    
    ui_->statusTextEdit->append(QString("[%1] File loaded: %2 bytes").arg(QTime::currentTime().toString()).arg(bytecode_data.size()));
    
    upload_in_progress_ = true;
    updateUIState();
    updateAdvancedTabAccess(true); // Lock Advanced tab during upload
    
    // Perform upload after small delay to ensure UI updates
    QTimer::singleShot(100, this, [this, selected_device, bytecode_data]() {
        performUpload(selected_device, bytecode_data);
    });
}

void MainWindow::onCancelUploadClicked() {
    ui_->statusTextEdit->append(QString("[%1] Upload cancelled by user").arg(QTime::currentTime().toString()));
    upload_in_progress_ = false;
    updateUIState();
    updateAdvancedTabAccess(false); // Unlock Advanced tab
    ui_->statusbar->showMessage("Upload cancelled");
}

void MainWindow::performUpload(const QString& device_path, const std::vector<uint8_t>& bytecode_data) {
    auto start_time = QTime::currentTime();
    
    // Note: Diagnostic capture was already started before handshake
    
    // Upload the bytecode
    auto upload_result = protocol_client_->uploadBytecode(device_path, bytecode_data);
    
    auto end_time = QTime::currentTime();
    auto duration = start_time.msecsTo(end_time);
    
    upload_in_progress_ = false;
    updateAdvancedTabAccess(false); // Unlock Advanced tab after upload
    
    // Finalize diagnostic capture for post-mortem analysis
    auto diagnostic_session = protocol_client_->finalizeDiagnosticCapture();
    
    if (upload_result.has_value()) {
        ui_->statusTextEdit->append(QString("[%1] ✅ Upload completed successfully in %2ms").arg(QTime::currentTime().toString()).arg(duration));
        ui_->statusbar->showMessage("Upload completed successfully");
        ui_->progressBar->setValue(100);
        
        // Use real captured diagnostic data instead of mock frames
        if (diagnostic_session) {
            populateProtocolInspectorDiagnostic(std::move(diagnostic_session));
            ui_->statusTextEdit->append(QString("[%1] Finalized diagnostic session with comprehensive protocol capture").arg(QTime::currentTime().toString()));
        } else {
            // Fallback to mock frames if diagnostic capture failed
            std::vector<RawFrame> mock_frames = createMockProtocolFrames(device_path, bytecode_data.size());
            populateProtocolInspector(mock_frames);
            ui_->statusTextEdit->append(QString("[%1] Warning: Using mock data due to diagnostic capture failure").arg(QTime::currentTime().toString()));
        }
        
        QMessageBox::information(this, "Upload Complete", 
            QString("Bytecode uploaded successfully to %1\n\nTime taken: %2ms\nBytes transferred: %3")
                .arg(device_path)
                .arg(duration)
                .arg(bytecode_data.size()));
    } else {
        ui_->statusTextEdit->append(QString("[%1] ❌ Upload failed: %2").arg(QTime::currentTime().toString(), upload_result.error().message));
        ui_->statusbar->showMessage("Upload failed");
        
        // Still populate diagnostic data even on failure for troubleshooting
        if (diagnostic_session) {
            populateProtocolInspectorDiagnostic(std::move(diagnostic_session));
            ui_->statusTextEdit->append(QString("[%1] Diagnostic session available for failure analysis").arg(QTime::currentTime().toString()));
        }
        
        QMessageBox::critical(this, "Upload Failed", 
            QString("Upload failed:\n%1\n\nSuggestion: %2\n\nCheck Advanced tab → Protocol Inspector for detailed diagnostic data")
                .arg(upload_result.error().message)
                .arg(upload_result.error().recovery_suggestion));
    }
    
    updateUIState();
}

void MainWindow::onUploadProgress(int percentage, const QString& stage) {
    ui_->progressBar->setValue(percentage);
    ui_->statusbar->showMessage(QString("Uploading... %1% (%2)").arg(percentage).arg(stage));
    ui_->statusTextEdit->append(QString("[%1] Progress: %2% - %3").arg(QTime::currentTime().toString()).arg(percentage).arg(stage));
}

void MainWindow::onUploadComplete(bool success, const QString& message) {
    upload_in_progress_ = false;
    
    if (success) {
        ui_->statusbar->showMessage("Upload completed successfully");
        ui_->statusTextEdit->append(QString("[%1] ✅ %2").arg(QTime::currentTime().toString(), message));
    } else {
        ui_->statusbar->showMessage("Upload failed");
        ui_->statusTextEdit->append(QString("[%1] ❌ %2").arg(QTime::currentTime().toString(), message));
    }
    
    updateUIState();
}

void MainWindow::finalizeDeviceDiscovery() {
    // Check if any devices were found
    if (ui_->deviceComboBox->count() == 1 && ui_->deviceComboBox->itemText(0).contains("Scanning")) {
        // No devices found, update the message
        ui_->deviceComboBox->clear();
        ui_->deviceComboBox->addItem("No devices found");
        ui_->statusTextEdit->append(QString("[%1] Device discovery completed - no devices found").arg(QTime::currentTime().toString()));
    } else {
        // Devices were found, just update the status
        int device_count = ui_->deviceComboBox->count();
        if (ui_->deviceComboBox->itemText(0).contains("Scanning")) {
            device_count--; // Don't count the "Scanning..." item
        }
        ui_->statusTextEdit->append(QString("[%1] Device discovery completed - %2 device(s) found").arg(QTime::currentTime().toString()).arg(device_count));
    }
    updateUIState();
}

void MainWindow::onDeviceDiscovered(const DeviceInfo& device) {
    // Remove "Scanning..." item if it's the first device
    if (ui_->deviceComboBox->count() == 1 && ui_->deviceComboBox->itemText(0).contains("Scanning")) {
        ui_->deviceComboBox->clear();
    }
    
    // Add device to combo box without logging individual devices
    QString display_text = QString("%1 (%2)").arg(device.description, device.device_path);
    ui_->deviceComboBox->addItem(display_text, device.device_path);
}

void MainWindow::setupAdvancedTab() {
    // Initialize the Advanced tab panes
    bytecode_pane_ = new BytecodeAnalysisPane();
    protocol_pane_ = new ProtocolInspectorPane();  
    device_pane_ = new DeviceInformationPane();
    
    // Find the Advanced tab widgets created by the .ui file and set them as parents
    QWidget* advancedTab = ui_->tabWidget->widget(1); // Advanced tab is second tab
    
    if (advancedTab) {
        // Set parents so the panes can find their UI elements
        bytecode_pane_->setParent(advancedTab);
        protocol_pane_->setParent(advancedTab);
        device_pane_->setParent(advancedTab);
        
        // Set UI elements for bytecode pane
        bytecode_pane_->setUIElements(ui_->bytecodeTreeWidget, ui_->bytecodeMetadataLabel, ui_->bytecodeInstructionsLabel);
        
        // Set UI elements for protocol inspector pane
        protocol_pane_->setUIElements(ui_->protocolTreeWidget, ui_->protocolDetailsTextEdit, ui_->protocolSessionLabel);
        
        // Connect device info pane signals
        connect(device_pane_, &DeviceInformationPane::queryRequested,
                this, &MainWindow::onDeviceInfoQueryRequested);
    }
    
    qCInfo(canopyGui) << "Advanced tab panes initialized";
}

void MainWindow::updateAdvancedTabAccess(bool upload_in_progress) {
    // Enable/disable Advanced tab based on upload status
    ui_->tabWidget->setTabEnabled(1, !upload_in_progress);
    
    if (upload_in_progress) {
        // Switch to Simple tab if currently on Advanced tab
        if (ui_->tabWidget->currentIndex() == 1) {
            ui_->tabWidget->setCurrentIndex(0);
        }
    }
}

void MainWindow::populateBytecodeAnalysis(const QString& filepath) {
    if (bytecode_pane_) {
        bytecode_pane_->analyzeBytecodeFile(filepath);
        qCInfo(canopyGui) << "Populated bytecode analysis for file:" << filepath;
    }
}

void MainWindow::populateProtocolInspector(const std::vector<RawFrame>& frames) {
    if (protocol_pane_) {
        protocol_pane_->displayProtocolSession(frames);
        qCInfo(canopyGui) << "Populated protocol inspector with" << frames.size() << "frames";
    }
}

void MainWindow::populateProtocolInspectorDiagnostic(std::unique_ptr<diagnostics::ObservabilitySession> session) {
    qCInfo(canopyGui) << "=== populateProtocolInspectorDiagnostic called ===";
    qCInfo(canopyGui) << "protocol_pane_ valid:" << (protocol_pane_ != nullptr);
    qCInfo(canopyGui) << "session valid:" << (session != nullptr);
    
    if (protocol_pane_ && session) {
        qCInfo(canopyGui) << "Session contains" << session->getTotalEventCount() << "total events";
        qCInfo(canopyGui) << "Calling displayDiagnosticSession...";
        protocol_pane_->displayDiagnosticSession(*session);
        qCInfo(canopyGui) << "Populated protocol inspector with real diagnostic session -" 
                         << session->getTotalEventCount() << "total events";
    } else {
        qCWarning(canopyGui) << "Cannot populate protocol inspector - missing protocol_pane_ or session";
    }
}

void MainWindow::populateDeviceInformation(const QString& port) {
    if (device_pane_) {
        device_pane_->updatePortLabel(port);
        device_pane_->setQueryButtonEnabled(!port.isEmpty());
        device_pane_->clearDeviceInfo(); // Clear previous data
        qCInfo(canopyGui) << "Updated device information pane for port:" << port;
    }
}

void MainWindow::onDeviceSelectionChanged() {
    QString selectedDevice = ui_->deviceComboBox->currentData().toString();
    if (selectedDevice.isEmpty()) {
        selectedDevice = ui_->deviceComboBox->currentText();
    }
    
    // Don't update for placeholder entries
    if (selectedDevice.contains("Scanning") || selectedDevice.contains("No devices found")) {
        return;
    }
    
    // Populate Advanced tab - Device Information pane
    populateDeviceInformation(selectedDevice);
}

void MainWindow::onDeviceInfoQueryRequested(const QString& port) {
    ui_->statusTextEdit->append(QString("[%1] Querying device information for port: %2").arg(QTime::currentTime().toString(), port));
    
    // Perform basic device query (placeholder implementation)
    // In future this will use the Oracle protocol to get extended device info
    AdvancedDeviceInfo info;
    info.port_name = port;
    info.device_type = "CockpitVM Device";
    info.firmware_version = "Unknown";
    info.hardware_version = "Unknown"; 
    info.serial_number = "Unknown";
    info.manufacturer = "CockpitVM Project";
    info.baud_rate = 115200;
    info.capabilities = "Bytecode Upload";
    
    // Add some extended properties as examples
    info.extended_properties["Connection Status"] = "Connected";
    info.extended_properties["Protocol Version"] = "1.0";
    info.extended_properties["Last Query Time"] = QTime::currentTime().toString();
    
    if (device_pane_) {
        device_pane_->displayDeviceInfo(info);
    }
    
    ui_->statusTextEdit->append(QString("[%1] Device information query completed").arg(QTime::currentTime().toString()));
}

std::vector<RawFrame> MainWindow::createMockProtocolFrames(const QString& /* device_path */, size_t data_size) {
    std::vector<RawFrame> frames;
    QString base_time = QTime::currentTime().toString("hh:mm:ss");
    uint8_t seq = 1;
    
    // CockpitVM Protocol Session: [CMD][LEN][SEQ][FLAGS]
    
    // 1. Handshake Request: HOST -> DEVICE
    RawFrame handshake_req;
    handshake_req.data = {0x01, 0x08, seq++, 0x00, 'C','o','c','k','p','i','t','V'}; // CMD=HANDSHAKE, LEN=8, SEQ=1, FLAGS=0
    handshake_req.timestamp = QString("%1.001").arg(base_time);
    handshake_req.direction = "TX";
    frames.push_back(handshake_req);
    
    // 2. Handshake ACK: DEVICE -> HOST  
    RawFrame handshake_ack;
    handshake_ack.data = {0x01, 0x04, seq++, 0x80, 0x04, 0x06, 0x03, 0x00}; // CMD=HANDSHAKE, LEN=4, SEQ=2, FLAGS=ACK
    handshake_ack.timestamp = QString("%1.095").arg(base_time);
    handshake_ack.direction = "RX";
    frames.push_back(handshake_ack);
    
    // 3. Prepare Upload: HOST -> DEVICE
    RawFrame prepare_req;
    uint32_t size = static_cast<uint32_t>(data_size);
    prepare_req.data = {0x02, 0x04, seq++, 0x00, 
                       static_cast<uint8_t>(size & 0xFF), 
                       static_cast<uint8_t>((size >> 8) & 0xFF),
                       static_cast<uint8_t>((size >> 16) & 0xFF), 
                       static_cast<uint8_t>((size >> 24) & 0xFF)};
    prepare_req.timestamp = QString("%1.120").arg(base_time);
    prepare_req.direction = "TX";
    frames.push_back(prepare_req);
    
    // 4. Prepare ACK: DEVICE -> HOST
    RawFrame prepare_ack;
    prepare_ack.data = {0x02, 0x02, seq++, 0x80, 0x01, 0x00}; // Ready, buffer size OK
    prepare_ack.timestamp = QString("%1.145").arg(base_time);
    prepare_ack.direction = "RX";
    frames.push_back(prepare_ack);
    
    // 5. Data Transfer Frames
    int num_blocks = qMin(5, (int)(data_size / 64) + 1);
    for (int i = 0; i < num_blocks; ++i) {
        // Transfer Data: HOST -> DEVICE
        RawFrame transfer;
        transfer.data = {0x03, 0x42, seq++, 0x00}; // CMD=TRANSFER, LEN=66 (64 data + 2 block_id), SEQ=n, FLAGS=0
        transfer.data.push_back(i & 0xFF);         // Block ID low
        transfer.data.push_back((i >> 8) & 0xFF);  // Block ID high
        // Add 64 bytes of mock data
        for (int j = 0; j < 64; ++j) {
            transfer.data.push_back(static_cast<uint8_t>((i * 64 + j) % 256));
        }
        transfer.timestamp = QString("%1.%2").arg(base_time).arg(200 + i * 50, 3, 10, QChar('0'));
        transfer.direction = "TX";
        frames.push_back(transfer);
        
        // Transfer ACK: DEVICE -> HOST
        RawFrame transfer_ack;
        transfer_ack.data = {0x03, 0x02, seq++, 0x80, 0x01, static_cast<uint8_t>(i)}; // ACK with block number
        transfer_ack.timestamp = QString("%1.%2").arg(base_time).arg(220 + i * 50, 3, 10, QChar('0'));
        transfer_ack.direction = "RX";
        frames.push_back(transfer_ack);
    }
    
    // 6. Verify Request: HOST -> DEVICE
    RawFrame verify_req;
    uint32_t checksum = 0x12345678; // Mock checksum
    verify_req.data = {0x04, 0x04, seq++, 0x00,
                       static_cast<uint8_t>(checksum & 0xFF),
                       static_cast<uint8_t>((checksum >> 8) & 0xFF),
                       static_cast<uint8_t>((checksum >> 16) & 0xFF),
                       static_cast<uint8_t>((checksum >> 24) & 0xFF)};
    verify_req.timestamp = QString("%1.%2").arg(base_time).arg(700, 3, 10, QChar('0'));
    verify_req.direction = "TX";
    frames.push_back(verify_req);
    
    // 7. Verify Success: DEVICE -> HOST
    RawFrame verify_ack;
    verify_ack.data = {0x04, 0x01, seq++, 0x90, 0x00}; // SUCCESS + FINAL flags
    verify_ack.timestamp = QString("%1.850").arg(base_time);
    verify_ack.direction = "RX";
    frames.push_back(verify_ack);
    
    return frames;
}

} // namespace canopy