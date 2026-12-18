#include "Lua.h"
#include "Hooks.h"
#include "Game.h"

namespace Lua
{
    gettop_t       gettop;
    settop_t       settop;
    tostring_t     tostring;
    tonumber_t     tonumber;
    isnumber_t     isnumber;
    pushnumber_t   pushnumber;
    pushstring_t   pushstring;
    pushcclosure_t pushcclosure;
    setglobal_t    setglobal;
    getglobal_t    getglobal;
    dobuffer_t     dobuffer_raw;
    error_t        error;
}

void Lua::Resolve()
{
    using namespace Game;
    gettop       = Addr<gettop_t>(Rva::lua_gettop);
    settop       = Addr<settop_t>(Rva::lua_settop);
    tostring     = Addr<tostring_t>(Rva::lua_tostring);
    tonumber     = Addr<tonumber_t>(Rva::lua_tonumber);
    isnumber     = Addr<isnumber_t>(Rva::lua_isnumber);
    pushnumber   = Addr<pushnumber_t>(Rva::lua_pushnumber);
    pushstring   = Addr<pushstring_t>(Rva::lua_pushstring);
    pushcclosure = Addr<pushcclosure_t>(Rva::lua_pushcclosure);
    setglobal    = Addr<setglobal_t>(Rva::lua_setglobal);
    getglobal    = Addr<getglobal_t>(Rva::lua_getglobal);
    dobuffer_raw = Addr<dobuffer_t>(Rva::lua_dobuffer);
    error        = Addr<error_t>(Rva::lua_error);
}

int Lua::dobuffer(lua_State* L, const char* buf, size_t size, const char* name)
{
    Crash::Breadcrumb("lua", name, buf, size);
    Crash::EnterLua();
    const int rc = dobuffer_raw(L, buf, size, name);
    Crash::LeaveLua();
    return rc;
}
