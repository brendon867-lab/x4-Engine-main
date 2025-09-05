add_library(ipc_lib STATIC
    ipc_common.h
    ipc_common.cpp
    pipe_server.h
    pipe_server.cpp
    pipe_client.h
    pipe_client.cpp
)

target_include_directories(ipc_lib PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

# Find required packages
find_package(nlohmann_json CONFIG REQUIRED)
find_package(spdlog CONFIG REQUIRED)

target_link_libraries(ipc_lib
    PUBLIC
        nlohmann_json::nlohmann_json
        spdlog::spdlog
)

# Windows-specific dependencies
if(WIN32)
    target_link_libraries(ipc_lib PRIVATE ws2_32)
endif()

# Set C++ standard
target_compile_features(ipc_lib PUBLIC cxx_std_17)

# Compile options
# Use high warning level but do not treat warnings as errors to ease integration
target_compile_options(ipc_lib PRIVATE
    $<$<CXX_COMPILER_ID:MSVC>:/W4>
    $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-Wall -Wextra -Wpedantic>
)

# Define preprocessor macros
target_compile_definitions(ipc_lib PUBLIC
    $<$<PLATFORM_ID:Windows>:WIN32_LEAN_AND_MEAN>
    $<$<PLATFORM_ID:Windows>:NOMINMAX>
)