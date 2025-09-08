cmake_minimum_required(VERSION 3.20)

project(Canopy 
    VERSION 1.0.0
    DESCRIPTION "CockpitVM Bytecode Uploader GUI"
    LANGUAGES CXX)

# C++23 required for std::expected and modern RAII patterns
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Find Qt6 components
find_package(Qt6 REQUIRED COMPONENTS
    Core
    Widgets
    SerialPort)

# Find Protobuf for Oracle protocol compatibility
find_package(Protobuf REQUIRED)

# Enable automatic MOC, UIC, and RCC processing
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)

# Include directories
include_directories(
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${CMAKE_CURRENT_SOURCE_DIR}/shared_libs
    ${CMAKE_CURRENT_SOURCE_DIR}/proto
)

# Oracle shared library integration via submodule
set(ORACLE_LIB_DIR ${CMAKE_CURRENT_SOURCE_DIR}/cockpit-vm/tests/oracle_bootloader/lib)
include_directories(${ORACLE_LIB_DIR})

# Source files
set(SOURCES
    src/main/main.cpp
    src/gui/MainWindow.cpp
    src/gui/BytecodeAnalysisPane.cpp
    src/gui/ProtocolInspectorPane.cpp
    src/gui/DeviceInformationPane.cpp
    src/protocol/ProtocolClient.cpp
    src/protocol/SerialConnection.cpp
    src/protocol/UniversalFrameParser.cpp
    src/hardware/DeviceDiscovery.cpp
    src/diagnostics/FrameCapture.cpp
    proto/bootloader.pb.cc
    resources/canopy.qrc
    src/gui/MainWindow.ui
)

# Header files
set(HEADERS
    include/gui/MainWindow.h
    include/gui/BytecodeAnalysisPane.h
    include/gui/ProtocolInspectorPane.h
    include/gui/DeviceInformationPane.h
    include/protocol/ProtocolClient.h
    include/protocol/SerialConnection.h
    include/hardware/DeviceDiscovery.h
    include/diagnostics/FrameCapture.h
    shared_libs/frame_parser/UniversalFrameParser.h
)

# Create main executable
add_executable(canopy ${SOURCES} ${HEADERS})

# Create Canopy serial diagnostic tool
add_executable(debug_canopy_serial 
    debug_canopy_serial.cpp 
    src/protocol/UniversalFrameParser.cpp
    shared_libs/frame_parser/UniversalFrameParser.h
    src/diagnostics/FrameCapture.cpp
    proto/bootloader.pb.cc)

# Link Qt6 libraries and protobuf
target_link_libraries(canopy
    Qt6::Core
    Qt6::Widgets
    Qt6::SerialPort
    ${Protobuf_LIBRARIES})

# Link libraries for Canopy diagnostic tool
target_link_libraries(debug_canopy_serial
    Qt6::Core
    Qt6::Widgets
    Qt6::SerialPort
    ${Protobuf_LIBRARIES})

# Compiler-specific options
if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU" OR CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
    target_compile_options(canopy PRIVATE
        -Wall
        -Wextra
        -Wpedantic
        -Werror
    )
endif()

# Debug/Release configurations
if(CMAKE_BUILD_TYPE STREQUAL "Debug")
    target_compile_definitions(canopy PRIVATE DEBUG=1)
    target_compile_options(canopy PRIVATE -g -O0)
else()
    target_compile_options(canopy PRIVATE -O2 -DNDEBUG)
endif()

# Install targets
install(TARGETS canopy
    RUNTIME DESTINATION bin)

# Install desktop file
install(FILES resources/canopy.desktop
    DESTINATION share/applications)

# Install icons
install(FILES resources/icons/canopy-16.png
    DESTINATION share/icons/hicolor/16x16/apps
    RENAME canopy.png)
install(FILES resources/icons/canopy-32.png
    DESTINATION share/icons/hicolor/32x32/apps
    RENAME canopy.png)
install(FILES resources/icons/canopy-48.png
    DESTINATION share/icons/hicolor/48x48/apps
    RENAME canopy.png)
install(FILES resources/icons/canopy-64.png
    DESTINATION share/icons/hicolor/64x64/apps
    RENAME canopy.png)
install(FILES resources/icons/canopy-icon.svg
    DESTINATION share/icons/hicolor/scalable/apps
    RENAME canopy.svg)

# Testing support
enable_testing()
# add_subdirectory(tests)  # TODO: Create tests/CMakeLists.txt