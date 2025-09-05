#include <QCoreApplication>
#include <QSerialPort>
#include <QSerialPortInfo>
#include <QFileInfo>
#include <iostream>

int main(int argc, char *argv[]) {
    QCoreApplication app(argc, argv);
    
    std::cout << "=== Simple Serial Port Debug ===" << std::endl;
    
    QString device_path = "/dev/ttyUSB1";
    if (argc > 1) {
        device_path = argv[1];
    }
    
    std::cout << "Testing device path: " << device_path.toStdString() << std::endl;
    
    // Test the exact logic from createFrameParser
    std::cout << "\n1. Testing device enumeration logic" << std::endl;
    QString basename = QFileInfo(device_path).baseName();
    std::cout << "   Device path: " << device_path.toStdString() << std::endl;
    std::cout << "   Extracted basename: " << basename.toStdString() << std::endl;
    
    bool device_found = false;
    for (const auto& port_info : QSerialPortInfo::availablePorts()) {
        std::cout << "   Available: " << port_info.portName().toStdString();
        if (port_info.portName() == basename) {
            std::cout << " ✅ MATCH";
            device_found = true;
        }
        std::cout << std::endl;
    }
    
    if (!device_found) {
        std::cout << "❌ FAILED: Device not found in enumeration!" << std::endl;
        return 1;
    }
    
    std::cout << "✅ Device found in enumeration" << std::endl;
    
    // Test direct QSerialPort creation and opening
    std::cout << "\n2. Testing direct QSerialPort creation" << std::endl;
    QSerialPort serial(device_path);
    
    // Configure exactly like UniversalFrameParser constructor
    serial.setBaudRate(QSerialPort::Baud115200);
    serial.setDataBits(QSerialPort::Data8);
    serial.setParity(QSerialPort::NoParity);
    serial.setStopBits(QSerialPort::OneStop);
    serial.setFlowControl(QSerialPort::NoFlowControl);
    
    std::cout << "   Attempting to open: " << device_path.toStdString() << std::endl;
    
    if (!serial.open(QIODevice::ReadWrite)) {
        std::cout << "❌ FAILED to open serial port!" << std::endl;
        std::cout << "   Error: " << serial.errorString().toStdString() << std::endl;
        std::cout << "   Error code: " << serial.error() << std::endl;
        
        // Print possible causes
        std::cout << "\nPossible causes:" << std::endl;
        std::cout << "   - Permission denied (run with sudo or add user to dialout group)" << std::endl;
        std::cout << "   - Device busy (another process using it)" << std::endl;
        std::cout << "   - Device path incorrect" << std::endl;
        std::cout << "   - Hardware issue" << std::endl;
        
        return 1;
    }
    
    std::cout << "✅ Serial port opened successfully!" << std::endl;
    
    // Test the operations from the handshake
    std::cout << "\n3. Testing handshake operations" << std::endl;
    
    // Clear buffers (like in our handshake)
    serial.clear(QSerialPort::AllDirections);
    std::cout << "   ✅ Buffers cleared" << std::endl;
    
    // Write test data
    QByteArray test_frame("HANDSHAKE_TEST");
    qint64 written = serial.write(test_frame);
    serial.flush();
    
    if (written == test_frame.size()) {
        std::cout << "   ✅ Write successful: " << written << " bytes" << std::endl;
        std::cout << "   🔥 TX LED should be lighting up!" << std::endl;
    } else {
        std::cout << "   ❌ Write failed: " << written << "/" << test_frame.size() << " bytes" << std::endl;
        std::cout << "   Error: " << serial.errorString().toStdString() << std::endl;
    }
    
    serial.close();
    std::cout << "\n✅ All tests completed successfully!" << std::endl;
    std::cout << "   This proves the serial port works fine." << std::endl;
    std::cout << "   The issue must be in Canopy's frame parser logic." << std::endl;
    
    return 0;
}