#include "lua.h"

#include <iostream>
#include <fstream>
#include <filesystem>
#include <psapi.h>

#include "MinHook.h"
#include "defs.h"
#include "../utils/mem.h"

namespace Lua
{
    struct LuaEngine
    {
        void* vTable;
        void* luaState;
        char* luaString; // Used to find the correct state via unique string
    };

    void doLuaExector(void *L)
    {
        if (_luaL_loadstring(widget_luastate, code.c_str()) == LUA_OK)
        {
            if (code.find("PrintTable") != std::string::npos)
                Menu::console.SetText("");
            if (Menu::autoExectute)
                Menu::console.SetText("");;

            code.clear();
            if (_lua_pcall(widget_luastate, 0, LUA_MULTRET, 0) != LUA_OK)
            {
                Menu::console.SetText(_lua_tolstring(widget_luastate, -1, 0));
            }
        }
        else
        {
            code.clear();
            Menu::console.SetText(_lua_tolstring(widget_luastate, -1, 0));
        }
    }

    void doTableViewer(void* L)
    {
        // Simplified table viewer without external dependencies
        if (widget_luastate) {
            Menu::console.SetText("Table viewer initialized");
        }
    }

    LuaEngine* (*orig_LuaInitialize)(LuaEngine* pThis, int a2);
    LuaEngine* hook_LuaInitialize(LuaEngine* pThis, int a2)
    {
        LuaEngine* result = orig_LuaInitialize(pThis, a2);

        if (widget_luastate == nullptr)
        {
            widget_luastate = pThis->luaState;
            printf("Found widget lua_state: %p\n", widget_luastate);
            
            DefineLuaFunctions();
            
            // AI Engine removed - using stub implementation
            printf("[AI Engine] Stub initialized\n");
        }

        return result;
    }

    int (*orig_LuaGettop)(void* L);
    int hook_LuaGettop(void* L)
    {
        int result = orig_LuaGettop(L);
        if (widget_luastate == L)
        {
            // AI Engine tick removed - using stub
        }
        return result;
    }

    void DefineLuaFunctions() 
    {
        // Basic Lua functionality without AI engine dependencies
        if (widget_luastate) {
            printf("Lua functions initialized\n");
        }
    }

    bool HookGame()
    {
        MODULEINFO info;
        BOOL result = GetModuleInformation(GetCurrentProcess(), GetModuleHandle(nullptr), &info, sizeof(info));

        if (!result)
        {
            printf("Failed to get module info for X4, Lua Executor will not work\n");
            return false;
        }

        uintptr_t LuaInitialize_Address = (uintptr_t)scan_idastyle(info.lpBaseOfDll, info.SizeOfImage, "48 89 5C 24 ? 57 48 83 EC 50 48 8B F9 48 8D 05");
        if (LuaInitialize_Address)
        {
            if (MH_CreateHook((void*)LuaInitialize_Address, (void*)hook_LuaInitialize, (void**)&orig_LuaInitialize) != MH_OK)
                return false;
            if (MH_EnableHook((void*)LuaInitialize_Address) != MH_OK)
                return false;
            printf("Hooked LuaInitialize_Address\n");
        }

        HMODULE luaDLL = GetModuleHandleA("lua51_64.dll");
        if (luaDLL)
        {
            uintptr_t luaGettop_Address = (uintptr_t)GetProcAddress(luaDLL, "lua_gettop");
            if (luaGettop_Address)
            {
                if (MH_CreateHook((void*)luaGettop_Address, (void*)hook_LuaGettop, (void**)&orig_LuaGettop) != MH_OK)
                    return false;
                if (MH_EnableHook((void*)luaGettop_Address) != MH_OK)
                    return false;
                printf("Hooked lua_gettop\n");
            }

            SetupFunctionPointers(luaDLL);
        }

        return true;
    }

    static void SetupFunctionPointers(HMODULE luaDLL)
    {
        _lua_gettop = (__lua_gettop)GetProcAddress(luaDLL, "lua_gettop");
        _lua_settop = (__lua_settop)GetProcAddress(luaDLL, "lua_settop");
        _lua_newthread = (__lua_newthread)GetProcAddress(luaDLL, "lua_newthread");
        _luaL_loadstring = (__luaL_loadstring)GetProcAddress(luaDLL, "luaL_loadstring");
        _lua_pcall = (__lua_pcall)GetProcAddress(luaDLL, "lua_pcall");
        _lua_getfield = (__lua_getfield)GetProcAddress(luaDLL, "lua_getfield");
        _luaL_register = (__luaL_register)GetProcAddress(luaDLL, "luaL_register");
        _lua_tolstring = (__lua_tolstring)GetProcAddress(luaDLL, "lua_tolstring");
        _lua_tostring = (__lua_tostring)GetProcAddress(luaDLL, "lua_tostring");
        
        printf("Lua function pointers setup complete\n");
    }
}