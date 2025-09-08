# Canopy - CockpitVM Bytecode Uploader GUI

<div align="center">

![Canopy Logo](resources/icons/canopy-icon.svg)

[![Qt](https://img.shields.io/badge/Qt-6.x-green.svg)](https://www.qt.io/)
[![C++](https://img.shields.io/badge/C++-23-blue.svg)](https://en.cppreference.com/w/cpp/23)
[![CockpitVM](https://img.shields.io/badge/CockpitVM-4.6.3-orange.svg)](../cockpit/)
[![Platform](https://img.shields.io/badge/Platform-STM32G4-red.svg)](https://www.st.com/en/microcontrollers-microprocessors/stm32g4-series.html)
[![License](https://img.shields.io/badge/License-TBD-lightgrey.svg)](#)

**Professional GUI application for reliable CockpitVM firmware uploads with comprehensive diagnostics**

</div>

## Overview

Canopy is a Qt6-based desktop application that provides a robust, user-friendly interface for uploading bytecode to CockpitVM-enabled devices. Built with enterprise-grade reliability and extensibility in mind, it demonstrates modern C++ GUI development practices and embedded systems integration.

### Key Technical Achievements

- **Advanced UI Architecture**: Progressive disclosure design with Simple/Advanced tab structure
- **Protocol Integration**: Direct reuse of validated CockpitVM Oracle libraries via symbolic linking
- **Enhanced Diagnostics**: Real-time protocol frame capture with comprehensive error reporting  
- **Professional Qt6 Implementation**: Resource system, custom widgets, RAII patterns
- **Device Discovery**: Robust serial port enumeration with CockpitVM handshake identification
- **Error Recovery**: Comprehensive timeout handling and user guidance systems

## Current Development Status

**Phase**: CANOPY-1.4.x - Advanced Diagnostics Framework  
**Branch**: `main` (production-ready foundation)  
**Architecture**: Validated Qt6 + C++23 with Oracle library integration

### Completed Milestones

- ✅ **CANOPY-1.1**: Build system & Oracle integration with symbolic linking architecture
- ✅ **CANOPY-1.3**: Professional UI implementation with Qt Designer and resource system
- ✅ **CANOPY-1.4.1**: Advanced tab framework with progressive disclosure
- ✅ **CANOPY-1.4.2**: Enhanced bytecode analysis pane with hex viewer
- ✅ **CANOPY-1.4.3**: Protocol inspector with real-time frame capture
- ✅ **Enhanced Bootloader Protocol V2.0**: Complete A1/A2/B session architecture

### In Development

- 🔨 **Device Information Browser**: STM32G4 hardware integration and flash readback
- 🔨 **Background Processing**: QThread-based upload workflow with progress reporting
- 📋 **Hardware Integration**: Enhanced CockpitVM device communication protocols

## Architecture Highlights

### Technical Design Decisions

```cpp
// RAII Resource Management
class ProtocolClient {
    std::unique_ptr<QSerialPort> serial_port_;
    std::expected<UploadResult, ProtocolError> uploadBytecode();
};

// Progressive Disclosure UI
class MainWindow {
    SimpleBytecodePane* simple_pane_;    // Entry-level workflow
    AdvancedDiagnosticPane* advanced_pane_; // Power-user features
};
```

### Integration Strategy

- **Oracle Library Reuse**: Direct C++ integration via `../cockpit` symbolic link
- **Frame Parser Integration**: Universal parser for protocol-level debugging
- **Qt6 Modern Practices**: Signals/slots, resource system, designer workflows
- **Error Handling**: `std::expected` for explicit error propagation

## Enhanced Bootloader Protocol V2.0

A significant technical contribution is the design and specification of the Enhanced Bootloader Protocol V2.0, featuring:

- **A1/A2/B Session Architecture**: Clean separation of device info, flash read, and programming operations
- **STM32G4 Hardware Integration**: 64-bit alignment, bounds checking, verification
- **Mealy-Moore State Machine**: Deterministic protocol flow with command-descriptive states
- **Protobuf Messaging**: Structured communication with comprehensive error recovery

## Quick Start

### Prerequisites
- Qt6 (Core, Widgets, SerialPort)
- CMake 3.20+
- C++23 compatible compiler
- CockpitVM-compatible device

### Build & Run
```bash
mkdir build && cd build
cmake -DCMAKE_BUILD_TYPE=Release ..
make -j$(nproc)
./canopy
```

## Project Structure

```
canopy-gui/
├── src/gui/                 # Qt6 GUI implementation
├── src/protocol/            # CockpitVM protocol client
├── src/diagnostics/         # Frame capture & analysis
├── include/                 # Public headers
├── resources/               # Qt resources (icons, UI files)  
├── shared_libs/            # Oracle library integration
├── docs/                   # Technical specifications
└── tests/                  # Unit & integration tests
```

## Documentation

### Technical Specifications
- **[Enhanced Bootloader Protocol V2.0](docs/ENHANCED_BOOTLOADER_PROTOCOL_V2_SPECIFICATION.md)**: Complete protocol architecture
- **[Implementation Guides](docs/)**: Team-specific development guidance
- **[Advanced Diagnostics Plan](docs/CANOPY-1.4-ADVANCED-DIAGNOSTICS-PLAN.md)**: Framework architecture

### Development Methodology
- **Phase-based validation**: Each increment demonstrates working functionality
- **Chunk-based development**: Manageable development cycles with rollback capability  
- **Technical excellence**: Focus on maintainable, extensible, well-documented code

## Key Learnings & Innovations

### GUI Architecture
- Progressive disclosure prevents cognitive overload while maintaining power-user access
- Qt Designer integration enables rapid UI iteration with professional polish
- Resource system provides scalable asset management for enterprise applications

### Embedded Systems Integration  
- Symbolic linking enables seamless reuse of validated embedded libraries
- Frame-level protocol capture provides unprecedented debugging visibility
- Hardware abstraction facilitates cross-platform device support

### Software Engineering
- Modern C++23 features (std::expected) improve error handling clarity
- RAII patterns prevent resource leaks in GUI applications
- Comprehensive documentation enables effective team collaboration

## Immediate Development Plans

### Short Term (Q4 2025)
- Complete Device Information Browser pane implementation
- Enhance background processing with Qt threading
- Implement comprehensive error recovery workflows

### Medium Term (Q1 2026)
- Multi-device support and batch operations
- Advanced protocol analysis and performance metrics
- Cross-platform deployment (Windows, macOS, Linux)

## Related Projects

- **[CockpitVM](../cockpit/)**: Core hypervisor and Oracle testing framework
- **[vm-bootloader](../vm-bootloader/)**: STM32G4 bootloader implementation

## Contributing

This project demonstrates production-quality embedded GUI development practices. Contributions welcome from developers interested in Qt6, embedded systems, or protocol design.

---

**Canopy** - Bridging the gap between embedded firmware and modern desktop applications