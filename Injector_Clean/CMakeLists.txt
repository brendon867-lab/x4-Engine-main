cmake_minimum_required(VERSION 3.21)
project(x4_ai_phase1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Add this line to help CMake find packages
list(APPEND CMAKE_PREFIX_PATH
	"C:/vcpkg/installed/x64-windows"
	"${CMAKE_SOURCE_DIR}/Phase2/vcpkg_installed/x64-windows"
	"${CMAKE_SOURCE_DIR}/vcpkg_installed/x64-windows"
	"${CMAKE_SOURCE_DIR}/../Phase2/vcpkg_installed/x64-windows"
)

option(BUILD_SHARED_LIBS "Build shared libs" ON)

# Ensure vcpkg installed dir is correctly exposed to generated MSBuild targets
# Some generated vcxproj files call applocal.ps1 with an -installedDir value computed
# by vcpkg; set the installed dir cache explicitly so MSBuild gets the repo path
if (EXISTS "${CMAKE_SOURCE_DIR}/vcpkg_installed")
	set(_VCPKG_INSTALLED_DIR "${CMAKE_SOURCE_DIR}/vcpkg_installed" CACHE PATH "vcpkg installed dir" FORCE)
	set(VCPKG_INSTALLED_DIR "${CMAKE_SOURCE_DIR}/vcpkg_installed" CACHE PATH "vcpkg installed dir" FORCE)
endif()

# Find common dependencies early so all targets can link them
find_package(spdlog CONFIG REQUIRED)
find_package(nlohmann_json CONFIG REQUIRED)
find_package(Lua REQUIRED)

# Add subdirectories in proper order - IPC library first, then main projects, then test tools
add_subdirectory(${CMAKE_SOURCE_DIR}/../Phase2/ipc ipc)
add_subdirectory(${CMAKE_SOURCE_DIR}/../Phase2/pipe_server_cpp pipe_server_cpp)
add_subdirectory(${CMAKE_SOURCE_DIR}/../Phase2/pipe_client_test pipe_client_test)
add_subdirectory(X4_LuaExecutor-main)
add_subdirectory(${CMAKE_SOURCE_DIR}/../Phase2/x4_ai x4_ai)
add_subdirectory(${CMAKE_SOURCE_DIR}/../Phase2/x4_injector x4_injector)

# Test executables and tools
# add_executable(symbol_probe
# 	x4_ipc_tests/symbol_probe.cpp
# 	Phase2/x4_injector/src/config.cpp
# )
# target_include_directories(symbol_probe PRIVATE Phase2/x4_injector/include Phase2/x4_ai/include x4_common/include)
# target_link_libraries(symbol_probe PRIVATE spdlog::spdlog nlohmann_json::nlohmann_json ipc_lib)
# if (DEFINED LUA_INCLUDE_DIR)
# 	target_include_directories(symbol_probe PRIVATE ${LUA_INCLUDE_DIR})
# endif()
# if (DEFINED LUA_LIBRARY)
# 	target_link_libraries(symbol_probe PRIVATE ${LUA_LIBRARY})
# elseif (DEFINED LUA_LIBRARIES)
# 	target_link_libraries(symbol_probe PRIVATE ${LUA_LIBRARIES})
# endif()
# if (EXISTS "${CMAKE_SOURCE_DIR}/vcpkg_installed/x64-windows/bin")
# 	add_custom_command(TARGET symbol_probe POST_BUILD
# 		COMMAND ${CMAKE_COMMAND} -E copy_directory
# 			"${CMAKE_SOURCE_DIR}/vcpkg_installed/x64-windows/bin"
# 			"$<TARGET_FILE_DIR:symbol_probe>"
# 		COMMAND ${CMAKE_COMMAND} -E copy_directory
# 			"${CMAKE_SOURCE_DIR}/vcpkg_installed/x64-windows/debug/bin"
# 			"$<TARGET_FILE_DIR:symbol_probe>"
# 	)
# endif()

# Script indexer (offline analysis of XML/Lua assets)
# add_executable(x4_script_indexer
# 	tools/script_indexer.cpp
# )
# target_link_libraries(x4_script_indexer PRIVATE )

# Telemetry test server (temporarily disabled due to missing DecisionEngine)
# add_executable(telemetry_test_server
#    tools/telemetry_test_server.cpp
#    Phase2/x4_ai/src/decision_engine.cpp
# )
# target_include_directories(telemetry_test_server PRIVATE Phase2/x4_injector/include Phase2/x4_ai/include x4_common/include)
# target_link_libraries(telemetry_test_server PRIVATE spdlog::spdlog nlohmann_json::nlohmann_json ipc_lib)

# Copy runtime DLLs for all test executables
# if (EXISTS "${CMAKE_SOURCE_DIR}/vcpkg_installed/x64-windows/bin")
# 	foreach(target symbol_probe x4_script_indexer)
# 		add_custom_command(TARGET ${target} POST_BUILD
# 			COMMAND ${CMAKE_COMMAND} -E copy_directory
# 				"${CMAKE_SOURCE_DIR}/vcpkg_installed/x64-windows/bin"
# 				"$<TARGET_FILE_DIR:${target}>"
# 			COMMAND ${CMAKE_COMMAND} -E copy_directory
# 				"${CMAKE_SOURCE_DIR}/vcpkg_installed/x64-windows/debug/bin"
# 				"$<TARGET_FILE_DIR:${target}>"
# 		)
# 	endforeach()
# endif()

enable_testing()

# Convenience: copy built injector DLL and plugin folder into the local game plugin path for quick testing
add_custom_target(install_to_game
	COMMAND ${CMAKE_COMMAND} -E echo "Installing to game plugin folder..."
	COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_SOURCE_DIR}/X4 Inject/LuaExecutor/plugins/LuaExecutor"
	COMMAND ${CMAKE_COMMAND} -E copy_if_different
		"$<TARGET_FILE:LuaExecutor>"
		"${CMAKE_SOURCE_DIR}/X4 Inject/LuaExecutor/plugins/LuaExecutor/LuaExecutor.asi"
	COMMENT "Copying injector DLL and plugin files to game folder"
)

# Minimal LuaExecutor target (stable version based on working 08/28 asi)
# include("Phase2/x4_injector/CMakeLists_minimal.txt") # This is now handled by the x4_injector subdirectory

# Deploy to external Steam installation (copies plugin folder, dinput8.dll and optionally converts LuaExecutor.dll -> LuaExecutor.asi)
add_custom_target(deploy_to_steam
	COMMAND ${CMAKE_COMMAND} -E echo "Running deploy_to_game.ps1"
	COMMAND powershell -NoProfile -ExecutionPolicy Bypass -File "${CMAKE_SOURCE_DIR}/scripts/deploy_to_game.ps1" -GamePath "C:/Program Files (x86)/Steam/steamapps/common/X4 Foundations"
	COMMENT "Deploying plugin files to Steam X4 Foundations installation"
)

set(LUAEXECUTOR_DLL_PATH "${CMAKE_SOURCE_DIR}/Injector source/X4_LuaExecutor-main/x64/Release/LuaExecutor.dll")
if (EXISTS "${LUAEXECUTOR_DLL_PATH}")
	add_custom_target(produce_luaexecutor_asi
		COMMAND ${CMAKE_COMMAND} -E echo "Producing LuaExecutor.asi from built LuaExecutor.dll"
		COMMAND powershell -NoProfile -ExecutionPolicy Bypass -File "${CMAKE_SOURCE_DIR}/scripts/produce_luaexecutor_asi.ps1"
		COMMENT "Create LuaExecutor.asi"
	)
else()
	add_custom_target(produce_luaexecutor_asi
		COMMAND ${CMAKE_COMMAND} -E echo "LuaExecutor.dll not found; skipping produce_luaexecutor_asi"
		COMMENT "Create LuaExecutor.asi (skipped)"
	)
endif()

add_dependencies(deploy_to_steam produce_luaexecutor_asi)

# Export all build artifacts to Main_build directory
add_custom_target(export_to_main_build
	COMMENT "Exporting all build artifacts to Main_build directory"
	COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_SOURCE_DIR}/Main_build"
	COMMAND ${CMAKE_COMMAND} -E copy_if_different "$<TARGET_FILE:x4_ai>" "${CMAKE_SOURCE_DIR}/Main_build/"
	COMMAND ${CMAKE_COMMAND} -E copy_if_different "$<TARGET_FILE:pipe_server_cpp>" "${CMAKE_SOURCE_DIR}/Main_build/"
	COMMAND ${CMAKE_COMMAND} -E copy_if_different "$<TARGET_FILE:pipe_client_test>" "${CMAKE_SOURCE_DIR}/Main_build/"
	COMMAND ${CMAKE_COMMAND} -E copy_if_different "$<TARGET_FILE:LuaExecutor>" "${CMAKE_SOURCE_DIR}/Main_build/"
	# Copy all runtime DLLs from vcpkg
	COMMAND ${CMAKE_COMMAND} -E copy_directory 
		"${CMAKE_SOURCE_DIR}/vcpkg_installed/x64-windows/bin" 
		"${CMAKE_SOURCE_DIR}/Main_build/"
	DEPENDS x4_ai pipe_server_cpp pipe_client_test LuaExecutor
)

# Ensure MSBuild custom-build stamp files exist so MSBuild incremental logic
# doesn't emit MSB8065 warnings when using the generated vcxproj wrappers.
add_custom_target(write_generate_stamp ALL
	COMMENT "Create CMake generate.stamp for MSBuild compatibility"
	COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_BINARY_DIR}/cmakefiles"
	COMMAND ${CMAKE_COMMAND} -E touch "${CMAKE_BINARY_DIR}/cmakefiles/generate.stamp"
)
