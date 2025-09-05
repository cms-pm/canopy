#pragma once

#include <QMainWindow>
#include <QTabWidget>
#include <QPushButton>
#include <QProgressBar>
#include <QTextEdit>
#include <QComboBox>
#include <QLabel>
#include <QThread>
#include <memory>
#include <vector>

QT_BEGIN_NAMESPACE
class QFileDialog;
namespace Ui { class MainWindow; }
QT_END_NAMESPACE

namespace canopy {

class ProtocolClient;
class DeviceDiscovery;
struct DeviceInfo;

/**
 * Main application window for Canopy bytecode uploader.
 * 
 * Provides simple interface for file selection, device choice, and upload progress.
 * Implements progressive disclosure with Simple/Advanced tabs.
 */
class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    explicit MainWindow(QWidget* parent = nullptr);
    ~MainWindow();

private slots:
    void onSelectFileClicked();
    void onRefreshDevicesClicked();
    void onUploadClicked();
    void onCancelUploadClicked();
    
    // Protocol worker signals
    void onUploadProgress(int percentage, const QString& stage);
    void onUploadComplete(bool success, const QString& message);
    void onDeviceDiscovered(const DeviceInfo& device);

private:
    void setupUI();
    void updateUIState();
    void startDeviceDiscovery();
    void finalizeDeviceDiscovery();
    void performUpload(const QString& device_path, const std::vector<uint8_t>& bytecode_data);
    
    // UI Form
    Ui::MainWindow* ui_;
    
    // Core Components
    std::unique_ptr<ProtocolClient> protocol_client_;
    std::unique_ptr<DeviceDiscovery> device_discovery_;
    std::unique_ptr<QThread> worker_thread_;
    
    // State
    QString selected_file_path_;
    bool upload_in_progress_;
};

} // namespace canopy