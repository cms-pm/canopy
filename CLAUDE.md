# Canopy GUI Development Context

## Project Overview
**Project**: Canopy - CockpitVM Bytecode Uploader GUI  
**Repository**: Separate from main CockpitVM project with symbolic link integration  
**Architecture**: C++ Qt6 with RAII resource management + Oracle library reuse  
**Development Methodology**: Chunk-based validation with full rollback capability

## Current Development Status
**Phase**: CANOPY-1 Foundation (C++ + Qt6)  
**Current Chunk**: CANOPY-1.1.1 - CMake build system with Oracle integration  
**Branch**: `canopy-1.1.1-cmake-build`  
**Status**: In progress - build system validation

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
- **CANOPY-1.1**: Build System & Oracle Integration
  - CANOPY-1.1.1: CMake build system (IN PROGRESS)
  - CANOPY-1.1.2: Oracle library integration
  - CANOPY-1.1.3: Qt6 GUI framework
  - CANOPY-1.1.4: Threading architecture

### **CANOPY-2: Hardware & Communication**
- CANOPY-2.1: Device discovery and enumeration
- CANOPY-2.2: CockpitVM device identification
- CANOPY-2.3: Connection management

### **CANOPY-3: Upload Workflow**
- CANOPY-3.1: Bytecode file validation
- CANOPY-3.2: Upload progress indication
- CANOPY-3.3: Result reporting

### **CANOPY-4: Advanced Features**
- CANOPY-4.1: Advanced diagnostics panel
- CANOPY-4.2: Protocol frame analysis
- CANOPY-4.3: Extensibility framework

## Git Workflow Methodology
**Branch Strategy**: Feature branch per chunk  
**Commit Format**: "CANOPY-X.Y.Z: Description - validation complete"  
**Validation**: User workflow acceptance criteria  
**Rollback**: Full capability at chunk/phase/project levels

### Current Chunk Development
```bash
# Working branch
git checkout canopy-1.1.1-cmake-build

# After validation complete
git checkout main
git merge canopy-1.1.1-cmake-build
git tag v0.1.1
git branch -d canopy-1.1.1-cmake-build
```

## Build Requirements
- **Qt6**: Core, Widgets, SerialPort modules
- **CMake**: 3.20+ for Qt6 integration
- **C++20**: For std::expected and RAII patterns
- **Compiler**: GCC 11+ or Clang 13+ with C++20 support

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
- **docs/DEVELOPMENT_METHODOLOGY.md**: Complete development process
- **docs/TECHNICAL_DECISIONS.md**: All architectural decisions with rationale
- **docs/PHASE_CANOPY_1_IMPLEMENTATION_PLAN.md**: Current phase detailed plan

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