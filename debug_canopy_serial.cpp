#include <QCoreApplication>
#include <QSerialPort>
#include <QSerialPortInfo>
#include <QFileInfo>
#include <iostream>
#include "frame_parser/UniversalFrameParser.h"

using namespace canopy;

int main(int argc, char *argv[]) {
    QCoreApplication app(argc, argv);
    
    std::cout << "=== Canopy Serial Port Debug Tool ===" << std::endl;
    
    QString device_path = "/dev/ttyUSB1";
    if (argc > 1) {
        device_path = argv[1];
    }
    
    std::cout << "Testing device path: " << device_path.toStdString() << std::endl;
    
    // Test 1: Check if QFileInfo extraction works correctly
    QString basename = QFileInfo(device_path).baseName();
    std::cout << "\nStep 1: Path parsing" << std::endl;
    std::cout << "Full path: " << device_path.toStdString() << std::endl;
    std::cout << "Extracted basename: " << basename.toStdString() << std::endl;
    
    // Test 2: Check if device is found in QSerialPortInfo
    std::cout << "\nStep 2: Device enumeration check" << std::endl;
    bool device_found = false;
    for (const auto& port_info : QSerialPortInfo::availablePorts()) {
        std::cout << "  Available port: " << port_info.portName().toStdString();
        if (port_info.portName() == basename) {
            std::cout << " ✅ MATCH!";
            device_found = true;
        }
        std::cout << std::endl;
    }
    
    if (!device_found) {
        std::cout << "❌ ERROR: Device not found in QSerialPortInfo list!" << std::endl;
        return 1;
    }
    std::cout << "✅ Device found in enumeration" << std::endl;
    
    // Test 3: Try the exact createFrameParser logic
    std::cout << "\nStep 3: Testing createFrameParser function" << std::endl;
    auto parser_result = createFrameParser(device_path, 2000);
    
    if (!parser_result.has_value()) {
        std::cout << "❌ createFrameParser FAILED!" << std::endl;
        std::cout << "Error: " << parser_result.error().message.toStdString() << std::endl;
        return 1;
    }
    
    std::cout << "✅ createFrameParser succeeded" << std::endl;
    
    // Test 4: Try to access the serial port through the parser
    std::cout << "\nStep 4: Testing serial port access" << std::endl;
    auto parser = std::move(parser_result.value());
    
    if (!parser) {
        std::cout << "❌ Parser is null!" << std::endl;
        return 1;
    }
    
    // Test 5: Try parseFrame (which should open the serial port)
    std::cout << "\nStep 5: Testing parseFrame (opens serial port)" << std::endl;
    auto parse_result = parser->parseFrame();
    
    if (!parse_result.has_value()) {
        std::cout << "❌ parseFrame FAILED!" << std::endl;
        std::cout << "Error: " << parse_result.error().message.toStdString() << std::endl;
        
        // This is expected since there's no data to parse, but it should open the port
        if (parse_result.error().type == FrameError::TIMEOUT) {
            std::cout << "✅ Port opened successfully (timeout is normal)" << std::endl;
        } else {
            std::cout << "❌ Port opening failed!" << std::endl;
            return 1;
        }
    }
    
    // Test 6: Check if we can get the port handle
    std::cout << "\nStep 6: Testing port handle access" << std::endl;
    auto* port = parser->getPort();
    
    if (!port) {
        std::cout << "❌ getPort() returned null!" << std::endl;
        return 1;
    }
    
    std::cout << "✅ Port handle obtained" << std::endl;
    std::cout << "Port state: " << (port->isOpen() ? "OPEN" : "CLOSED") << std::endl;
    
    // Test 7: Try to write data (like our handshake would)
    if (port->isOpen()) {
        std::cout << "\nStep 7: Testing write operation" << std::endl;
        
        // Clear buffers like we do in the handshake
        port->clear(QSerialPort::AllDirections);
        
        QByteArray test_data("CANOPY_TEST");
        qint64 written = port->write(test_data);
        port->flush();
        
        if (written == test_data.size()) {
            std::cout << "✅ Write successful: " << written << " bytes" << std::endl;
            std::cout << "   TX LED should be lighting up!" << std::endl;
        } else {
            std::cout << "❌ Write failed: " << written << "/" << test_data.size() << " bytes" << std::endl;
            std::cout << "   Error: " << port->errorString().toStdString() << std::endl;
        }
    }
    
    std::cout << "\n=== Debug Complete ===" << std::endl;
    return 0;
}