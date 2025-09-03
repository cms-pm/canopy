#include "gui/MainWindow.h"
#include "protocol/ProtocolClient.h"
#include "hardware/DeviceDiscovery.h"

#include <QApplication>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGridLayout>
#include <QGroupBox>
#include <QFileDialog>
#include <QMessageBox>
#include <QStatusBar>
#include <QMenuBar>
#include <QAction>
#include <QStandardPaths>
#include <QDir>
#include <QLoggingCategory>
#include <QTime>
#include <QFileInfo>
#include <QFontDatabase>

Q_LOGGING_CATEGORY(canopyGui, "canopy.gui")

namespace canopy {

MainWindow::MainWindow(QWidget* parent)
    : QMainWindow(parent)
    , tab_widget_(nullptr)
    , select_file_button_(nullptr)
    , selected_file_label_(nullptr)
    , device_combo_(nullptr)
    , refresh_devices_button_(nullptr)
    , upload_button_(nullptr)
    , cancel_button_(nullptr)
    , progress_bar_(nullptr)
    , status_label_(nullptr)
    , bytecode_info_text_(nullptr)
    , protocol_log_text_(nullptr)
    , protocol_client_(std::make_unique<ProtocolClient>(this))
    , worker_thread_(nullptr)
    , selected_file_path_()
    , upload_in_progress_(false)
{
    setupUI();
    updateUIState();
    startDeviceDiscovery();
    
    // Connect protocol client signals
    connect(protocol_client_.get(), &ProtocolClient::uploadProgress,
            this, &MainWindow::onUploadProgress);
    connect(protocol_client_.get(), &ProtocolClient::uploadComplete,
            this, [this](const UploadResult& result) {
                onUploadComplete(result.success, result.message);
            });
    
    qCInfo(canopyGui) << "Canopy main window initialized";
}

MainWindow::~MainWindow() = default;

void MainWindow::setupUI() {
    setWindowTitle("Canopy - CockpitVM Bytecode Uploader");
    setMinimumSize(800, 600);
    
    // Create central widget with tab layout
    auto* central_widget = new QWidget(this);
    setCentralWidget(central_widget);
    
    auto* main_layout = new QVBoxLayout(central_widget);
    
    // Create tab widget for progressive disclosure
    tab_widget_ = new QTabWidget(this);
    main_layout->addWidget(tab_widget_);
    
    setupSimpleTab();
    setupAdvancedTab();
    
    // Status bar
    statusBar()->showMessage("Ready");
    
    // Menu bar
    auto* file_menu = menuBar()->addMenu("&File");
    auto* select_file_action = file_menu->addAction("&Select Bytecode File...");
    connect(select_file_action, &QAction::triggered, this, &MainWindow::onSelectFileClicked);
    
    auto* help_menu = menuBar()->addMenu("&Help");
    auto* about_action = help_menu->addAction("&About");
    connect(about_action, &QAction::triggered, [this]() {
        QMessageBox::about(this, "About Canopy",
            "Canopy v1.0.0\n\n"
            "CockpitVM Bytecode Uploader GUI\n"
            "Built with Qt6 and modern C++ patterns\n\n"
            "© 2025 CockpitVM Project");
    });
}

void MainWindow::setupSimpleTab() {
    auto* simple_widget = new QWidget();
    tab_widget_->addTab(simple_widget, "&Simple");
    
    auto* layout = new QVBoxLayout(simple_widget);
    
    // File selection group
    auto* file_group = new QGroupBox("Bytecode File", this);
    auto* file_layout = new QHBoxLayout(file_group);
    
    select_file_button_ = new QPushButton("Select File...", this);
    selected_file_label_ = new QLabel("No file selected", this);
    selected_file_label_->setStyleSheet("QLabel { color: gray; font-style: italic; }");
    
    file_layout->addWidget(select_file_button_);
    file_layout->addWidget(selected_file_label_, 1);
    
    connect(select_file_button_, &QPushButton::clicked, this, &MainWindow::onSelectFileClicked);
    
    // Device selection group
    auto* device_group = new QGroupBox("Target Device", this);
    auto* device_layout = new QHBoxLayout(device_group);
    
    device_combo_ = new QComboBox(this);
    device_combo_->addItem("Scanning for devices...");
    device_combo_->setEnabled(false);
    
    refresh_devices_button_ = new QPushButton("Refresh", this);
    
    device_layout->addWidget(device_combo_, 1);
    device_layout->addWidget(refresh_devices_button_);
    
    connect(refresh_devices_button_, &QPushButton::clicked, this, &MainWindow::onRefreshDevicesClicked);
    
    // Upload controls group
    auto* upload_group = new QGroupBox("Upload", this);
    auto* upload_layout = new QVBoxLayout(upload_group);
    
    auto* button_layout = new QHBoxLayout();
    upload_button_ = new QPushButton("Upload Bytecode", this);
    upload_button_->setEnabled(false);
    upload_button_->setStyleSheet("QPushButton { font-weight: bold; padding: 10px; }");
    
    cancel_button_ = new QPushButton("Cancel", this);
    cancel_button_->setVisible(false);
    
    button_layout->addWidget(upload_button_);
    button_layout->addWidget(cancel_button_);
    button_layout->addStretch();
    
    progress_bar_ = new QProgressBar(this);
    progress_bar_->setVisible(false);
    
    status_label_ = new QLabel("Ready to upload", this);
    
    upload_layout->addLayout(button_layout);
    upload_layout->addWidget(progress_bar_);
    upload_layout->addWidget(status_label_);
    
    connect(upload_button_, &QPushButton::clicked, this, &MainWindow::onUploadClicked);
    connect(cancel_button_, &QPushButton::clicked, this, &MainWindow::onCancelUploadClicked);
    
    // Add groups to main layout
    layout->addWidget(file_group);
    layout->addWidget(device_group);
    layout->addWidget(upload_group);
    layout->addStretch();
}

void MainWindow::setupAdvancedTab() {
    auto* advanced_widget = new QWidget();
    tab_widget_->addTab(advanced_widget, "&Advanced");
    
    auto* layout = new QVBoxLayout(advanced_widget);
    
    // Bytecode information
    auto* info_group = new QGroupBox("Bytecode Information", this);
    auto* info_layout = new QVBoxLayout(info_group);
    
    bytecode_info_text_ = new QTextEdit(this);
    bytecode_info_text_->setMaximumHeight(150);
    bytecode_info_text_->setReadOnly(true);
    bytecode_info_text_->setPlainText("No bytecode file loaded");
    
    info_layout->addWidget(bytecode_info_text_);
    
    // Protocol log
    auto* log_group = new QGroupBox("Protocol Log", this);
    auto* log_layout = new QVBoxLayout(log_group);
    
    protocol_log_text_ = new QTextEdit(this);
    protocol_log_text_->setReadOnly(true);
    protocol_log_text_->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    protocol_log_text_->setPlainText("Protocol operations will be logged here...");
    
    log_layout->addWidget(protocol_log_text_);
    
    layout->addWidget(info_group);
    layout->addWidget(log_group);
}

void MainWindow::updateUIState() {
    bool has_file = !selected_file_path_.isEmpty();
    bool has_device = device_combo_->count() > 0 && device_combo_->currentText() != "Scanning for devices...";
    bool can_upload = has_file && has_device && !upload_in_progress_;
    
    upload_button_->setEnabled(can_upload);
    select_file_button_->setEnabled(!upload_in_progress_);
    refresh_devices_button_->setEnabled(!upload_in_progress_);
    device_combo_->setEnabled(!upload_in_progress_);
    
    cancel_button_->setVisible(upload_in_progress_);
    progress_bar_->setVisible(upload_in_progress_);
    
    if (has_file) {
        QFileInfo file_info(selected_file_path_);
        selected_file_label_->setText(file_info.fileName());
        selected_file_label_->setStyleSheet("QLabel { color: black; font-style: normal; }");
        selected_file_label_->setToolTip(selected_file_path_);
    }
}

void MainWindow::startDeviceDiscovery() {
    // Placeholder for device discovery - will be implemented in DeviceDiscovery class
    device_combo_->clear();
    device_combo_->addItem("No CockpitVM devices found");
    device_combo_->setEnabled(false);
    
    qCInfo(canopyGui) << "Device discovery started";
}

void MainWindow::onSelectFileClicked() {
    QString file_path = QFileDialog::getOpenFileName(
        this,
        "Select Bytecode File",
        QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation),
        "Bytecode Files (*.bin *.hex *.elf);;All Files (*.*)"
    );
    
    if (!file_path.isEmpty()) {
        selected_file_path_ = file_path;
        updateUIState();
        
        // Update advanced tab with file info
        QFileInfo file_info(file_path);
        QString info_text = QString(
            "File: %1\n"
            "Size: %2 bytes\n"
            "Modified: %3\n"
            "Path: %4"
        ).arg(file_info.fileName())
         .arg(file_info.size())
         .arg(file_info.lastModified().toString())
         .arg(file_info.absoluteFilePath());
        
        bytecode_info_text_->setPlainText(info_text);
        
        qCInfo(canopyGui) << "Selected file:" << file_path;
    }
}

void MainWindow::onRefreshDevicesClicked() {
    startDeviceDiscovery();
}

void MainWindow::onUploadClicked() {
    if (selected_file_path_.isEmpty() || device_combo_->currentText() == "No CockpitVM devices found") {
        QMessageBox::warning(this, "Upload Error", "Please select a bytecode file and target device.");
        return;
    }
    
    upload_in_progress_ = true;
    updateUIState();
    
    status_label_->setText("Starting upload...");
    progress_bar_->setValue(0);
    
    // TODO: Implement actual upload via ProtocolClient
    qCInfo(canopyGui) << "Upload started for file:" << selected_file_path_;
    
    // Simulate upload progress for now
    progress_bar_->setValue(50);
    status_label_->setText("Upload simulation - CANOPY-1.1.1 foundation");
}

void MainWindow::onCancelUploadClicked() {
    if (protocol_client_) {
        protocol_client_->cancelUpload();
    }
    
    upload_in_progress_ = false;
    updateUIState();
    
    status_label_->setText("Upload cancelled");
    progress_bar_->setValue(0);
    
    qCInfo(canopyGui) << "Upload cancelled by user";
}

void MainWindow::onUploadProgress(int percentage, const QString& stage) {
    progress_bar_->setValue(percentage);
    status_label_->setText(stage);
    
    // Log to advanced tab
    QString log_entry = QString("[%1] %2% - %3\n")
        .arg(QTime::currentTime().toString())
        .arg(percentage)
        .arg(stage);
    protocol_log_text_->append(log_entry);
}

void MainWindow::onUploadComplete(bool success, const QString& message) {
    upload_in_progress_ = false;
    updateUIState();
    
    if (success) {
        progress_bar_->setValue(100);
        status_label_->setText("Upload completed successfully");
        statusBar()->showMessage("Upload completed", 5000);
        
        QMessageBox::information(this, "Upload Complete", message);
    } else {
        progress_bar_->setValue(0);
        status_label_->setText("Upload failed");
        statusBar()->showMessage("Upload failed", 5000);
        
        QMessageBox::critical(this, "Upload Failed", message);
    }
    
    QString log_entry = QString("[%1] Upload %2: %3\n")
        .arg(QTime::currentTime().toString())
        .arg(success ? "COMPLETED" : "FAILED")
        .arg(message);
    protocol_log_text_->append(log_entry);
    
    qCInfo(canopyGui) << "Upload completed:" << success << message;
}

void MainWindow::onDeviceDiscovered(const QString& device_path, const QString& version) {
    device_combo_->addItem(QString("%1 (%2)").arg(device_path, version));
    device_combo_->setEnabled(true);
    updateUIState();
    
    qCInfo(canopyGui) << "Device discovered:" << device_path << version;
}

} // namespace canopy