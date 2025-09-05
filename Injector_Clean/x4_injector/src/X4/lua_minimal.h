#pragma once

#include <string>
#include <Windows.h>
#include "defs.h"

typedef int (*__lua_gettop)(void* L);
extern __lua_gettop _lua_gettop;

typedef void (*__lua_settop)(void* L, int idx);
extern __lua_settop _lua_settop;

typedef void* (*__lua_newthread)(void* L);
extern __lua_newthread _lua_newthread;

typedef int (*__luaL_loadstring)(void* L, const char* s);
extern __luaL_loadstring _luaL_loadstring;

typedef int (*__lua_pcall)(void* L, int nargs, int nresults, int errfunc);
extern __lua_pcall _lua_pcall;

typedef int (*__lua_getfield)(void* L, int idx, const char* k);
extern __lua_getfield _lua_getfield;

typedef void (*__luaL_register)(void* L, const char* libname, void* l);
extern __luaL_register _luaL_register;

typedef const char* (*__lua_tolstring)(void* L, int idx, size_t* len);
extern __lua_tolstring _lua_tolstring;

typedef const char* (*__lua_tostring)(void* L, int idx);
extern __lua_tostring _lua_tostring;

typedef double (*__lua_tonumber)(void* L, int idx);
extern __lua_tonumber _lua_tonumber;

typedef int (*__lua_pushboolean)(void* L, int b);
extern __lua_pushboolean _lua_pushboolean;

typedef int (*__lua_pushnil)(void* L);
extern __lua_pushnil _lua_pushnil;

typedef int (*__lua_newtable)(void* L);
extern __lua_newtable _lua_newtable;

typedef int (*__lua_settable)(void* L, int idx);
extern __lua_settable _lua_settable;

typedef int (*__lua_isstring)(void* L, int idx);
extern __lua_isstring _lua_isstring;

typedef int (*__lua_isnumber)(void* L, int idx);
extern __lua_isnumber _lua_isnumber;

typedef void (*__lua_pushcclosure)(void* L, void* fn, int n);
extern __lua_pushcclosure _lua_pushcclosure;

typedef void (*__lua_setfield)(void* L, int idx, const char* k);
extern __lua_setfield _lua_setfield;

typedef void (*__lua_pushvalue)(void* L, int idx);
extern __lua_pushvalue _lua_pushvalue;

typedef int (*__lua_type)(void* L, int idx);
extern __lua_type _lua_type;

typedef void (*__lua_pushstring)(void* L, const char* s);
extern __lua_pushstring _lua_pushstring;

typedef void (*__lua_gettable)(void* L, int idx);
extern __lua_gettable _lua_gettable;

namespace Lua
{
    static int LuaPrintToConsole(void* L);
    bool HookGame();
    void SetupFunctionPointers(HMODULE luaDLL);
    void DefineLuaFunctions();

    inline std::string code;
    inline std::string currentTableData;
    extern void* widget_luastate;
}