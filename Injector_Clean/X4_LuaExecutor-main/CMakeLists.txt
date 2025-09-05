cmake_minimum_required(VERSION 3.21)
project(LuaExecutor LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Collect sources automatically
file(GLOB_RECURSE SRC_FILES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp" "${CMAKE_CURRENT_SOURCE_DIR}/src/**/*.cpp")
# Exclude simple IPC client implementation to avoid duplicate symbols with pipe_client.cpp
list(FILTER SRC_FILES EXCLUDE REGEX ".*/src/ipc/pipe_client_simple\\.cpp$")
# Exclude alternative/simple IPC client implementation to avoid duplicate symbols
list(REMOVE_ITEM SRC_FILES "${CMAKE_SOURCE_DIR}/src/ipc/pipe_client_simple.cpp")
add_library(LuaExecutor SHARED ${SRC_FILES})

# Basic include paths
set(PROJ_SRC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_include_directories(LuaExecutor PRIVATE
    ${PROJ_SRC}
    ${PROJ_SRC}/utils
    ${PROJ_SRC}/ipc
    ${PROJ_SRC}/engine
    ${PROJ_SRC}/memory
    ${PROJ_SRC}/X4
)

# vcpkg discovery: select a single prefix to avoid duplicate headers (prefer Phase2)
set(_CANDIDATE_PREFIXES
    "${CMAKE_SOURCE_DIR}/vcpkg_installed/x64-windows"
    "${CMAKE_SOURCE_DIR}/vcpkg_installed/x64-windows-static"
    "${CMAKE_SOURCE_DIR}/../phase1/vcpkg_installed/x64-windows"
    "${CMAKE_SOURCE_DIR}/../Phase2/vcpkg_installed/x64-windows"
)

set(SELECTED_PREFIX "")
foreach(prefix IN LISTS _CANDIDATE_PREFIXES)
    if (EXISTS "${prefix}")
        set(SELECTED_PREFIX "${prefix}")
        break()
    endif()
endforeach()

set(VCPKG_INC "")
set(VCPKG_LIBDIRS "")
if (SELECTED_PREFIX)
    # Handle common vcpkg layouts
    # Prefer include roots that contain the backend header
    foreach(inc_candidate
        "${SELECTED_PREFIX}/include"
        "${SELECTED_PREFIX}/x64-windows/include"
        "${SELECTED_PREFIX}/x64-windows/x64-windows/include"
    )
        if (EXISTS "${inc_candidate}/imgui_impl_win32.h")
            set(VCPKG_INC "${inc_candidate}")
            break()
        endif()
    endforeach()
    # Fallback: use path with imgui.h if backend header not found above
    if (NOT VCPKG_INC)
        foreach(inc_candidate
            "${SELECTED_PREFIX}/include"
            "${SELECTED_PREFIX}/x64-windows/include"
            "${SELECTED_PREFIX}/x64-windows/x64-windows/include"
        )
            if (EXISTS "${inc_candidate}/imgui_impl_win32.h")
                set(VCPKG_INC "${inc_candidate}")
                break()
            endif()
        endforeach()
    endif()
    foreach(lib_candidate
        "${SELECTED_PREFIX}/lib"
        "${SELECTED_PREFIX}/debug/lib"
        "${SELECTED_PREFIX}/x64-windows/lib"
        "${SELECTED_PREFIX}/x64-windows/debug/lib"
    )
        if (EXISTS "${lib_candidate}")
            list(APPEND VCPKG_LIBDIRS "${lib_candidate}")
        endif()
    endforeach()
endif()

if (VCPKG_INC)
    target_include_directories(LuaExecutor PRIVATE ${VCPKG_INC})
    foreach(backend_dir
        "${VCPKG_INC}/imgui/backends"
        "${VCPKG_INC}/backends"
    )
        if (EXISTS "${backend_dir}/imgui_impl_win32.h")
            target_include_directories(LuaExecutor PRIVATE "${backend_dir}")
        endif()
    endforeach()
endif()

set(_EXTRA_LIBS "")
set(LUA_LIB "")
set(MINHOOK_LIB "")

# Helper: for important third-party libs (spdlog, INIReader, inih), prefer
# linking the debug variant for Debug config and the release variant otherwise.
foreach(_lib_name IN ITEMS spdlog)
    set(_dbg_path "")
    set(_rel_path "")
    foreach(libdir IN LISTS VCPKG_LIBDIRS)
        if (EXISTS "${libdir}/debug/${_lib_name}.lib")
            set(_dbg_path "${libdir}/debug/${_lib_name}.lib")
        endif()
        if (EXISTS "${libdir}/${_lib_name}.lib")
            set(_rel_path "${libdir}/${_lib_name}.lib")
        endif()
        if (EXISTS "${libdir}/x64-windows/debug/${_lib_name}.lib")
            set(_dbg_path "${libdir}/x64-windows/debug/${_lib_name}.lib")
        endif()
        if (EXISTS "${libdir}/x64-windows/${_lib_name}.lib")
            set(_rel_path "${libdir}/x64-windows/${_lib_name}.lib")
        endif()
    endforeach()
    if (_dbg_path AND _rel_path)
        list(APPEND _EXTRA_LIBS "$<$<CONFIG:Debug>:${_dbg_path}>$<$<NOT:$<CONFIG:Debug>>:${_rel_path}>")
    elseif (_rel_path)
        list(APPEND _EXTRA_LIBS "${_rel_path}")
    elseif (_dbg_path)
        list(APPEND _EXTRA_LIBS "${_dbg_path}")
    endif()
endforeach()

# Prefer to use the inih/INIReader imported target provided by vcpkg
find_package(unofficial-inih CONFIG QUIET)
if (unofficial::inih::inireader)
    target_link_libraries(LuaExecutor PRIVATE unofficial::inih::inireader)
else()
    find_package(inih CONFIG QUIET)
    if (TARGET unofficial::inih::inireader)
        target_link_libraries(LuaExecutor PRIVATE unofficial::inih::inireader)
    elseif (TARGET inih::inireader)
        target_link_libraries(LuaExecutor PRIVATE inih::inireader)
    else()
        # No imported target available; leave fallback to _EXTRA_LIBS if present
    endif()
endif()

# Find lua and minhook libs (prefer matching debug/release if possible)
foreach(libdir IN LISTS VCPKG_LIBDIRS)
    if (EXISTS "${libdir}/lua.lib" AND NOT LUA_LIB)
        set(LUA_LIB "${libdir}/lua.lib")
    endif()
    if (EXISTS "${libdir}/debug/lua.lib" AND NOT LUA_LIB)
        set(LUA_LIB "$<$<CONFIG:Debug>:${libdir}/debug/lua.lib>$<$<NOT:$<CONFIG:Debug>>:${libdir}/lua.lib>)")
    endif()
    if (NOT MINHOOK_LIB)
        if (EXISTS "${libdir}/minhook.lib")
            set(MINHOOK_LIB "${libdir}/minhook.lib")
        elseif (EXISTS "${libdir}/minhook.x64.lib")
            set(MINHOOK_LIB "${libdir}/minhook.x64.lib")
        elseif (EXISTS "${libdir}/libMinHook.x64.lib")
            set(MINHOOK_LIB "${libdir}/libMinHook.x64.lib")
        endif()
        if (EXISTS "${libdir}/debug/minhook.lib")
            set(MINHOOK_LIB "$<$<CONFIG:Debug>:${libdir}/debug/minhook.lib>$<$<NOT:$<CONFIG:Debug>>:${MINHOOK_LIB}>")
        endif()
    endif()
endforeach()

if (_EXTRA_LIBS)
    target_link_libraries(LuaExecutor PRIVATE ${_EXTRA_LIBS})
endif()

# Prefer imported targets from vcpkg for common libraries to ensure
# transitive dependencies are linked correctly (fmt, spdlog, imgui, minhook).
find_package(imgui CONFIG QUIET)
if (TARGET imgui::imgui)
    target_link_libraries(LuaExecutor PRIVATE imgui::imgui)
endif()

find_package(fmt CONFIG QUIET)
if (TARGET fmt::fmt)
    target_link_libraries(LuaExecutor PRIVATE fmt::fmt)
endif()

find_package(spdlog CONFIG QUIET)
if (TARGET spdlog::spdlog)
    target_link_libraries(LuaExecutor PRIVATE spdlog::spdlog)
endif()

find_package(minhook CONFIG QUIET)
if (TARGET minhook::minhook)
    target_link_libraries(LuaExecutor PRIVATE minhook::minhook)
endif()


# Vulkan: prefer vcpkg-provided import library
set(VULKAN_LIB "")
foreach(libdir IN LISTS VCPKG_LIBDIRS)
    if (EXISTS "${libdir}/vulkan-1.lib")
        set(VULKAN_LIB "${libdir}/vulkan-1.lib")
        break()
    endif()
endforeach()
if (NOT VULKAN_LIB)
    find_library(VULKAN_LIB NAMES vulkan-1)
endif()
if (VULKAN_LIB)
    target_link_libraries(LuaExecutor PRIVATE ${VULKAN_LIB})
endif()

if (LUA_LIB)
    target_link_libraries(LuaExecutor PRIVATE ${LUA_LIB})
endif()
if (MINHOOK_LIB)
    target_link_libraries(LuaExecutor PRIVATE ${MINHOOK_LIB})
endif()

if (MSVC)
    target_compile_definitions(LuaExecutor PRIVATE _CRT_SECURE_NO_WARNINGS WIN32 _WINDOWS LUAEXECUTOR_EXPORTS _WINDLL _USRDLL)
    target_compile_options(LuaExecutor PRIVATE /utf-8)
endif()

# Output as .asi
set_target_properties(LuaExecutor PROPERTIES OUTPUT_NAME "LuaExecutor" SUFFIX ".asi")
# If backend headers exist under the selected include, no extra includes are needed;
# avoid adding multiple ImGui include roots to prevent header conflicts.
