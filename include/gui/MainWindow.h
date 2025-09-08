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

// Forward declarations for diagnostics
namespace diagnostics {
    class ObservabilitySession;
}

QT_BEGIN_NAMESPACE
class QFileDialog;
namespace Ui { class MainWindow; }
QT_END_NAMESPACE

#include "gui/BytecodeAnalysisPane.h"
#include "gui/ProtocolInspectorPane.h"
#include "gui/DeviceInformationPane.h"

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
    void onDeviceSelectionChanged();
    
    // Protocol worker signals
    void onUploadProgress(int percentage, const QString& stage);
    void onUploadComplete(bool success, const QString& message);
    void onDeviceDiscovered(const DeviceInfo& device);
    
    // Advanced tab signals
    void onDeviceInfoQueryRequested(const QString& port);

private:
    void setupUI();
    void updateUIState();
    void startDeviceDiscovery();
    void finalizeDeviceDiscovery();
    void performUpload(const QString& device_path, const std::vector<uint8_t>& bytecode_data);
    
    // Advanced tab management
    void setupAdvancedTab();
    void updateAdvancedTabAccess(bool upload_in_progress);
    void populateBytecodeAnalysis(const QString& filepath);
    void populateProtocolInspector(const std::vector<RawFrame>& frames); // Legacy mock data
    void populateProtocolInspectorDiagnostic(std::unique_ptr<diagnostics::ObservabilitySession> session); // Real captured data
    void populateDeviceInformation(const QString& port);
    
    // Helper methods
    std::vector<RawFrame> createMockProtocolFrames(const QString& device_path, size_t data_size);
    
    // UI Form
    Ui::MainWindow* ui_;
    
    // Core Components
    std::unique_ptr<ProtocolClient> protocol_client_;
    std::unique_ptr<DeviceDiscovery> device_discovery_;
    std::unique_ptr<QThread> worker_thread_;
    
    // Advanced tab panes
    BytecodeAnalysisPane* bytecode_pane_;
    ProtocolInspectorPane* protocol_pane_;
    DeviceInformationPane* device_pane_;
    
    // State
    QString selected_file_path_;
    bool upload_in_progress_;
};

} // namespace canopy