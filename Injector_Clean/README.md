# LuaExecutor Clean Workspace

This workspace was exported by tools/export_clean_workspace.ps1 and contains only the files needed to build LuaExecutor.asi.

## Structure
- X4_LuaExecutor-main/
  - CMakeLists.txt
  - src/
  - vcpkg_installed/ (optional, copied if found)

## Build
`pwsh
cd .\X4_LuaExecutor-main
mkdir build; cd build
cmake .. -A x64
cmake --build . --config Release --target LuaExecutor
`

Output: uild/Release/LuaExecutor.asi
