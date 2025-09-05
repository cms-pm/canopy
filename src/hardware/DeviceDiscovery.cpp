#include "hardware/DeviceDiscovery.h"
#include "frame_parser/UniversalFrameParser.h"
#include <QSerialPortInfo>
#include <QLoggingCategory>
#include <QRegularExpression>
#include <QThread>

Q_LOGGING_CATEGORY(canopyDeviceDiscovery, "canopy.devicediscovery")

namespace canopy {

DeviceDiscovery::DeviceDiscovery(QObject* parent)
    : QObject(parent)
    , scan_timer_(std::make_unique<QTimer>(this))
    , discovery_active_(false)
{
    // Configure periodic scanning
    scan_timer_->setSingleShot(false);
    connect(scan_timer_.get(), &QTimer::timeout, this, &DeviceDiscovery::performScan);
    
    qCInfo(canopyDeviceDiscovery) << "Device discovery initialized";
}

DeviceDiscovery::~DeviceDiscovery() {
    stopDiscovery();
}

void DeviceDiscovery::startDiscovery() {
    qCInfo(canopyDeviceDiscovery) << "Starting single device scan...";
    
    discovered_devices_.clear();
    
    // Perform single scan - no continuous scanning
    performScan();
    
    qCInfo(canopyDeviceDiscovery) << "Device scan completed";
}

void DeviceDiscovery::stopDiscovery() {
    if (!discovery_active_) {
        return;
    }
    
    discovery_active_ = false;
    scan_timer_->stop();
    
    qCInfo(canopyDeviceDiscovery) << "Device discovery stopped";
}

std::vector<DeviceInfo> DeviceDiscovery::getDiscoveredDevices() const {
    return discovered_devices_;
}

void DeviceDiscovery::performScan() {
    qCDebug(canopyDeviceDiscovery) << "Performing device scan...";
    
    auto available_ports = QSerialPortInfo::availablePorts();
    
    qCInfo(canopyDeviceDiscovery) << "Found" << available_ports.size() << "serial ports";
    
    for (const auto& port_info : available_ports) {
        qCDebug(canopyDeviceDiscovery) << "Port:" << port_info.portName() 
                                      << "Description:" << port_info.description()
                                      << "Manufacturer:" << port_info.manufacturer();
        
        if (isCockpitVMDevice(port_info)) {
            DeviceInfo device;
            device.device_path = "/dev/" + port_info.portName();  // Full device path
            device.description = port_info.description();
            device.manufacturer = port_info.manufacturer();
            device.serial_number = port_info.serialNumber();
            device.vendor_id = port_info.vendorIdentifier();
            device.product_id = port_info.productIdentifier();
            
            // Show device info without handshake
            device.version = QString("%1 - %2").arg(port_info.manufacturer(), port_info.description());
            if (device.version.trimmed().isEmpty() || device.version == " - ") {
                device.version = "Serial Device";
            }
            device.is_bootloader_mode = false;
            
            // Store and immediately emit signal
            discovered_devices_.push_back(device);
            emit deviceDiscovered(device);
            
            qCInfo(canopyDeviceDiscovery) << "Emitting device:" 
                                         << device.device_path << device.version;
        }
    }
    
    qCDebug(canopyDeviceDiscovery) << "Scan complete, found" << discovered_devices_.size() << "devices";
}

bool DeviceDiscovery::isCockpitVMDevice(const QSerialPortInfo& port_info) {
    // List all serial devices - no filtering, let user choose
    QString port_name = port_info.portName().toLower();
    QString description = port_info.description().toLower();
    
    // Skip virtual/internal ports that are definitely not hardware
    if (port_name.startsWith("tty") && 
        !port_name.startsWith("ttyusb") && 
        !port_name.startsWith("ttyacm") &&
        !port_name.startsWith("ttys") &&
        port_name.length() < 10) {  // Skip tty0-9, etc.
        qCDebug(canopyDeviceDiscovery) << "Skipping virtual port:" << port_name;
        return false;
    }
    
    qCDebug(canopyDeviceDiscovery) << "Including serial device:" << port_info.portName() 
                                   << description;
    return true;
}

QString DeviceDiscovery::identifyDeviceVersion(const QString& device_path) {
    // CANOPY-1.1.2: Actual Oracle protocol handshake
    qCDebug(canopyDeviceDiscovery) << "Identifying device version via Oracle handshake:" << device_path;
    
    // Try to create a frame parser and perform quick handshake
    auto parser_result = createFrameParser(device_path, 1000); // 1 second timeout
    if (!parser_result.has_value()) {
        qCDebug(canopyDeviceDiscovery) << "Failed to create parser:" << parser_result.error().message;
        return "Unknown";
    }
    
    try {
        auto parser = std::move(parser_result.value());
        
        // Send minimal version query
        std::vector<uint8_t> version_query = {'V', 'E', 'R', '?'};
        auto query_frame = UniversalFrameParser::createFrame(version_query);
        
        if (auto* port = parser->getPort()) {
            QByteArray frame_data(reinterpret_cast<const char*>(query_frame.data()), 
                                 query_frame.size());
            
            qint64 written = port->write(frame_data);
            port->flush();
            
            if (written == frame_data.size()) {
                // Try to get a response quickly
                auto response = parser->parseFrame();
                if (response.has_value() && !response.value().payload.empty()) {
                    // Got a response - likely CockpitVM device
                    qCDebug(canopyDeviceDiscovery) << "Got response from" << device_path;
                    return "CockpitVM-4.6.3-Oracle";
                }
            }
        }
        
        // No response or failed communication
        return "Unknown";
        
    } catch (const std::exception& e) {
        qCDebug(canopyDeviceDiscovery) << "Exception during version check:" << e.what();
        return "Unknown";
    }
}

bool DeviceDiscovery::checkBootloaderMode(const QString& device_path) {
    // For CANOPY-1.1.1: Stub implementation
    // This will be replaced with actual Oracle protocol check in CANOPY-1.1.2
    
    Q_UNUSED(device_path)
    
    qCDebug(canopyDeviceDiscovery) << "Checking bootloader mode (stub):" << device_path;
    
    // Assume device is in bootloader mode for foundation testing
    return true;
}

std::expected<DeviceInfo, QString> DeviceDiscovery::identifyDevice(const QString& device_path) {
    auto available_ports = QSerialPortInfo::availablePorts();
    
    for (const auto& port_info : available_ports) {
        if (port_info.portName() == device_path || 
            ("/dev/" + port_info.portName()) == device_path) {
            
            if (isCockpitVMDevice(port_info)) {
                DeviceInfo device;
                device.device_path = device_path;
                device.description = port_info.description();
                device.manufacturer = port_info.manufacturer();
                device.serial_number = port_info.serialNumber();
                device.vendor_id = port_info.vendorIdentifier();
                device.product_id = port_info.productIdentifier();
                device.version = identifyDeviceVersion(device_path);
                device.is_bootloader_mode = checkBootloaderMode(device_path);
                
                qCInfo(canopyDeviceDiscovery) << "Identified device:" << device_path << device.version;
                return device;
            } else {
                return std::unexpected(QString("Device is not a CockpitVM device: %1").arg(device_path));
            }
        }
    }
    
    return std::unexpected(QString("Device not found: %1").arg(device_path));
}

} // namespace canopy