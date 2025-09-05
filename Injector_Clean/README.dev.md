Injector — developer notes

Quick setup
- Install recommended VS Code extensions from `.vscode/extensions.json`.
- Open the workspace in VS Code; CMake Tools will auto-configure (if Ninja installed).
- Ensure `cmake` and `ninja` are installed and on `PATH`.

Generating compile_commands.json
- CMake in `build_injector` will create `compile_commands.json` when configured. If you have another build directory, create a symlink at the repo root:

PowerShell:
```
New-Item -ItemType SymbolicLink -Path compile_commands.json -Target build_injector/compile_commands.json
```

Notes
- Keep sensitive data out of the workspace when using cloud-based assistants like Copilot.
- If you prefer `clangd`, install the `clangd` binary and the extension; it will use `compile_commands.json`.
