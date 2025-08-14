cmake_minimum_required(VERSION 3.20)
project(fmus-bts
    VERSION 0.1.0
    DESCRIPTION "Modern BTS Implementation combining YateBTS and TeleBTS features"
    LANGUAGES CXX C)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Options
option(FMUS_BUILD_TESTS "Build test suite" ON)
option(FMUS_BUILD_DOCS "Build documentation" OFF)

# Dependencies
include(cmake/Dependencies.cmake)

# Compiler flags
include(cmake/CompilerFlags.cmake)

# Project configuration
include(cmake/Config.cmake)

# Add subdirectories
add_subdirectory(src)
if(FMUS_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()

if(FMUS_BUILD_DOCS)
    add_subdirectory(docs)
endif() 