# Canopy Development Methodology

**Project**: Canopy - CockpitVM Bytecode Uploader GUI  
**Repository Strategy**: Separate repository with CockpitVM submodule integration  
**Development Approach**: Chunk-based validation with full rollback capability

---

## Architectural Decision Record

### **Decision: Separate Repository Architecture**

**Context**: Canopy is a standalone GUI tool that leverages CockpitVM Oracle bootloader components. We evaluated two git architecture approaches:

1. **Branch-based development** within main CockpitVM repository
2. **Separate repository** with submodule dependencies

**Decision**: Separate repository with CockpitVM submodule integration

**Rationale**:
- **Architectural Independence**: Canopy has independent release cycles, versioning, and distribution
- **Clean Development Workflow**: Isolated chunk-based development without monorepo complexity
- **Full Rollback Capability**: Complete git history isolation enables granular rollback at chunk, phase, or project levels
- **Future Extensibility**: Enables community contributions, independent CI/CD, and separate issue tracking

**Trade-offs Accepted**:
- Submodule dependency management complexity
- Integration testing requires submodule coordination
- Initial setup overhead

---

## Development Phases & Methodology

### **Phase Structure**
Following CockpitVM's proven methodology:

```
Phase CANOPY-X: High-level capability (e.g., "Foundation")
├── CANOPY-X.Y: Subphase implementation (e.g., "Protocol Integration") 
└── CANOPY-X.Y.Z: Validation chunk (e.g., "CMake Build System")
```

### **Chunk Validation Criteria**
Each chunk must demonstrate:
1. **Functional Requirements**: Specified capabilities work correctly
2. **Resource Management**: No leaked resources (RAII compliance)
3. **Error Handling**: Clear error messages with recovery guidance
4. **Code Quality**: Clean, documented, maintainable C++ implementation

**Oracle of Truth**: User workflow acceptance criteria (not Oracle CLI functional parity)

---

## Git Workflow Methodology

### **Branch Strategy: Feature Branch per Chunk**

```bash
# Chunk development workflow
git checkout main
git checkout -b canopy-X.Y.Z-chunk-description
# ... implement chunk ...
git commit -m "CANOPY-X.Y.Z: Chunk description - validation complete"
# ... validate chunk completion criteria ...
git checkout main
git merge canopy-X.Y.Z-chunk-description  
git tag vX.Y.Z  # Semantic versioning per chunk
git branch -d canopy-X.Y.Z-chunk-description  # Clean up
```

### **Commit Message Format**
```
CANOPY-X.Y.Z: Brief description of chunk completion

Detailed description of what was implemented and validated.
- Functional requirement 1 ✓
- Resource management validation ✓  
- Error handling verification ✓
- Code quality review ✓

Validation Evidence:
- [Specific evidence of chunk completion]
```

### **Rollback Capability Levels**

**Chunk Level Rollback**:
```bash
git revert <chunk-commit>  # Revert specific chunk
```

**Phase Level Rollback**:
```bash
git reset --hard <pre-phase-tag>  # Reset to before phase started
```

**Project Level Rollback**:
```bash
git reset --hard <stable-tag>  # Reset to known stable state
```

---

## Integration with CockpitVM (Submodule Strategy)

### **Submodule Structure**
```
canopy-gui/
├── src/, include/, docs/     # Canopy-specific code
├── CMakeLists.txt           # References submodule libraries
└── cockpit-vm/              # Submodule dependency
    └── tests/oracle_bootloader/lib/  # Oracle library components
```

### **Oracle Library Integration Points**
- **Frame Parser**: `cockpit-vm/tests/oracle_bootloader/lib/frame_parser_universal.hpp`
- **Protocol Definitions**: Bootloader protocol constants and message structures
- **Validation Patterns**: CRC calculation and error handling approaches

### **Submodule Update Workflow**
```bash
# Update to latest CockpitVM Oracle libraries
cd cockpit-vm
git pull origin main
cd ..
git add cockpit-vm
git commit -m "Update CockpitVM submodule to latest Oracle libraries"
```

---

## Quality Assurance Framework

### **Testing Strategy**
- **Unit Tests**: Individual component validation
- **Integration Tests**: Protocol operation end-to-end testing
- **GUI Tests**: User workflow validation
- **Resource Tests**: RAII and cleanup verification

### **Validation Gates**
Each chunk requires:
1. **Code Review**: Architecture and implementation quality
2. **Functional Validation**: Specified requirements demonstration
3. **Resource Audit**: Memory/handle leak verification
4. **Error Path Testing**: Exception safety and recovery validation

### **Continuous Integration**
```yaml
# Future CI/CD integration points
- Build verification (CMake + Qt6)
- Unit test execution
- Static analysis (clang-tidy, cppcheck)
- Resource leak detection (valgrind)
```

---

## Architecture Evolution Strategy

### **Extensibility Design Principles**
- **Plugin Architecture**: Hardware discovery extensions
- **Protocol Abstraction**: Support for future bootloader versions  
- **UI Framework**: Advanced diagnostics module integration
- **Configuration Management**: User preferences and device profiles

### **Technical Debt Management**
- **Refactoring Budget**: 20% of development time allocated for technical debt
- **Architecture Reviews**: Principal architect review at phase boundaries
- **Dependency Updates**: Regular submodule updates with regression testing

---

## Documentation Standards

### **Code Documentation**
- **Header Comments**: Purpose, usage, and ownership for all classes
- **API Documentation**: Public interface contracts and error conditions
- **Implementation Notes**: Complex algorithms and design decisions

### **Architecture Documentation**
- **Decision Records**: Major architectural choices with rationale
- **Integration Guides**: How to extend and modify core components
- **Troubleshooting Guides**: Common issues and resolution approaches

---

## Release Management

### **Versioning Strategy**
```
vMAJOR.MINOR.PATCH-canopy-PHASE.SUBPHASE.CHUNK
Examples:
- v0.1.1  # CANOPY-1.1.1 (CMake build system)
- v0.1.2  # CANOPY-1.1.2 (Oracle integration) 
- v1.0.0  # First stable release
```

### **Release Criteria**
- **Alpha**: Individual chunks validated
- **Beta**: Complete phases validated  
- **Stable**: Full user workflow validation complete

---

**Methodology Authority**: Principal Embedded Software Architect  
**Implementation Standard**: C++ with Qt6 + RAII resource management  
**Integration Strategy**: CockpitVM submodule with Oracle library reuse  
**Quality Gate**: User workflow acceptance criteria validation