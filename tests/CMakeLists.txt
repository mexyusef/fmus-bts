# Test executable
add_executable(fmus-tests
    test_core.cpp
)

set_common_target_properties(fmus-tests)

target_link_libraries(fmus-tests
    PRIVATE
        fmus-core
        fmus-gsm
        fmus-bts-lib
        fmus-transceiver
        gtest
        gtest_main
)

target_include_directories(fmus-tests
    PRIVATE
        ${CMAKE_SOURCE_DIR}/include
        ${CMAKE_CURRENT_SOURCE_DIR}
)

# Add test to CTest
add_test(NAME CoreTests COMMAND fmus-tests)

# Set test properties
set_tests_properties(CoreTests PROPERTIES
    TIMEOUT 60
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
)
