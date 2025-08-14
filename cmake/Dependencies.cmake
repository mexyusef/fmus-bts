include(FetchContent)

# Find required system packages
find_package(Threads REQUIRED)

# External dependencies versions
set(GTEST_VERSION 1.14.0)
set(FMT_VERSION 10.2.1)
set(SPDLOG_VERSION 1.13.0)

# Google Test
FetchContent_Declare(
    googletest
    URL https://github.com/google/googletest/archive/refs/tags/v${GTEST_VERSION}.tar.gz
    URL_HASH SHA256=8ad598c73ad796e0d8280b082cebd82a630d73e73cd3c70057938a6501bba5d7
)
# For Windows: Prevent overriding the parent project's compiler/linker settings
set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(googletest)

# fmt
FetchContent_Declare(
    fmt
    URL https://github.com/fmtlib/fmt/archive/refs/tags/${FMT_VERSION}.tar.gz
    URL_HASH SHA256=1250e4cc58bf06ee631567523f48848dc4596133e163f02615c97f78bab6c811
)
FetchContent_MakeAvailable(fmt)

# spdlog
FetchContent_Declare(
    spdlog
    URL https://github.com/gabime/spdlog/archive/refs/tags/v${SPDLOG_VERSION}.tar.gz
    URL_HASH SHA256=534f2ee1a4dcbeb22249856edfb2be76a1cf4f708a20b0ac2ed090ee24cfdbc9
)
FetchContent_MakeAvailable(spdlog)

# Function to link common dependencies
function(target_link_common_dependencies target)
    target_link_libraries(${target}
        PRIVATE
            fmt::fmt
            spdlog::spdlog
            Threads::Threads
    )
endfunction() 