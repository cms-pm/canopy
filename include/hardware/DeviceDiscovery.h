#pragma once

#include <QObject>
#include <QTimer>
#include <QSerialPortInfo>
#include <QString>
#include <vector>
#include <memory>
#include <expected>

namespace canopy {

struct DeviceInfo {
    QString device_path;
    QString description;
    QString manufacturer;
    QString serial_number;
    QString version;
    uint16_t vendor_id = 0;
    uint16_t product_id = 0;
    bool is_bootloader_mode = false;
};

/**
 * Device discovery service for CockpitVM hardware detection.
 * 
 * Provides automatic scanning and identification of CockpitVM devices
 * using serial port enumeration and protocol handshake verification.
 */
class DeviceDiscovery : public QObject {
    Q_OBJECT

public:
    explicit DeviceDiscovery(QObject* parent = nullptr);
    ~DeviceDiscovery();

    /**
     * Start automatic device discovery scanning.
     */
    void startDiscovery();
    
    /**
     * Stop automatic device discovery scanning.
     */
    void stopDiscovery();
    
    /**
     * Get list of currently discovered devices.
     */
    std::vector<DeviceInfo> getDiscoveredDevices() const;
    
    /**
     * Identify a specific device by path.
     * 
     * @param device_path Serial device path to identify
     * @return DeviceInfo on success, error message on failure
     */
    std::expected<DeviceInfo, QString> identifyDevice(const QString& device_path);

signals:
    /**
     * Emitted when a new CockpitVM device is discovered.
     */
    void deviceDiscovered(const DeviceInfo& device);
    
    /**
     * Emitted when a previously discovered device is removed.
     */
    void deviceRemoved(const DeviceInfo& device);

private slots:
    void performScan();

private:
    bool isCockpitVMDevice(const QSerialPortInfo& port_info);
    QString identifyDeviceVersion(const QString& device_path);
    bool checkBootloaderMode(const QString& device_path);
    
    std::unique_ptr<QTimer> scan_timer_;
    std::vector<DeviceInfo> discovered_devices_;
    bool discovery_active_;

};

} // namespace canopy