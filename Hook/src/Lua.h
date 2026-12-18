#pragma once
#include <cstddef>

// Minimal binding to the Lua 4.0.1 runtime embedded in Battlefront.exe.
// All functions are the game's own, called through pointers resolved in Lua::Resolve().
struct lua_State;
typedef int (__cdecl* lua_CFunction)(lua_State* L);

namespace Lua
{
    using gettop_t      = int         (__cdecl*)(lua_State*);
    using settop_t      = void        (__cdecl*)(lua_State*, int);
    using tostring_t    = const char* (__cdecl*)(lua_State*, int);
    using tonumber_t    = float       (__cdecl*)(lua_State*, int);
    using isnumber_t    = int         (__cdecl*)(lua_State*, int);
    using pushnumber_t  = void        (__cdecl*)(lua_State*, float);
    using pushstring_t  = void        (__cdecl*)(lua_State*, const char*);
    using pushcclosure_t= void        (__cdecl*)(lua_State*, lua_CFunction, int);
    using setglobal_t   = void        (__cdecl*)(lua_State*, const char*);
    using getglobal_t   = void        (__cdecl*)(lua_State*, const char*);
    using dobuffer_t    = int         (__cdecl*)(lua_State*, const char*, size_t, const char*);
    using error_t       = void        (__cdecl*)(lua_State*, const char*);

    extern gettop_t       gettop;
    extern settop_t       settop;
    extern tostring_t     tostring;
    extern tonumber_t     tonumber;
    extern isnumber_t     isnumber;
    extern pushnumber_t   pushnumber;
    extern pushstring_t   pushstring;
    extern pushcclosure_t pushcclosure;
    extern setglobal_t    setglobal;
    extern getglobal_t    getglobal;
    extern dobuffer_t     dobuffer_raw;
    // lua_dobuffer, plus a crash-log breadcrumb (chunk name and the start of the code).
    int dobuffer(lua_State* L, const char* buf, size_t size, const char* name);
    extern error_t        error;

    void Resolve();

    // lua_register(L, name, fn) -- a macro in Lua 4.
    inline void Register(lua_State* L, const char* name, lua_CFunction fn)
    {
        pushcclosure(L, fn, 0);
        setglobal(L, name);
    }
}
