cmake_minimum_required(VERSION 3.20)
project(HighPerfKVStore VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED True)
set(CMAKE_CXX_EXTENSIONS False)

# Set common compiler flags for performance
if(MSVC)
    add_compile_options(/W4 /WX /O2 /MD)
    # Winsock2 Library
    link_libraries(ws2_32)
else()
    add_compile_options(-Wall -Wextra -Werror -O3 -pthread)
    link_libraries(pthread)
endif()

# Directories
include_directories(${CMAKE_SOURCE_DIR}/include)

# Source files
set(SOURCE_FILES
    src/Arena.cpp
    # src/WAL.cpp
    # src/SSTable.cpp
    # src/StorageEngine.cpp
    # src/TCPServer.cpp
)

# Core library
add_library(kvstore_core STATIC ${SOURCE_FILES})

# Test executable
add_executable(test_storage tests/test_storage.cpp)
target_link_libraries(test_storage PRIVATE kvstore_core)

# Enable CTest
enable_testing()
add_test(NAME StorageTest COMMAND test_storage)
