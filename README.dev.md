Injector — developer notes

Quick setup (VS 2022 generator)
- Install recommended VS Code extensions from `.vscode/extensions.json`.
- Open the workspace in VS Code. We configure Phase2 with the Visual Studio 2022 generator.
- Ensure `cmake` is installed. Visual Studio Build Tools 2022 provides the MSVC toolchain.

Generating compile_commands.json (optional)
- The Visual Studio generator does not emit `compile_commands.json` by default. If you prefer clangd or compile-commands-based IntelliSense, you can:
	- Switch to Ninja in settings or use our task to configure with Ninja, or
	- Run the task "Link compile_commands.json (Debug)" after generating compile commands via a single-config build.

Notes
- Keep sensitive data out of the workspace when using cloud-based assistants like Copilot.
- If you prefer `clangd`, install the `clangd` binary and the extension; it will use `compile_commands.json`.

VS Code tasks
- Build: "CMake: Build (Debug)" builds into `Phase2/build/vs2022`.
- Tests: "CMake: Test (Debug)" runs any CTest tests.
- Debug: use "CMake: Debug current target" or the explicit "Debug symbol_probe (Debug)" configuration.

Ninja / compile_commands workflow
- If you'd rather use `clangd` or Ninja-based builds and generate `compile_commands.json`, use the tasks:
	- "CMake: Configure (Debug)" (Ninja) -> builds into `Phase2/build/debug` and exports `compile_commands.json`.
	- "CMake: Build (Debug)" (Ninja) -> builds the project.
	- "Link compile_commands.json (Debug)" -> creates `compile_commands.json` symlink at repo root for tools like `clangd`.

vcpkg note
- To build the `engine` target you need `zlib` in the Phase2 vcpkg tree. You can install it via the task "vcpkg: install zlib (Phase2)" (requires `vcpkg` present at repo root or in `Phase2/vcpkg`). Alternatively run the commands below manually.
