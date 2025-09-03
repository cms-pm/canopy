#pragma once

#include <QSerialPort>
#include <QString>
#include <memory>
#include <expected>

namespace canopy {

struct ConnectionError {
    enum Type {
        DEVICE_NOT_FOUND,
        PERMISSION_DENIED,
        ALREADY_OPEN,
        CONFIGURATION_FAILED,
        IO_ERROR
    };
    
    Type type;
    QString message;
    QString recovery_suggestion;
};

/**
 * RAII wrapper for QSerialPort with automatic resource management.
 * 
 * Provides exception-safe serial port handling with move-only semantics
 * to ensure proper cleanup and prevent resource leaks.
 */
class SerialConnection {
public:
    /**
     * Create serial connection to specified device.
     * 
     * @param device_path Serial device path (e.g., "/dev/ttyUSB0")
     * @param baud_rate Connection baud rate (default: 115200)
     */
    explicit SerialConnection(const QString& device_path, qint32 baud_rate = 115200);
    
    /**
     * Destructor automatically closes connection if open.
     */
    ~SerialConnection();
    
    // Move-only semantics for RAII
    SerialConnection(const SerialConnection&) = delete;
    SerialConnection& operator=(const SerialConnection&) = delete;
    SerialConnection(SerialConnection&&) noexcept;
    SerialConnection& operator=(SerialConnection&&) noexcept;
    
    /**
     * Open serial connection with configured parameters.
     * 
     * @return Success or ConnectionError
     */
    std::expected<void, ConnectionError> open();
    
    /**
     * Close serial connection (automatically called by destructor).
     */
    void close();
    
    /**
     * Check if connection is open and ready.
     */
    bool isOpen() const;
    
    /**
     * Get underlying QSerialPort for advanced operations.
     * 
     * @return QSerialPort pointer or nullptr if not open
     */
    QSerialPort* getPort() const;
    
    /**
     * Get device path this connection is configured for.
     */
    QString getDevicePath() const;

private:
    std::unique_ptr<QSerialPort> serial_port_;
    QString device_path_;
    qint32 baud_rate_;
    bool is_open_;
};

/**
 * Factory function for creating serial connections with error handling.
 * 
 * @param device_path Serial device path
 * @param baud_rate Connection baud rate
 * @return SerialConnection on success, ConnectionError on failure
 */
std::expected<SerialConnection, ConnectionError> 
createSerialConnection(const QString& device_path, qint32 baud_rate = 115200);

} // namespace canopy