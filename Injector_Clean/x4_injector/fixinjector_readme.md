**FixInjector Summary & Remediation**

This document summarizes the recent integration changes made to the injector (LuaExecutor -> `phase1/x4_injector`), the observed crash on X4 startup, how to reproduce it, and pragmatic, prioritized steps to diagnose and fix the injector so X4 launches cleanly.

**What We Changed**
- **Integrated Sources**: Copied the full LuaExecutor codebase into `phase1/x4_injector` (X4 Lua integration, utils, hooks, menu, and SafeInjection code).
- **CMake Project**: Updated `CMakeLists.txt` in `phase1/x4_injector` to include all required sources and vcpkg dependencies.
- **vcpkg Dependencies**: Ensured `imgui`, `spdlog`, `minhook`, `nlohmann-json`, `inih`, `lua`, and `vulkan` are present via vcpkg.
- **SafeInjection Stub**: Added `src/safe_injection/SafeInjectionBridge_stub.cpp` / `.h` to allow builds without the full SafeInjection implementation.
- **ImGui Backend Stubs**: Created safe stub implementations to satisfy link-time references:
  - `src/hooks/imgui_impl_stubs.h` (header)
  - `src/hooks/imgui_impl_stubs.cpp` (central stub set)
  - `src/hooks/imgui_impl_win32.cpp` (Win32 backend stub)
  - `src/hooks/imgui_impl_vulkan.cpp` (Vulkan backend stub)
- **Removed Conflicting Backends**: Removed / replaced duplicate or incompatible backend sources so the project builds deterministically.
- **Built Output**: Successfully built `x4_injector_integrated.asi` in `phase1/build/x4_injector/Release`.

**Observed Problem**
- Symptom: X4 crashes during startup when the `x4_injector_integrated.asi` is present (game either immediately exits or crashes while initializing rendering/hooking).
- Build: Release build completed successfully (no link errors). Crash occurs at runtime inside game process once the injector DLL loads or the Vulkan/DX hook code runs.

**Likely Root Causes** (short list of high-probability causes)
- **ImGui backend stubs are too shallow**: The stubbed functions satisfy the linker but do not emulate expected runtime behavior. Examples:
  - `ImGui_ImplVulkan_Init(...)` returns `true` but does not set up Vulkan state required later, causing use of uninitialized Vulkan handles.
  - `ImGui_ImplVulkan_CreateFontsTexture()` returns `true` but never creates/upload fonts. Rendering code may dereference null resources.
  - `ImGui_ImplWin32_WndProcHandler(...)` returns 0 or otherwise short-circuits message handling in a way the game or hook doesn’t expect.
- **Hook initialization ordering**: Hook code in `hook_vulkan.cpp` assumes successful ImGui/Vulkan init and proceeds to create resources or schedule rendering — stubs can cause invalid state.
- **SafeInjectionBridge stub differences**: The stub may omit expected synchronization, initialization or error returns the rest of the code expects.
- **ABI / Macro mismatches**: `IMGUI_IMPL_API` / calling conventions or extern linkage may differ between stub and real implementation (leading to bad returns or stack corruption).

**How To Reproduce (quick)**
1. Build: `cd phase1/build && cmake .. && cmake --build . --target x4_injector_integrated --config Release`
2. Copy `phase1/build/x4_injector/Release/x4_injector_integrated.asi` into X4 plugin folder used by the game (e.g., `X4 Inject/LuaExecutor/plugins/LuaExecutor/`).
3. Launch X4. Observe immediate crash/exit or crash during renderer initialization.

**Immediate Safe Diagnostic Steps**
- Reproduce under a debugger (Visual Studio -> Attach to Process on startup) or run X4 under WinDbg to capture stack trace and first-chance exceptions.
- Generate a crash dump using `procdump -ma -e -x <dumpdir> X4.exe` and inspect with WinDbg or Visual Studio.
- Enable file logging early in `dllmain_integrated.cpp` (use `spdlog::basic_logger_mt`) to record the init sequence and where we reach before crash.
- Temporarily rename the `.asi` or move it out of the plugins folder to confirm crash is injector-related.

**Prioritized, Safe Fix Plan (short)**
1. Reproduce crash with symbols (Debug build)
   - Switch the `x4_injector_integrated` build to `Debug` and build. This will make stack traces usable.
2. Make stubs defensive and observable
   - Change `ImGui_ImplVulkan_Init(...)` to return `false` (so hook code will avoid assuming success) OR make `hook_vulkan.cpp` check the return value and safely skip ImGui/Vulkan setup when init fails.
   - Change `ImGui_ImplVulkan_CreateFontsTexture()` to return `false` and make font creation guarded in `hook_vulkan.cpp`.
   - Change `ImGui_ImplWin32_WndProcHandler(...)` stub to forward to `DefWindowProc(hWnd, msg, wParam, lParam)` when not handling messages.
3. Harden `hook_vulkan.cpp` init path
   - Add explicit checks for return values from the ImGui backend init and early-return on failure.
   - Add null-pointer checks around Vulkan handles before use.
4. Validate SafeInjectionBridge
   - Temporarily disable SafeInjectionBridge initialization to test whether the crash is from the bridge.
5. Re-run under debugger and narrow crash address to file/line.

**Concrete Quick Edits (recommended, low-risk)**
- Edit `src/hooks/imgui_impl_vulkan.cpp`:
  - Return `false` from `ImGui_ImplVulkan_Init(...)` and from `ImGui_ImplVulkan_CreateFontsTexture()` until a real Vulkan backend is available.
- Edit `src/hooks/imgui_impl_win32.cpp`:
  - Implement `ImGui_ImplWin32_WndProcHandler(...)` so it calls `DefWindowProc(...)` when it does not handle the message.
- Edit `hook_vulkan.cpp`:
  - Add `if (!ImGui_ImplVulkan_Init(...)) { spdlog::warn("ImGui Vulkan init failed — skipping ImGui rendering"); /* skip rendering */ }`

**Commands & Quick Run**
Build Release:
```pwsh
cd "phase1/build"
cmake ..
cmake --build . --target x4_injector_integrated --config Release
```
Build Debug (recommended for debugging crash):
```pwsh
cd "phase1/build"
cmake .. -DCMAKE_BUILD_TYPE=Debug
cmake --build . --target x4_injector_integrated --config Debug
```

**Where I placed this file**
- `phase1/x4_injector/fixinjector_readme.md`

**Next Steps I can take for you (pick any)**
- Apply the safe stub changes described above (make Vulkan init return `false`, forward WndProc to `DefWindowProc`, and add checks in `hook_vulkan.cpp`). I can implement and run a Debug build.
- Run the game under a debugger and capture a stack trace (I will need permission to run the game here or instructions to reproduce locally).
- Temporarily disable hooking (edit `hook_vulkan.cpp`) to isolate the crash, then re-enable features incrementally.

If you want me to start applying fixes immediately, tell me which of the quick edits above you want first — I recommend starting with making `ImGui_ImplVulkan_Init()` return `false` and hardening `hook_vulkan.cpp` to skip ImGui rendering when init fails.

-- End of summary
