# Scripts

This folder contains helper scripts for validating generated CMake/MSBuild artifacts.

verify_vcpkg_paths.ps1
- Purpose: scan generated `.vcxproj` files for `vcpkg_installed` references and fail
  when problematic relative library paths are present (helps catch linker misconfigurations).
- Usage (local developer):

```powershell
# From the repository root
.\scripts\verify_vcpkg_paths.ps1 -RepoRoot (Get-Location).Path -BuildDir "Phase2/engine/build" -InstalledDir "C:/path/to/vcpkg_installed" -FailOnRelativeLibs
```

- Usage (CI): the GitHub Actions workflow runs the script automatically; optionally
  set a repository secret `VCPKG_INSTALLED_DIR` containing the absolute installed tree
  path so CI checks for consistent absolute references.

Notes:
- The script is conservative and intended as a fast check to avoid subtle linker failures
  caused by generated projects referencing a non-existent relative `vcpkg_installed` tree.
- If your build layout differs, adjust the `-BuildDir` argument accordingly or use the
  workflow dispatch inputs in the GitHub Actions UI.

## Quick start in VS Code

- Use the task "CMake: Build (Debug)" to configure and build into `Phase2/build/debug`.
- Run the task "Link compile_commands.json (Debug)" once to create a symlink at the repo root for IntelliSense.
- Launch "CMake: Debug current target" to run the selected CMake target (set via the CMake Tools status bar).

vcpkg: install zlib (manual)

If you have `vcpkg` checked out at the repo root or under `Phase2/vcpkg`, you can install `zlib` for the Phase2 tree with:

PowerShell (repo-root vcpkg):
```
.\vcpkg\vcpkg.exe install zlib:x64-windows --triplet x64-windows
```

PowerShell (Phase2/vcpkg):
```
.\Phase2\vcpkg\vcpkg.exe install zlib:x64-windows --triplet x64-windows
```

After installing, re-run the CMake configure task or run the VS Code task "CMake: Build (Debug)" to include the `engine` target.
