#include <filesystem>
#include <format>
#include <sstream>
#include "imgui.h"
#include "imgui_impl_win32.h"

#include "menu_minimal.h"
#include "../../utils/utils.h"
#include "../lua_minimal.h"

namespace Menu
{
    LuaType GetLuaType(const std::string &type)
    {
        if (type == "nil")
            return LuaType::nil;
        if (type == "boolean")
            return LuaType::boolean;
        if (type == "lightuserdata")
            return LuaType::lightuserdata;
        if (type == "number")
            return LuaType::number;
        if (type == "string")
            return LuaType::string;
        if (type == "table")
            return LuaType::table;
        if (type == "function")
            return LuaType::function;
        if (type == "userdata")
            return LuaType::userdata;
        if (type == "thread")
            return LuaType::thread;
        if (type == "cdata")
            return LuaType::cdata;

        return LuaType::unknown;
    }

    void ParseTable(const std::string &text, bool isGlobalTable)
    {
        // Minimal implementation - just stub for now
    }

    void InitializeContext(HWND hwnd)
    {
        // Minimal implementation - just stub for now  
    }

    void Render()
    {
        if (!bShowMenu)
            return;

        // Simple minimal menu
        ImGui::Begin("LuaExecutor (Minimal)", &bShowMenu);
        ImGui::Text("Minimal LuaExecutor - Based on working 08/28 version");
        ImGui::Text("This is a simplified version without advanced features");
        if (ImGui::Button("Close")) {
            bShowMenu = false;
        }
        ImGui::End();
    }

    bool HandleWindowResize()
    {
        return true; // Minimal implementation
    }

} // namespace Menu