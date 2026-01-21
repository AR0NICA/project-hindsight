cmake_minimum_required(VERSION 3.20)

project(Hindsight
    VERSION 0.1.0
    DESCRIPTION "Project Hindsight - Windows Network Traffic Monitor"
    LANGUAGES CXX
)

# C++17 standard required for structured bindings, std::optional, etc.
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Windows-specific settings
if(NOT WIN32)
    message(FATAL_ERROR "This project only supports Windows platform")
endif()

# Unicode support
add_definitions(-DUNICODE -D_UNICODE)

# Win32 lean and mean (exclude rarely-used APIs)
add_definitions(-DWIN32_LEAN_AND_MEAN)
add_definitions(-DNOMINMAX)

# Source files
set(SOURCES
    src/main.cpp
)

# Header files (for IDE project view)
set(HEADERS
)

# Resource files
set(RESOURCES
    res/resource.rc
)

# Create executable
add_executable(${PROJECT_NAME}
    ${SOURCES}
    ${HEADERS}
    ${RESOURCES}
)

# Link Windows libraries
target_link_libraries(${PROJECT_NAME} PRIVATE
    iphlpapi      # IP Helper API (GetExtendedTcpTable, etc.)
    ws2_32        # Winsock2 (network utilities)
    advapi32      # ETW (Event Tracing for Windows)
    tdh           # Trace Data Helper
    psapi         # Process Status API (GetModuleBaseName)
)

# Include directories
target_include_directories(${PROJECT_NAME} PRIVATE
    ${CMAKE_SOURCE_DIR}/include
    ${CMAKE_SOURCE_DIR}/src
)

# MSVC-specific compiler options
if(MSVC)
    target_compile_options(${PROJECT_NAME} PRIVATE
        /W4           # Warning level 4
        /WX           # Treat warnings as errors
        /permissive-  # Strict conformance mode
        /Zc:__cplusplus  # Correct __cplusplus macro
        /utf-8        # Source and execution charset UTF-8
    )
    
    # UAC manifest embedding via linker
    set_target_properties(${PROJECT_NAME} PROPERTIES
        LINK_FLAGS "/MANIFESTUAC:\"level='requireAdministrator' uiAccess='false'\""
    )
    
    # Static runtime for standalone deployment (no MSVC runtime DLLs needed)
    set_property(TARGET ${PROJECT_NAME} PROPERTY
        MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>"
    )
endif()

# Output directory
set_target_properties(${PROJECT_NAME} PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
    OUTPUT_NAME "hindsight"
)

# Installation
install(TARGETS ${PROJECT_NAME}
    RUNTIME DESTINATION bin
)

# Print configuration summary
message(STATUS "")
message(STATUS "=== Project Hindsight Configuration ===")
message(STATUS "Version:       ${PROJECT_VERSION}")
message(STATUS "C++ Standard:  ${CMAKE_CXX_STANDARD}")
message(STATUS "Build Type:    ${CMAKE_BUILD_TYPE}")
message(STATUS "Compiler:      ${CMAKE_CXX_COMPILER_ID} ${CMAKE_CXX_COMPILER_VERSION}")
message(STATUS "========================================")
message(STATUS "")
