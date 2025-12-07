cmake_minimum_required(VERSION 3.10)
project(MeshNetwork)

# Set C++ standard
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Add compile options
add_compile_options(-Wall -Wextra -O2)

# Find threads library
find_package(Threads REQUIRED)

# Include directories
include_directories(
    ${CMAKE_SOURCE_DIR}/../core_implementation
)

# Source files for mesh_node
set(MESH_NODE_SOURCES
    ../core_implementation/mesh_node_main.cpp
    ../core_implementation/mesh_network.cpp
)

# Source files for orchestrator
set(ORCHESTRATOR_SOURCES
    ../core_implementation/orchestrator_main.cpp
    ../core_implementation/mesh_network.cpp
)

# Build mesh_node executable
add_executable(mesh_node ${MESH_NODE_SOURCES})
target_link_libraries(mesh_node Threads::Threads)

# Build orchestrator executable
add_executable(orchestrator ${ORCHESTRATOR_SOURCES})
target_link_libraries(orchestrator Threads::Threads)

add_executable(multilin ../core_implementation/multi_linucb_solver.cpp)
target_link_libraries(multilin Threads::Threads)



# Set output directory
set_target_properties(mesh_node orchestrator PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}
)

# Android specific settings
if(ANDROID)
    # Link against log library for Android logging
    find_library(log-lib log)
    target_link_libraries(mesh_node ${log-lib})
    target_link_libraries(orchestrator ${log-lib})
    target_link_libraries(multilin ${log-lib})
    
    # Set Android-specific compile definitions
    add_definitions(-DANDROID_BUILD)
    
    # Ensure PIE (Position Independent Executable) for Android 5.0+
    set(CMAKE_POSITION_INDEPENDENT_CODE ON)
    set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} -fPIE -pie")
endif()

# Installation rules
install(TARGETS mesh_node orchestrator
    RUNTIME DESTINATION bin
)