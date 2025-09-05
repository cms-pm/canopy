# Canopy GUI Development Context

## Project Overview
**Project**: Canopy - CockpitVM Bytecode Uploader GUI  
**Repository**: Separate from main CockpitVM project with symbolic link integration  
**Architecture**: C++ Qt6 with RAII resource management + Oracle library reuse  
**Development Methodology**: Chunk-based validation with full rollback capability

## Current Development Status
**Phase**: CANOPY-1 Foundation (C++ + Qt6)  
**Current Chunk**: CANOPY-1.4.1 - Advanced Tab UI Framework  
**Branch**: `canopy-1.1.3-upload-workflow`  
**Status**: Ready to implement Advanced diagnostics panel

## Architecture Foundation
**Implementation Language**: C++ with Qt6 (not Python)  
**Threading Model**: QThread + Signals for protocol operations  
**Resource Management**: RAII patterns for automatic cleanup  
**Error Handling**: std::expected for explicit error propagation  
**UI Model**: Progressive disclosure (Simple tab + Advanced tab)

## Oracle Library Integration
**Integration Strategy**: Direct C++ reuse via symbolic link to `../cockpit`  
**Frame Parser**: `cockpit-vm/tests/oracle_bootloader/lib/frame_parser_universal.hpp`  
**Protocol Boundary**: Protocol-level operations (handshake, prepare, transfer, verify)  
**Hardware Discovery**: Serial port enumeration + "Version: CockpitVM-4.6.3" handshake

## Technical Decisions (from systematic analysis)
1. **C++ vs Python**: C++ chosen for RAII, performance, Oracle C++ integration
2. **Shared Library Boundary**: Protocol-level for debugging visibility
3. **Threading**: QThread + Signals (Qt-native, mature, debuggable)
4. **Hardware Discovery**: Serial enumeration + handshake identification
5. **UI Complexity**: Progressive disclosure starting simple
6. **Error Recovery**: Hybrid (automatic retry + user guidance)
7. **Validation**: GUI-specific testing (user workflow focused)
8. **Device Support**: Extensible platform architecture

## Development Phases

### **CANOPY-1: Foundation (C++ + Qt6) - IN PROGRESS**
- **CANOPY-1.1**: Build System & Oracle Integration ✅ COMPLETED
  - CANOPY-1.1.1: CMake build system ✅
  - CANOPY-1.1.2: Oracle library integration ✅
  - CANOPY-1.1.3: Qt6 GUI framework ✅
- **CANOPY-1.3**: Qt Resource Integration ✅ COMPLETED
  - CANOPY-1.3.3: Professional UI with .ui files ✅
- **CANOPY-1.4**: Advanced Diagnostics Panel (IN PROGRESS)
  - CANOPY-1.4.1: Advanced Tab UI Framework
  - CANOPY-1.4.2: Bytecode Analysis Pane
  - CANOPY-1.4.3: Protocol Inspector Pane
  - CANOPY-1.4.4: Device Information Pane
  - CANOPY-1.4.5: Background Processing & Data Flow

### **CANOPY-2: Hardware & Communication** (Future)
- Device discovery enhancement, CockpitVM identification, Connection management

### **CANOPY-3: Upload Workflow** (Future)  
- Bytecode validation, Upload progress, Result reporting

### **CANOPY-4: Advanced Features** (Future)
- Protocol frame analysis, Extensibility framework

## Git Workflow Methodology
**Branch Strategy**: Feature branch per chunk  
**Commit Format**: "CANOPY-X.Y.Z: Description - validation complete"  
**Validation**: User workflow acceptance criteria  
**Rollback**: Full capability at chunk/phase/project levels

### Current Chunk Development
```bash
# Working branch
git checkout canopy-1.1.3-upload-workflow

# After validation complete
git checkout main
git merge canopy-1.1.3-upload-workflow
git tag v0.1.4
```

### CANOPY-1.4 Implementation Strategy
**Three-Pronged Diagnostics**: Bytecode analysis, protocol inspection, device information  
**Progressive Population**: Each user action updates only its corresponding pane  
**Clean Slate Pattern**: New actions replace previous data in that specific pane  
**Tab Access Control**: Advanced tab locked during Simple tab upload operations  
**Post-Mortem Analysis**: No live updates during uploads, final results only

## Build & Implementation Status
- **Qt6**: Core, Widgets, SerialPort ✅ | **CMake**: 3.20+ ✅ | **C++23**: std::expected ✅
- **Current Build**: Professional UI with Qt Designer .ui files and embedded resources
- **Device Discovery**: Reliable enumeration with proper timing (100ms delay fix)
- **Icon System**: Complete SVG/PNG icon set with Qt Resource integration

## Directory Structure
```
canopy-gui/
├── src/                    # C++ source files
├── include/               # Public header files
├── shared_libs/          # Oracle integration
├── cockpit-vm/           # Symbolic link to ../cockpit
├── resources/            # Qt resources
├── tests/                # Unit and integration tests
├── docs/                 # Project documentation
└── build/                # Build artifacts (gitignored)
```

## Key Files
- **CMakeLists.txt**: Qt6 build system with Oracle library integration
- **src/gui/MainWindow.ui**: Qt Designer professional UI layout
- **resources/canopy.qrc**: Qt Resource system for embedded icons
- **docs/CANOPY-1.4-ADVANCED-DIAGNOSTICS-PLAN.md**: Complete Advanced tab implementation plan
- **docs/CANOPY-1.3-IMPLEMENTATION-HISTORY.md**: Qt Resource integration history

## Chunk Validation Criteria
Each chunk must demonstrate:
1. **Functional Requirements**: Specified capabilities work correctly
2. **Resource Management**: No resource leaks (RAII compliance)
3. **Error Handling**: Clear error messages with recovery guidance
4. **Code Quality**: Clean, documented, maintainable C++

## Oracle of Truth
**User workflow acceptance criteria** (not Oracle CLI functional parity)  
Focus: "Robust, reliable, clearly coded, and extensible/maintainable software"

## Integration with CockpitVM
**Symbolic Link**: `cockpit-vm -> ../cockpit`  
**Oracle Libraries**: Direct access to validated frame parser and protocol components  
**Protocol Compatibility**: Uses same handshake and frame validation as Oracle CLI  
**Independence**: Separate versioning, releases, and development cycles

---

**Development Authority**: Principal Embedded Software Architect methodology  
**Quality Standard**: User workflow acceptance with technical excellence  
**Architecture Review**: Completed and approved for implementation