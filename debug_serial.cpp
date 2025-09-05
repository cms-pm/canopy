#include <QCoreApplication>
#include <QSerialPort>
#include <QSerialPortInfo>
#include <QTimer>
#include <iostream>
#include <QDebug>

int main(int argc, char *argv[]) {
    QCoreApplication app(argc, argv);
    
    std::cout << "=== Serial Port Diagnostic Tool ===" << std::endl;
    
    QString device_path = "/dev/ttyUSB1";
    if (argc > 1) {
        device_path = argv[1];
    }
    
    std::cout << "Testing device: " << device_path.toStdString() << std::endl;
    
    // List all available serial ports
    std::cout << "\n=== Available Serial Ports ===" << std::endl;
    auto ports = QSerialPortInfo::availablePorts();
    
    for (const auto& port : ports) {
        std::cout << "Port: " << port.portName().toStdString() << std::endl;
        std::cout << "  Description: " << port.description().toStdString() << std::endl;
        std::cout << "  Manufacturer: " << port.manufacturer().toStdString() << std::endl;
        std::cout << "  System Location: " << port.systemLocation().toStdString() << std::endl;
        std::cout << "  Vendor ID: 0x" << std::hex << port.vendorIdentifier() << std::dec << std::endl;
        std::cout << "  Product ID: 0x" << std::hex << port.productIdentifier() << std::dec << std::endl;
        std::cout << "  Serial Number: " << port.serialNumber().toStdString() << std::endl;
        std::cout << std::endl;
    }
    
    // Test basic serial port opening
    std::cout << "=== Testing Serial Port Connection ===" << std::endl;
    QSerialPort serial(device_path);
    
    // Configure port exactly like Oracle does
    serial.setBaudRate(QSerialPort::Baud115200);
    serial.setDataBits(QSerialPort::Data8);
    serial.setParity(QSerialPort::NoParity);
    serial.setStopBits(QSerialPort::OneStop);
    serial.setFlowControl(QSerialPort::NoFlowControl);
    
    std::cout << "Attempting to open: " << device_path.toStdString() << std::endl;
    std::cout << "Settings: 115200 8N1, no flow control" << std::endl;
    
    if (!serial.open(QIODevice::ReadWrite)) {
        std::cout << "❌ FAILED to open serial port!" << std::endl;
        std::cout << "Error: " << serial.errorString().toStdString() << std::endl;
        std::cout << "Error code: " << serial.error() << std::endl;
        return 1;
    }
    
    std::cout << "✅ SUCCESS: Serial port opened!" << std::endl;
    
    // Test basic write operation that should light up TX LED
    std::cout << "\n=== Testing Write Operation ===" << std::endl;
    QByteArray test_data("HELLO COCKPITVM TEST\r\n");
    
    std::cout << "Writing test data: " << test_data.toStdString();
    std::cout << "Data (hex): " << test_data.toHex(' ').toStdString() << std::endl;
    
    qint64 bytes_written = serial.write(test_data);
    bool flush_success = serial.flush();
    
    if (bytes_written == test_data.size() && flush_success) {
        std::cout << "✅ SUCCESS: Wrote " << bytes_written << " bytes to serial port" << std::endl;
        std::cout << "   TX LED should be lighting up now!" << std::endl;
    } else {
        std::cout << "❌ WRITE FAILED:" << std::endl;
        std::cout << "   Expected: " << test_data.size() << " bytes" << std::endl;
        std::cout << "   Actually wrote: " << bytes_written << " bytes" << std::endl;
        std::cout << "   Flush success: " << (flush_success ? "yes" : "no") << std::endl;
        std::cout << "   Error: " << serial.errorString().toStdString() << std::endl;
    }
    
    serial.close();
    std::cout << "\n=== Test Complete ===" << std::endl;
    
    return 0;
}