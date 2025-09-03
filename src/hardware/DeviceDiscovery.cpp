#include "hardware/DeviceDiscovery.h"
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
    if (discovery_active_) {
        return;
    }
    
    discovery_active_ = true;
    discovered_devices_.clear();
    
    // Perform initial scan
    performScan();
    
    // Start periodic scanning every 2 seconds
    scan_timer_->start(2000);
    
    qCInfo(canopyDeviceDiscovery) << "Device discovery started";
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
    if (!discovery_active_) {
        return;
    }
    
    qCDebug(canopyDeviceDiscovery) << "Performing device scan...";
    
    auto available_ports = QSerialPortInfo::availablePorts();
    std::vector<DeviceInfo> new_devices;
    
    for (const auto& port_info : available_ports) {
        if (isCockpitVMDevice(port_info)) {
            DeviceInfo device;
            device.device_path = port_info.portName();
            device.description = port_info.description();
            device.manufacturer = port_info.manufacturer();
            device.serial_number = port_info.serialNumber();
            device.vendor_id = port_info.vendorIdentifier();
            device.product_id = port_info.productIdentifier();
            
            // For CANOPY-1.1.1: Stub handshake to get version
            // This will be replaced with actual Oracle protocol handshake in CANOPY-1.1.2
            device.version = identifyDeviceVersion(device.device_path);
            device.is_bootloader_mode = checkBootloaderMode(device.device_path);
            
            new_devices.push_back(device);
            
            qCInfo(canopyDeviceDiscovery) << "Found CockpitVM device:" 
                                         << device.device_path << device.version;
        }
    }
    
    // Check for new devices
    for (const auto& new_device : new_devices) {
        bool is_new = true;
        for (const auto& existing : discovered_devices_) {
            if (existing.device_path == new_device.device_path) {
                is_new = false;
                break;
            }
        }
        
        if (is_new) {
            discovered_devices_.push_back(new_device);
            emit deviceDiscovered(new_device);
        }
    }
    
    // Check for removed devices
    auto it = discovered_devices_.begin();
    while (it != discovered_devices_.end()) {
        bool still_present = false;
        for (const auto& new_device : new_devices) {
            if (it->device_path == new_device.device_path) {
                still_present = true;
                break;
            }
        }
        
        if (!still_present) {
            emit deviceRemoved(*it);
            it = discovered_devices_.erase(it);
        } else {
            ++it;
        }
    }
    
    qCDebug(canopyDeviceDiscovery) << "Scan complete, found" << discovered_devices_.size() << "devices";
}

bool DeviceDiscovery::isCockpitVMDevice(const QSerialPortInfo& port_info) {
    // For CANOPY-1.1.1: Heuristic-based device identification
    // This will be enhanced with actual handshake in CANOPY-1.1.2
    
    QString port_name = port_info.portName().toLower();
    QString description = port_info.description().toLower();
    QString manufacturer = port_info.manufacturer().toLower();
    
    // Check for common USB-to-serial adapter patterns
    bool is_usb_serial = port_name.contains("usb") || 
                        port_name.contains("tty") ||
                        description.contains("serial") ||
                        description.contains("uart") ||
                        manufacturer.contains("ftdi") ||
                        manufacturer.contains("prolific") ||
                        manufacturer.contains("silicon labs");
    
    if (!is_usb_serial) {
        return false;
    }
    
    // For now, assume any USB serial device could be a CockpitVM
    // In CANOPY-1.1.2, we'll perform actual handshake verification
    qCDebug(canopyDeviceDiscovery) << "Potential CockpitVM device:" << port_info.portName() 
                                   << description << manufacturer;
    
    return true;
}

QString DeviceDiscovery::identifyDeviceVersion(const QString& device_path) {
    // For CANOPY-1.1.1: Stub implementation
    // This will be replaced with actual Oracle protocol handshake in CANOPY-1.1.2
    
    Q_UNUSED(device_path)
    
    qCDebug(canopyDeviceDiscovery) << "Identifying device version (stub):" << device_path;
    
    // Simulate version detection delay
    QThread::msleep(100);
    
    // Return mock version for foundation testing
    return "CockpitVM-4.6.3 (stub)";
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