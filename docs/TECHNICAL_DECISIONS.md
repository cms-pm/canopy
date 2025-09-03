# Canopy Technical Decision Record

**Document Purpose**: Record of critical technical decisions made during architecture design  
**Decision Authority**: Principal Embedded Software Architect + User Requirements  
**Decision Process**: Systematic ambiguity reduction through 1000+ question analysis

---

## Decision Context: Architecture Foundation

### **Problem Statement**
Design a standalone GUI bytecode uploader for CockpitVM that leverages existing Oracle bootloader components while providing intuitive user experience and robust error handling.

### **Constraints**
- Must integrate with existing Oracle bootloader protocol validation
- Requires reliable resource management for serial hardware
- Needs extensibility for future hardware targets
- Should minimize development time while maximizing code quality

---

## Critical Technical Decisions

### **Decision TD-1: Implementation Language - C++ vs Python**

**Alternatives Evaluated**:
- **Python + PyQt6**: Faster development, Oracle CLI compatibility
- **C++ + Qt6**: RAII resource management, performance, existing C++ Oracle components

**Decision**: **C++ with Qt6**

**Rationale**:
- **Resource Management Excellence**: RAII provides automatic cleanup of serial connections and prevents resource leaks
- **Existing C++ Oracle Components**: Direct integration with `frame_parser_universal.hpp` without binding complexity
- **Performance & Determinism**: No Python GIL, garbage collection pauses, or runtime dependencies
- **Exception Safety**: `std::expected` provides explicit error propagation without exceptions crossing boundaries
- **Deployment Simplicity**: Single executable with minimal dependencies

**Trade-offs Accepted**:
- +2 hours additional setup time for C++ build system
- Slightly more verbose than Python implementation
- Qt C++ learning curve vs PyQt simplicity

**Principal Architect Assessment**: "C++ advantages are compelling for embedded tooling characteristics"

---

### **Decision TD-2: Shared Library Boundary - Operation vs Protocol Level**

**Alternatives Evaluated**:
- **A) Frame-Level**: Library handles binary frame parsing only
- **B) Protocol-Level**: Library handles individual protocol operations (handshake, prepare, transfer, verify)
- **C) Operation-Level**: Library provides high-level operations (flash_bytecode, verify_device)

**Decision**: **Protocol-Level Boundary (Option B)**

**Rationale**:
- **Debugging Visibility**: GUI maintains access to individual protocol steps for troubleshooting
- **Error Isolation**: Can retry individual protocol operations rather than entire sequences
- **Flexibility**: GUI can compose high-level operations while maintaining protocol transparency
- **Oracle Compatibility**: Maintains same protocol execution patterns as Oracle CLI

**Principal Architect Guidance**: "Embedded systems favor thin, transparent abstractions over convenient but opaque ones"

---

### **Decision TD-3: Threading Model - QThread vs AsyncIO vs Worker Queue**

**Alternatives Evaluated**:
- **A) QThread + Signals**: Protocol operations in separate QThread with signal/slot communication
- **B) Python AsyncIO**: Single-threaded cooperative async/await pattern
- **C) Worker Queue Pattern**: Protocol operations as queued jobs with thread pool

**Decision**: **QThread + Signals (Option A)**

**Rationale**:
- **Qt-Native Integration**: Mature, well-documented pattern with excellent tooling support
- **Clean Separation**: Worker thread handles protocol, main thread handles UI updates
- **Built-in Progress Reporting**: Natural signal/slot progress indication
- **Easy Cancellation**: Thread termination provides reliable operation cancellation
- **Proven Reliability**: Established pattern in embedded tooling applications

**Comparison Analysis**:
| Aspect | QThread + Signals | AsyncIO | Worker Queue |
|--------|-------------------|---------|--------------|
| Qt Integration | ✅ Native | ❌ Experimental | ✅ Compatible |
| Debugging | ✅ Simple | ✅ Single-threaded | ❌ Complex |
| Scalability | ✅ Adequate | ✅ Efficient | ✅ High |
| Complexity | ✅ Moderate | ✅ Low | ❌ High |

---

### **Decision TD-4: Hardware Discovery Strategy**

**Alternatives Evaluated**:
- **A) Serial Port Enumeration + Handshake**: Scan `/dev/ttyUSB*`, identify via "Version: CockpitVM-4.6.3"
- **B) USB VID/PID Detection**: USB device descriptors to identify STM32 devices
- **C) Combined Approach**: USB enumeration + serial probing with device capabilities

**Decision**: **Serial Port Enumeration + Handshake (Option A)**

**Rationale**:
- **Oracle Protocol Compatibility**: Uses same handshake identification as existing Oracle CLI
- **Reliable Device Identification**: CockpitVM version string provides definitive identification
- **Implementation Simplicity**: Reuses existing Oracle handshake protocol validation
- **Cross-Platform Compatibility**: Serial enumeration works consistently across Linux/macOS/Windows

**User Requirement**: "scanning" to search for connected compatible hardware targets

---

### **Decision TD-5: User Interface Complexity Model**

**Alternatives Evaluated**:
- **A) Simplified Consumer**: Single "Upload Bytecode" button, minimal configuration
- **B) Professional Tool**: Multiple tabs equivalent to Oracle CLI functionality
- **C) Progressive Disclosure**: Simple default with "Advanced" modes revealing technical capabilities

**Decision**: **Progressive Disclosure (Option C) - Start with A, rough-in for B**

**Rationale**:
- **User Experience Flexibility**: Serves both simple and advanced user needs
- **Development Staged Approach**: Start with foundational simple interface, add advanced capabilities incrementally
- **Future Extensibility**: Architecture supports advanced features without UI complexity for basic users
- **Advanced Tab Content**: Basic bytecode information displayed in DIAG console format for consistency

**User Requirement**: "Start foundational and offer an advanced tab... later offers more in-depth info"

---

### **Decision TD-6: Error Recovery Strategy**

**Alternatives Evaluated**:
- **A) Automatic Retry**: GUI automatically retries with exponential backoff
- **B) User-Guided Recovery**: Clear error messages with specific recovery suggestions
- **C) Hybrid Recovery**: Automatic retry for transient errors, user guidance for persistent errors

**Decision**: **Hybrid Recovery (Option C)**

**Rationale**:
- **Smart Error Classification**: Transient errors (CRC failures, timeouts) handled automatically
- **User Control**: Persistent errors (device not found, wrong firmware) provide clear guidance
- **Protocol Robustness**: Leverages Oracle bootloader's proven error handling patterns
- **User Experience**: Minimizes user interruption while providing recovery control

**Principal Architect Refinement**: "Embedded systems reliability comes from predictable error handling, not intelligent error handling"

---

### **Decision TD-7: Validation and Testing Strategy**

**Alternatives Evaluated**:
- **A) Oracle CLI Equivalence**: GUI must pass identical Golden Triangle tests
- **B) GUI-Specific Testing**: Focus on UI responsiveness and user workflow validation
- **C) Dual Validation**: Both Oracle CLI compatibility AND GUI-specific testing

**Decision**: **GUI-Specific Testing (Option B)**

**Rationale**:
- **User-Centric Validation**: Focus on user workflow outcomes rather than internal protocol parity
- **Protocol Reliability**: Leverage Oracle protocol's proven checks, balances, and failsafes
- **Development Efficiency**: Avoid maintaining two separate validation frameworks
- **Quality Focus**: "Robust, reliable, clearly coded, and extensible/maintainable"

**User Requirement**: "the outcome is the key: a robust, reliable, clearly coded, and extensible/maintainable piece of software"

---

### **Decision TD-8: Device Support Scope**

**Alternatives Evaluated**:
- **A) Single Target Focus**: Hard-coded for STM32G431CB + WeAct CoreBoard
- **B) STM32 Family Support**: Auto-detection of STM32G4xx series with device adaptation
- **C) Extensible Platform**: Plugin architecture for different microcontroller families

**Decision**: **Extensible Platform (Option C)**

**Rationale**:
- **Future-Proof Architecture**: Plugin architecture supports hardware evolution
- **Hardware Scanning**: "scanning" capability enables discovery of compatible devices
- **Development Staged**: Start with STM32G431CB, add plugin capabilities incrementally
- **Market Expansion**: Enables support for broader embedded development community

**User Requirement**: "we could come up with 'scanning' to search for connected compatible connected hardware targets"

---

## Implementation Architecture Summary

**Final Architecture Decision Matrix**:

| Component | Technology Choice | Key Benefit |
|-----------|------------------|-------------|
| **Language** | C++ + Qt6 | RAII resource management |
| **Threading** | QThread + Signals | Qt-native integration |
| **Protocol** | Oracle library reuse | Validated protocol stack |
| **UI Model** | Progressive disclosure | User flexibility |
| **Hardware** | Extensible platform | Future compatibility |
| **Error Handling** | Hybrid recovery | Smart + user control |
| **Testing** | GUI-specific validation | User outcome focus |

**Architecture Quality Gates**:
1. **Resource Management**: RAII compliance verification
2. **Protocol Reliability**: Oracle compatibility validation  
3. **User Experience**: Workflow acceptance criteria
4. **Code Quality**: Clean, documented, maintainable implementation

---

**Decision Record Authority**: Principal Embedded Software Architect  
**User Requirements Integration**: Systematic ambiguity reduction process  
**Technical Foundation**: C++ Qt6 with Oracle library integration  
**Quality Standard**: User workflow acceptance with technical excellence