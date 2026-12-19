// Lua functions that read and change characters (players and bots) and the objects they control.
//
// Layout (Battlefront.exe, offsets found by analysis; see docs/LuaUnits.md):
//   CharacterManager*  = [base + 0x62EA50]
//     +0x18  Team*[8]            team t: member count +0x2C, Character** members +0x34
//     +0x38  int     count
//     +0x3C  Character* array    stride 0xE8
//   Character
//     +0x1C  wchar_t name[64]
//     +0x9C  int     player number (-1 for bots)
//     +0xA0  int     team
//     +0xB4  Controllable* unit  (null = dead / not spawned). vt+0x04 Kill(), vt+0x14 GetGameObject()
//   GameObject (soldier or vehicle)
//     vt+0x38 GetMatrix() -> float[16] (rows right, up, forward, position)
//     vt+0x3C SetMatrix(const float*)  (teleports, updates collision)
//     vt+0x40 GetVelocity() -> float[3]
//     vt+0x44 SetVelocity(const float*)
//     +0x08  health object: [+4] current, [+8] max, SetHealth thiscall at RVA 0xC80A0,
//            +0x20 last damage {Character* attacker, int team, ...}
//
// All memory access goes through small helpers guarded by SEH, so a wrong guess fails the call
// (returns nil) instead of crashing the game.
#include "Hooks.h"
#include "Game.h"
#include "Lua.h"
#include "Log.h"
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cmath>
#include <cstring>
#include <string>

#ifdef _MSC_VER
#define SAFE_TRY __try
#define SAFE_EXCEPT __except (EXCEPTION_EXECUTE_HANDLER)
#else // MinGW test build: no SEH keywords
#define SAFE_TRY if (true)
#define SAFE_EXCEPT else
#endif

namespace
{
    constexpr uintptr_t kRvaCharMgr   = 0x62EA50;
    constexpr uintptr_t kRvaSetHealth = 0x0C80A0;
    constexpr int       kCharStride   = 0xE8;
        constexpr float     kPi           = 3.14159265f;

    using GetObj_t   = void*  (__thiscall*)(void*);
    using Kill_t     = void   (__thiscall*)(void*);
    using GetMat_t   = float* (__thiscall*)(void*);
    using SetMat_t   = void   (__thiscall*)(void*, const float*);
    using GetVel_t   = float* (__thiscall*)(void*);
    using SetVel_t   = void   (__thiscall*)(void*, const float*);
    using SetHealth_t= void   (__thiscall*)(void*, float, bool, const float*);

    template <typename T> inline T VFn(void* obj, int byteOff)
    {
        return *reinterpret_cast<T*>(*reinterpret_cast<uintptr_t*>(obj) + byteOff);
    }

    // ---- raw access (POD only, SEH-guarded) -----------------------------------------------

    uintptr_t Mgr()
    {
        uintptr_t m = 0;
        SAFE_TRY { m = *reinterpret_cast<uintptr_t*>(Game::Base() + kRvaCharMgr); }
        SAFE_EXCEPT { m = 0; }
        return m;
    }

    int CharCount()
    {
        int n = 0;
        SAFE_TRY { const uintptr_t m = Mgr(); n = m ? *reinterpret_cast<int*>(m + 0x38) : 0; }
        SAFE_EXCEPT { n = 0; }
        return n < 0 || n > 4096 ? 0 : n;
    }

    uintptr_t Char(int i)
    {
        uintptr_t ch = 0;
        SAFE_TRY
        {
            const uintptr_t m = Mgr();
            if (m && i >= 0 && i < *reinterpret_cast<int*>(m + 0x38))
            {
                // Slots are handed out in order (0x61F530), so every index below the count is in use.
                const uintptr_t arr = *reinterpret_cast<uintptr_t*>(m + 0x3C);
                if (arr) ch = arr + static_cast<uintptr_t>(i) * kCharStride;
            }
        }
        SAFE_EXCEPT { ch = 0; }
        return ch;
    }

    void* Unit(int i)
    {
        void* u = nullptr;
        SAFE_TRY { const uintptr_t c = Char(i); u = c ? *reinterpret_cast<void**>(c + 0xB4) : nullptr; }
        SAFE_EXCEPT { u = nullptr; }
        return u;
    }

    void* Entity(int i)
    {
        void* e = nullptr;
        SAFE_TRY { void* u = Unit(i); e = u ? VFn<GetObj_t>(u, 0x14)(u) : nullptr; }
        SAFE_EXCEPT { e = nullptr; }
        return e;
    }

    // Team number of character i, or -1. Character::GetTeam (0x47B950) reads +0xA0.
    int CharTeam(int i)
    {
        int team = -1;
        SAFE_TRY { const uintptr_t c = Char(i); team = c ? *reinterpret_cast<int*>(c + 0xA0) : -1; }
        SAFE_EXCEPT { team = -1; }
        return team;
    }

    bool CharName(int i, wchar_t* out, int cap)
    {
        bool ok = false;
        SAFE_TRY
        {
            const uintptr_t c = Char(i);
            if (c)
            {
                const wchar_t* src = reinterpret_cast<const wchar_t*>(c + 0x1C);
                int k = 0;
                for (; k < cap - 1 && k < 64 && src[k]; ++k) out[k] = src[k];
                out[k] = 0;
                ok = true;
            }
        }
        SAFE_EXCEPT { ok = false; }
        return ok;
    }

    bool GetMatrix(int i, float m[16])
    {
        bool ok = false;
        SAFE_TRY
        {
            void* e = Entity(i);
            const float* src = e ? VFn<GetMat_t>(e, 0x38)(e) : nullptr;
            if (src) { memcpy(m, src, 16 * sizeof(float)); ok = true; }
        }
        SAFE_EXCEPT { ok = false; }
        return ok;
    }

    bool SetMatrix(int i, const float m[16])
    {
        bool ok = false;
        SAFE_TRY
        {
            void* e = Entity(i);
            if (e) { VFn<SetMat_t>(e, 0x3C)(e, m); ok = true; }
        }
        SAFE_EXCEPT { ok = false; }
        return ok;
    }

    bool GetVelocity(int i, float v[3])
    {
        bool ok = false;
        SAFE_TRY
        {
            void* e = Entity(i);
            const float* src = e ? VFn<GetVel_t>(e, 0x40)(e) : nullptr;
            if (src) { v[0] = src[0]; v[1] = src[1]; v[2] = src[2]; ok = true; }
        }
        SAFE_EXCEPT { ok = false; }
        return ok;
    }

    bool SetVelocity(int i, const float v[3])
    {
        bool ok = false;
        SAFE_TRY
        {
            void* e = Entity(i);
            alignas(16) float buf[4] = { v[0], v[1], v[2], 0.0f };
            if (e) { VFn<SetVel_t>(e, 0x44)(e, buf); ok = true; }
        }
        SAFE_EXCEPT { ok = false; }
        return ok;
    }

    bool GetHealth(int i, float* hp, float* maxHp)
    {
        bool ok = false;
        SAFE_TRY
        {
            uint8_t* e = static_cast<uint8_t*>(Entity(i));
            if (e)
            {
                *hp    = *reinterpret_cast<float*>(e + 8 + 4);
                *maxHp = *reinterpret_cast<float*>(e + 8 + 8);
                ok = true;
            }
        }
        SAFE_EXCEPT { ok = false; }
        return ok;
    }

    bool SetHealth(int i, float hp)
    {
        bool ok = false;
        SAFE_TRY
        {
            uint8_t* e = static_cast<uint8_t*>(Entity(i));
            if (e)
            {
                auto fn = reinterpret_cast<SetHealth_t>(Game::Base() + kRvaSetHealth);
                fn(e + 8, hp, true, nullptr);
                ok = true;
            }
        }
        SAFE_EXCEPT { ok = false; }
        return ok;
    }

    bool Kill(int i)
    {
        bool ok = false;
        SAFE_TRY
        {
            void* u = Unit(i);
            if (u) { VFn<Kill_t>(u, 0x04)(u); ok = true; }
        }
        SAFE_EXCEPT { ok = false; }
        return ok;
    }

    // ---- Lua wrappers ---------------------------------------------------------------------

    int ArgIndex(lua_State* L, int n = 1)
    {
        if (!Lua::isnumber(L, n)) return -1;
        return static_cast<int>(Lua::tonumber(L, n));
    }

    float ArgFloat(lua_State* L, int n, float def)
    {
        return Lua::isnumber(L, n) ? Lua::tonumber(L, n) : def;
    }

    int PushNumbers(lua_State* L, const float* v, int n)
    {
        for (int k = 0; k < n; ++k) Lua::pushnumber(L, v[k]);
        return n;
    }

    // SWBFE_CharCount() -> number of character slots
    int __cdecl L_CharCount(lua_State* L) { Lua::pushnumber(L, static_cast<float>(CharCount())); return 1; }

    // SWBFE_CharList([team [, aliveOnly]]) -> "0,3,5" (string of indices, "" if none)
    int __cdecl L_CharList(lua_State* L)
    {
        const int team  = Lua::isnumber(L, 1) ? static_cast<int>(Lua::tonumber(L, 1)) : -1;
        const bool alive = Lua::isnumber(L, 2) && Lua::tonumber(L, 2) != 0.0f;
        std::string out;
        const int n = CharCount();
        for (int i = 0; i < n; ++i)
        {
            if (!Char(i)) continue;
            if (team >= 0 && CharTeam(i) != team) continue;
            if (alive && !Unit(i)) continue;
            if (!out.empty()) out += ',';
            out += std::to_string(i);
        }
        Lua::pushstring(L, out.c_str());
        return 1;
    }

    // SWBFE_CharName(i) -> string or nil
    int __cdecl L_CharName(lua_State* L)
    {
        wchar_t w[65];
        if (!CharName(ArgIndex(L), w, 65)) return 0;
        char utf8[256];
        WideCharToMultiByte(CP_UTF8, 0, w, -1, utf8, sizeof(utf8), nullptr, nullptr);
        Lua::pushstring(L, utf8);
        return 1;
    }

    // SWBFE_CharTeam(i) -> team number or nil
    int __cdecl L_CharTeam(lua_State* L)
    {
        const int t = CharTeam(ArgIndex(L));
        if (t < 0) return 0;
        Lua::pushnumber(L, static_cast<float>(t));
        return 1;
    }

    // SWBFE_CharIsAlive(i) -> 1 or nil
    int __cdecl L_CharIsAlive(lua_State* L)
    {
        if (!Unit(ArgIndex(L))) return 0;
        Lua::pushnumber(L, 1.0f);
        return 1;
    }

    // SWBFE_GetPos(i) -> x, y, z
    int __cdecl L_GetPos(lua_State* L)
    {
        float m[16];
        if (!GetMatrix(ArgIndex(L), m)) return 0;
        return PushNumbers(L, m + 12, 3);
    }

    // SWBFE_SetPos(i, x, y, z) -> 1 or nil
    int __cdecl L_SetPos(lua_State* L)
    {
        const int i = ArgIndex(L);
        float m[16];
        if (!GetMatrix(i, m)) return 0;
        m[12] = ArgFloat(L, 2, m[12]);
        m[13] = ArgFloat(L, 3, m[13]);
        m[14] = ArgFloat(L, 4, m[14]);
        if (!SetMatrix(i, m)) return 0;
        Lua::pushnumber(L, 1.0f);
        return 1;
    }

    // SWBFE_GetVelocity(i) -> x, y, z
    int __cdecl L_GetVelocity(lua_State* L)
    {
        float v[3];
        if (!GetVelocity(ArgIndex(L), v)) return 0;
        return PushNumbers(L, v, 3);
    }

    // SWBFE_SetVelocity(i, x, y, z) -> 1 or nil
    int __cdecl L_SetVelocity(lua_State* L)
    {
        const int i = ArgIndex(L);
        float v[3];
        if (!GetVelocity(i, v)) return 0;
        v[0] = ArgFloat(L, 2, v[0]);
        v[1] = ArgFloat(L, 3, v[1]);
        v[2] = ArgFloat(L, 4, v[2]);
        if (!SetVelocity(i, v)) return 0;
        Lua::pushnumber(L, 1.0f);
        return 1;
    }

    // SWBFE_GetRotation(i) -> yaw, pitch (degrees, from the forward vector)
    int __cdecl L_GetRotation(lua_State* L)
    {
        float m[16];
        if (!GetMatrix(ArgIndex(L), m)) return 0;
        const float fx = m[8], fy = m[9], fz = m[10];
        const float yaw   = std::atan2(fx, fz) * 180.0f / kPi;
        const float pitch = std::atan2(fy, std::sqrt(fx * fx + fz * fz)) * 180.0f / kPi;
        Lua::pushnumber(L, yaw);
        Lua::pushnumber(L, pitch);
        return 2;
    }

    // SWBFE_SetRotation(i, yawDegrees) -> 1 or nil. Turns the object upright to face the yaw.
    int __cdecl L_SetRotation(lua_State* L)
    {
        const int i = ArgIndex(L);
        float m[16];
        if (!GetMatrix(i, m) || !Lua::isnumber(L, 2)) return 0;
        const float a = Lua::tonumber(L, 2) * kPi / 180.0f;
        const float s = std::sin(a), c = std::cos(a);
        // right = (c, 0, -s), up = (0, 1, 0), forward = (s, 0, c)
        m[0] = c;    m[1] = 0.0f; m[2]  = -s;   m[3]  = 0.0f;
        m[4] = 0.0f; m[5] = 1.0f; m[6]  = 0.0f; m[7]  = 0.0f;
        m[8] = s;    m[9] = 0.0f; m[10] = c;    m[11] = 0.0f;
        if (!SetMatrix(i, m)) return 0;
        Lua::pushnumber(L, 1.0f);
        return 1;
    }

    // SWBFE_GetMatrix(i) -> 16 numbers (right xyzw, up xyzw, forward xyzw, position xyzw)
    int __cdecl L_GetMatrix(lua_State* L)
    {
        float m[16];
        if (!GetMatrix(ArgIndex(L), m)) return 0;
        return PushNumbers(L, m, 16);
    }

    // SWBFE_SetMatrix(i, m1 .. m16) -> 1 or nil
    int __cdecl L_SetMatrix(lua_State* L)
    {
        const int i = ArgIndex(L);
        float m[16];
        if (!GetMatrix(i, m)) return 0;
        for (int k = 0; k < 16; ++k) m[k] = ArgFloat(L, 2 + k, m[k]);
        if (!SetMatrix(i, m)) return 0;
        Lua::pushnumber(L, 1.0f);
        return 1;
    }

    // SWBFE_GetHealth(i) -> health, maxHealth
    int __cdecl L_GetHealth(lua_State* L)
    {
        float hp, mx;
        if (!GetHealth(ArgIndex(L), &hp, &mx)) return 0;
        Lua::pushnumber(L, hp);
        Lua::pushnumber(L, mx);
        return 2;
    }

    // SWBFE_SetHealth(i, hp) -> 1 or nil (0 kills through the normal damage path)
    int __cdecl L_SetHealth(lua_State* L)
    {
        if (!Lua::isnumber(L, 2) || !SetHealth(ArgIndex(L), Lua::tonumber(L, 2))) return 0;
        Lua::pushnumber(L, 1.0f);
        return 1;
    }

    // SWBFE_Kill(i) -> 1 or nil (same call as ScriptCB_PlayerSuicide)
    int __cdecl L_Kill(lua_State* L)
    {
        if (!Kill(ArgIndex(L))) return 0;
        Lua::pushnumber(L, 1.0f);
        return 1;
    }
}

int Units::Count() { return CharCount(); }

void* Units::EntityOf(int index) { return Entity(index); }

void* Units::UnitOf(int index) { return Unit(index); }

int Units::IndexOfEntity(const void* entity)
{
    if (!entity) return -1;
    const int n = CharCount();
    for (int i = 0; i < n; ++i)
        if (Entity(i) == entity) return i;
    return -1;
}

int Units::IndexOf(const void* character)
{
    int idx = -1;
    SAFE_TRY
    {
        const uintptr_t m = Mgr();
        const uintptr_t c = reinterpret_cast<uintptr_t>(character);
        if (m && c)
        {
            const uintptr_t arr = *reinterpret_cast<uintptr_t*>(m + 0x3C);
            const int n = *reinterpret_cast<int*>(m + 0x38);
            if (arr && c >= arr && (c - arr) % kCharStride == 0 && static_cast<int>((c - arr) / kCharStride) < n)
                idx = static_cast<int>((c - arr) / kCharStride);
        }
    }
    SAFE_EXCEPT { idx = -1; }
    return idx;
}

bool Units::Snapshot(int i, Units::CharSnap* out)
{
    bool ok = false;
    SAFE_TRY
    {
        const uintptr_t c = Char(i);
        if (c)
        {
            out->team = *reinterpret_cast<int*>(c + 0xA0);
            out->alive = 0; out->hp = out->maxHp = 0.0f; out->attacker = -1;
            out->pos[0] = out->pos[1] = out->pos[2] = 0.0f;
            uint8_t* e = static_cast<uint8_t*>(Entity(i));
            if (e)
            {
                out->hp    = *reinterpret_cast<float*>(e + 8 + 4);
                out->maxHp = *reinterpret_cast<float*>(e + 8 + 8);
                out->alive = out->hp > 0.0f;
                const float* m = VFn<GetMat_t>(e, 0x38)(e);
                if (m) { out->pos[0] = m[12]; out->pos[1] = m[13]; out->pos[2] = m[14]; }
                out->attacker = Units::IndexOf(*reinterpret_cast<void**>(e + 8 + 0x20));
            }
            ok = true;
        }
    }
    SAFE_EXCEPT { ok = false; }
    return ok;
}

void Units::Register(lua_State* L)
{
    Lua::Register(L, "SWBFE_CharCount",   L_CharCount);
    Lua::Register(L, "SWBFE_CharList",    L_CharList);
    Lua::Register(L, "SWBFE_CharName",    L_CharName);
    Lua::Register(L, "SWBFE_CharTeam",    L_CharTeam);
    Lua::Register(L, "SWBFE_CharIsAlive", L_CharIsAlive);
    Lua::Register(L, "SWBFE_GetPos",      L_GetPos);
    Lua::Register(L, "SWBFE_SetPos",      L_SetPos);
    Lua::Register(L, "SWBFE_GetVelocity", L_GetVelocity);
    Lua::Register(L, "SWBFE_SetVelocity", L_SetVelocity);
    Lua::Register(L, "SWBFE_GetRotation", L_GetRotation);
    Lua::Register(L, "SWBFE_SetRotation", L_SetRotation);
    Lua::Register(L, "SWBFE_GetMatrix",   L_GetMatrix);
    Lua::Register(L, "SWBFE_SetMatrix",   L_SetMatrix);
    Lua::Register(L, "SWBFE_GetHealth",   L_GetHealth);
    Lua::Register(L, "SWBFE_SetHealth",   L_SetHealth);
    Lua::Register(L, "SWBFE_Kill",        L_Kill);
}
