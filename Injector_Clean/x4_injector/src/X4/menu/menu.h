#pragma once

#include <Windows.h>
#include <string>
#include <vector>
#include <memory>

#include "Addons/TextEditor.h"
#include "../../safe_injection/SafeInjectionBridge_simple.h"

namespace Menu
{
    inline enum Mode
    {
        None = 0,
        LuaExecutor,
        TableViewer,
        SafeInjection,
        DebugConsole
    } mode;

    enum class LuaType
    {
        unknown = -1,
        nil = 0,
        boolean,
        lightuserdata,
        number,
        string,
        table,
        function,
        userdata,
        thread,
        cdata
    };

    struct LuaTableEntry
    {
        std::string key;
        std::string typeString;
        LuaType luaType;
        void* address;
        bool isExpandedTable;
    };

    struct LuaTable
    {
        std::string parentTable;
        std::string name;
        std::vector<LuaTableEntry> entries;
    };

    void InitializeContext(HWND hwnd);
    void Render( );
    bool HandleWindowResize();
    void ParseTable(const std::string& text, bool isGlobalTable);
    
    // Safe Injection functions
    void InitializeSafeInjection();
    void ShutdownSafeInjection();
    void RenderSafeInjectionPanel();
    bool IsSafeInjectionConnected();
    
    // Debug Console functions
    void InitializeDebugConsole();
    void ShutdownDebugConsole();
    void RenderDebugConsolePanel();

    inline bool bShowMenu = false;
    inline bool updateConsole = false;
    inline bool autoExectute = false;
    inline int currentSize = 0;
    inline TextEditor editor;
    inline TextEditor console;
    inline float gameWidth;
    inline float gameHeight;
    inline float menuWidth;
    inline float menuHeight;
    inline float buttonHeight;
    inline bool isTableView;
    inline std::vector<LuaTable> luaTables;
    inline bool processTable = true;
    
    // Safe Injection Bridge
    inline std::unique_ptr<SafeInjection::SafeInjectionBridge> safeInjectionBridge;
    
} // namespace Menu
