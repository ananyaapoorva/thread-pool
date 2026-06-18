cmake_minimum_required(VERSION 3.10)
project(ConcurrentTaskEngine CXX)

# Require full C++17 support
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Base compiler flags for warnings and threading
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -Wall -Wextra -pthread")

# Debug build flags: Enables ThreadSanitizer and disables optimizations
set(CMAKE_CXX_FLAGS_DEBUG "-g -O0 -fsanitize=thread")

# Release build flags: Turns on heavy optimizations for benchmarking
set(CMAKE_CXX_FLAGS_RELEASE "-O3 -DNDEBUG")

# Tell CMake where to look for header files
include_directories(include)

# Target 1: Correctness Tests (Built with Debug/Sanitizer)
add_executable(correctness_tests tests/correctness_tests.cpp src/thread_pool.cpp)

# Target 2: Benchmarks (Built with Release optimizations)
add_executable(benchmark src/benchmark.cpp src/thread_pool.cpp)