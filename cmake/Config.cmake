# Configure version header
configure_file(
    ${CMAKE_CURRENT_SOURCE_DIR}/include/fmus/version.h.in
    ${CMAKE_CURRENT_BINARY_DIR}/include/fmus/version.h
    @ONLY
)

# Add binary directory to include paths for generated files
include_directories(${CMAKE_CURRENT_BINARY_DIR}/include)

# Set installation paths
include(GNUInstallDirs)
set(FMUS_INSTALL_LIBDIR ${CMAKE_INSTALL_LIBDIR})
set(FMUS_INSTALL_BINDIR ${CMAKE_INSTALL_BINDIR})
set(FMUS_INSTALL_INCLUDEDIR ${CMAKE_INSTALL_INCLUDEDIR})
set(FMUS_INSTALL_CMAKEDIR ${CMAKE_INSTALL_LIBDIR}/cmake/fmus)

# Export targets
set(FMUS_EXPORT_FILE ${CMAKE_CURRENT_BINARY_DIR}/fmus-targets.cmake)
set(FMUS_CONFIG_FILE ${CMAKE_CURRENT_BINARY_DIR}/fmus-config.cmake)

# Function to install targets with export
function(install_fmus_target target)
    install(TARGETS ${target}
        EXPORT fmus-targets
        RUNTIME DESTINATION ${FMUS_INSTALL_BINDIR}
        LIBRARY DESTINATION ${FMUS_INSTALL_LIBDIR}
        ARCHIVE DESTINATION ${FMUS_INSTALL_LIBDIR}
        INCLUDES DESTINATION ${FMUS_INSTALL_INCLUDEDIR}
    )
endfunction() 