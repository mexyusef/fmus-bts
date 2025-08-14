# Core library
add_library(fmus-core
    core/init.cpp
    core/message.cpp
    core/plugin.cpp
    core/config.cpp
    core/threading.cpp
)

set_common_target_properties(fmus-core)
target_link_common_dependencies(fmus-core)

target_include_directories(fmus-core
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:include>
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
)

install_fmus_target(fmus-core)

# GSM library
add_library(fmus-gsm
    gsm/common.cpp
)

set_common_target_properties(fmus-gsm)
target_link_common_dependencies(fmus-gsm)

target_include_directories(fmus-gsm
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:include>
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
)

install_fmus_target(fmus-gsm)

# BTS library
add_library(fmus-bts-lib
    bts/bts_manager.cpp
)

set_common_target_properties(fmus-bts-lib)
target_link_common_dependencies(fmus-bts-lib)
target_link_libraries(fmus-bts-lib
    PRIVATE
        fmus-core
        fmus-gsm
        fmus-transceiver
)

target_include_directories(fmus-bts-lib
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:include>
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
)

install_fmus_target(fmus-bts-lib)

# Transceiver library
add_library(fmus-transceiver
    transceiver/transceiver.cpp
)

set_common_target_properties(fmus-transceiver)
target_link_common_dependencies(fmus-transceiver)
target_link_libraries(fmus-transceiver
    PRIVATE
        fmus-core
)

target_include_directories(fmus-transceiver
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:include>
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
)

install_fmus_target(fmus-transceiver)

# Main executable
add_executable(fmus-bts
    main.cpp
)

set_common_target_properties(fmus-bts)
target_link_common_dependencies(fmus-bts)

target_link_libraries(fmus-bts
    PRIVATE
        fmus-core
        fmus-gsm
        fmus-bts-lib
        fmus-transceiver
)

install(TARGETS fmus-bts
    RUNTIME DESTINATION ${FMUS_INSTALL_BINDIR}
) 