# CMakeLists.txt for integrated LuaExecutor with phase1 IPC
cmake_minimum_required(VERSION 3.20)
project(x4_injector_integrated LANGUAGES CXX)

# Find required packages
find_package(spdlog CONFIG REQUIRED)
find_package(nlohmann_json CONFIG REQUIRED)
find_package(imgui CONFIG REQUIRED)
find_package(minhook CONFIG REQUIRED)
find_package(unofficial-inih CONFIG REQUIRED)
find_package(Vulkan REQUIRED)

# Add the integrated x4_injector library
add_library(x4_injector_integrated SHARED
    src/dllmain_integrated.cpp
    src/config.cpp
    src/telemetry_collector.cpp
    src/utils/console.cpp
    src/utils/mem.cpp
    src/utils/utils.cpp
    src/hooks/hooks.cpp
    src/hooks/hook_vulkan.cpp
    src/hooks/imgui_impl_win32.cpp
    src/hooks/imgui_impl_vulkan.cpp
    src/X4/lua.cpp
    src/X4/menu/menu.cpp
    src/X4/menu/Addons/TextEditor.cpp
    src/safe_injection/SafeInjectionBridge_stub.cpp
)

target_include_directories(x4_injector_integrated PUBLIC 
    include
    include/imgui_impl
    src
    src/X4
    src/utils
    src/hooks
    src/safe_injection
)

# Link libraries
target_link_libraries(x4_injector_integrated PRIVATE 
    spdlog::spdlog 
    nlohmann_json::nlohmann_json
    imgui::imgui
    unofficial::inih::inireader
    Vulkan::Vulkan
)

# Handle MinHook linking
if (TARGET minhook::minhook)
    target_link_libraries(x4_injector_integrated PRIVATE minhook::minhook)
else()
    target_link_directories(x4_injector_integrated PRIVATE "${CMAKE_BINARY_DIR}/vcpkg_installed/${VCPKG_TARGET_TRIPLET}/lib")
    find_library(MINHOOK_LIB_PATH
        NAMES minhook minhook.x64 minhook.x64.lib
        PATHS "${CMAKE_BINARY_DIR}/vcpkg_installed/${VCPKG_TARGET_TRIPLET}/lib" "$ENV{VCPKG_ROOT}/installed/${VCPKG_TARGET_TRIPLET}/lib"
        NO_DEFAULT_PATH)

    if (NOT MINHOOK_LIB_PATH)
        message(WARNING "minhook library not found in vcpkg_installed libs; the linker may still fail.")
    else()
        target_link_libraries(x4_injector_integrated PRIVATE "${MINHOOK_LIB_PATH}")
        
        get_filename_component(MH_DIR ${MINHOOK_LIB_PATH} DIRECTORY)
        get_filename_component(MH_FILENAME ${MINHOOK_LIB_PATH} NAME)
        set(MH_COPY "${MH_DIR}/minhook.lib")
        if (NOT EXISTS "${MH_COPY}")
            execute_process(
                COMMAND ${CMAKE_COMMAND} -E copy "${MINHOOK_LIB_PATH}" "${MH_COPY}"
                RESULT_VARIABLE _mh_copy_result
                OUTPUT_QUIET ERROR_QUIET)
            if (NOT _mh_copy_result EQUAL 0)
                message(WARNING "Failed to copy ${MINHOOK_LIB_PATH} to ${MH_COPY} (rc=${_mh_copy_result}).")
            else()
                message(STATUS "Created fallback ${MH_COPY} from ${MH_FILENAME}.")
            endif()
        endif()
    endif()
endif()

# Additional Windows libraries for graphics and injection
target_link_libraries(x4_injector_integrated PRIVATE 
    d3d11 
    dxgi 
    psapi
)

target_compile_definitions(x4_injector_integrated PRIVATE 
    _CRT_SECURE_NO_WARNINGS
    IMGUI_IMPL_WIN32_DISABLE_GAMEPAD
)

set_target_properties(x4_injector_integrated PROPERTIES
    OUTPUT_NAME "x4_injector_integrated"
    SUFFIX ".asi"  # Use .asi extension for ASI plugin
)
