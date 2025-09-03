#include "protocol/SerialConnection.h"
#include <QSerialPortInfo>
#include <QLoggingCategory>

Q_LOGGING_CATEGORY(canopySerial, "canopy.serial")

namespace canopy {

SerialConnection::SerialConnection(const QString& device_path, qint32 baud_rate)
    : serial_port_(std::make_unique<QSerialPort>())
    , device_path_(device_path)
    , baud_rate_(baud_rate)
    , is_open_(false)
{
    serial_port_->setPortName(device_path);
    serial_port_->setBaudRate(baud_rate);
    serial_port_->setDataBits(QSerialPort::Data8);
    serial_port_->setParity(QSerialPort::NoParity);
    serial_port_->setStopBits(QSerialPort::OneStop);
    serial_port_->setFlowControl(QSerialPort::NoFlowControl);
    
    qCInfo(canopySerial) << "Serial connection configured for:" << device_path << "at" << baud_rate << "baud";
}

SerialConnection::~SerialConnection() {
    close();
}

SerialConnection::SerialConnection(SerialConnection&& other) noexcept
    : serial_port_(std::move(other.serial_port_))
    , device_path_(std::move(other.device_path_))
    , baud_rate_(other.baud_rate_)
    , is_open_(other.is_open_)
{
    other.is_open_ = false;
    qCDebug(canopySerial) << "Serial connection moved from" << other.device_path_ << "to" << device_path_;
}

SerialConnection& SerialConnection::operator=(SerialConnection&& other) noexcept {
    if (this != &other) {
        close();  // Close current connection
        
        serial_port_ = std::move(other.serial_port_);
        device_path_ = std::move(other.device_path_);
        baud_rate_ = other.baud_rate_;
        is_open_ = other.is_open_;
        
        other.is_open_ = false;
        qCDebug(canopySerial) << "Serial connection move-assigned to" << device_path_;
    }
    return *this;
}

std::expected<void, ConnectionError> SerialConnection::open() {
    if (is_open_) {
        return std::unexpected(ConnectionError{
            ConnectionError::ALREADY_OPEN,
            QString("Serial connection already open: %1").arg(device_path_),
            "Close existing connection before opening new one"
        });
    }
    
    if (!serial_port_) {
        return std::unexpected(ConnectionError{
            ConnectionError::CONFIGURATION_FAILED,
            "Serial port not properly configured",
            "Recreate SerialConnection object"
        });
    }
    
    // Check if device exists
    bool device_found = false;
    for (const auto& port_info : QSerialPortInfo::availablePorts()) {
        if (port_info.portName() == device_path_ || 
            ("/dev/" + port_info.portName()) == device_path_) {
            device_found = true;
            break;
        }
    }
    
    if (!device_found) {
        return std::unexpected(ConnectionError{
            ConnectionError::DEVICE_NOT_FOUND,
            QString("Serial device not found: %1").arg(device_path_),
            "Check device connection and ensure it's plugged in"
        });
    }
    
    if (!serial_port_->open(QIODevice::ReadWrite)) {
        QSerialPort::SerialPortError error = serial_port_->error();
        QString error_msg = serial_port_->errorString();
        
        ConnectionError::Type error_type = ConnectionError::IO_ERROR;
        QString recovery_suggestion = "Check device connection and try again";
        
        switch (error) {
        case QSerialPort::DeviceNotFoundError:
            error_type = ConnectionError::DEVICE_NOT_FOUND;
            recovery_suggestion = "Ensure device is connected and detected by system";
            break;
        case QSerialPort::PermissionError:
            error_type = ConnectionError::PERMISSION_DENIED;
            recovery_suggestion = "Check user permissions for serial device access";
            break;
        default:
            error_type = ConnectionError::IO_ERROR;
            recovery_suggestion = "Check device connection and system resources";
            break;
        }
        
        return std::unexpected(ConnectionError{
            error_type,
            QString("Failed to open %1: %2").arg(device_path_, error_msg),
            recovery_suggestion
        });
    }
    
    is_open_ = true;
    qCInfo(canopySerial) << "Serial connection opened:" << device_path_ << "at" << baud_rate_ << "baud";
    
    return {};
}

void SerialConnection::close() {
    if (serial_port_ && is_open_) {
        serial_port_->close();
        is_open_ = false;
        qCInfo(canopySerial) << "Serial connection closed:" << device_path_;
    }
}

bool SerialConnection::isOpen() const {
    return is_open_ && serial_port_ && serial_port_->isOpen();
}

QSerialPort* SerialConnection::getPort() const {
    return isOpen() ? serial_port_.get() : nullptr;
}

QString SerialConnection::getDevicePath() const {
    return device_path_;
}

std::expected<SerialConnection, ConnectionError> 
createSerialConnection(const QString& device_path, qint32 baud_rate) {
    SerialConnection connection(device_path, baud_rate);
    
    auto result = connection.open();
    if (!result.has_value()) {
        return std::unexpected(result.error());
    }
    
    qCInfo(canopySerial) << "Created serial connection:" << device_path;
    return connection;
}

} // namespace canopy