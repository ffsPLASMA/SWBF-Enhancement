// Character and world properties for Lua: team bonuses, soldier scale, damage multipliers,
// friendly-fire factor and gravity. Addresses and findings: docs/LuaParameters.md, docs/LuaProps.md.
//
// * Bonuses   -- one uint32 bit mask per team at RVA 0x58A2FC + team*4 (the Galactic Conquest bonus
//                bits). ActivateBonus names found so far: medical_supplies, hero, reserves, sabotage,
//                sneak_attack, training (bits 2 and 4 unknown); SWBFE_SetBonus sets any bit and
//                keeps the team's other bonuses (ScriptCB_MetagameSetBonus clears them).
// * Scale     -- per soldier CLASS (all soldiers of one class share it), the way the "Jub Jub" easter
//                egg shrinks everyone to 0.6. EntitySoldier (0xB50 bytes) keeps its class at +0x830;
//                EntitySoldierClass has the model at +0x1AF8 and the scale at +0x1BD4. Every frame the
//                soldier's update (EntitySoldier vtable 0x816620 slot 3, 0x513690) re-applies the scale to
//                the model's "bone_root" bone when it is not 1, so the change is visual only. SWBFE writes
//                the class scale, calls Model::SetBoneScale (0x708640) directly so going back to 1 works,
//                and updates the animation-speed scale of the soldiers' render objects (+0xA70 -> +0x1FEC).
// * Damage    -- Health::ApplyDamage (RVA 0xC71A0) is hooked. Its "scale" argument is multiplied by
//                the attacker's "dealt" and the victim's "taken" multiplier.
// * Team dmg  -- float at RVA 0x477C64 (1.0): the game's own friendly-fire damage factor.
// * Spawn     -- the same calls the game's "supplies" bonus uses to drop power-ups at command posts
//                (0x5F1EF7): FindEntityClass(hash) (0x4CCE30, list at 0x8DE55C, class+0x18 = hash), check
//                the entity pool is not full (0x9AC0B8), then class->vtbl[2](&desc) creates the object and
//                object->vtbl[4]() activates it. desc = 4x4 matrix + {0, -1}. Class names are hashed with
//                FNV-1a over (c | 0x20) (0x7008F0). Only classes loaded for the current map exist.
// * Gravity   -- the constants -9.8 (RVA 0x414520) and +9.8 (RVA 0x414514) in .rdata, read by the
//                soldier, ordnance and physics code. Written with VirtualProtect.
#include "Hooks.h"
#include "Game.h"
#include "Lua.h"
#include "Log.h"
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cctype>
#include <cmath>
#include <cstring>
#include <vector>

#ifdef _MSC_VER
#define SAFE_TRY __try
#define SAFE_EXCEPT __except (EXCEPTION_EXECUTE_HANDLER)
#else // MinGW test build: no SEH keywords
#define SAFE_TRY if (true)
#define SAFE_EXCEPT else
#endif

namespace
{
    constexpr int       kMaxTeam           = 7;

    // ---------------------------------------------------------------- bonuses
    struct BonusName { const char* name; uint32_t bit; };
    const BonusName kBonusNames[] = {
        { "regeneration", 0x01 }, { "medical", 0x01 }, { "medicalsupplies", 0x01 },
        { "supplies", 0x02 },        // name unknown; drops ammo/health power-ups at the team's CPs every 10 s
        { "sensorjam", 0x04 }, { "sensor", 0x04 },
        { "hero", 0x08 },
        { "reinforcements", 0x10 }, { "reserves", 0x10 },
        { "sabotage", 0x20 },
        { "sneakattack", 0x40 }, { "sneak", 0x40 },
        { "advancedtraining", 0x80 }, { "training", 0x80 },
    };

    uint32_t* BonusMask(int team)
    {
        if (team < 0 || team > kMaxTeam) return nullptr;
        return reinterpret_cast<uint32_t*>(Game::Base() + Game::Rva::BonusMasks + team * 4);
    }

    // Name ("Regeneration", "sensor_jam", ...) or a bit value -> bit, 0 if unknown.
    uint32_t BonusArg(lua_State* L, int n)
    {
        if (Lua::isnumber(L, n)) return static_cast<uint32_t>(Lua::tonumber(L, n));
        const char* s = Lua::tostring(L, n);
        if (!s) return 0;
        char low[32]; size_t k = 0;
        for (; *s && k + 1 < sizeof(low); ++s)
            if (*s != '_' && *s != ' ' && *s != '-') low[k++] = static_cast<char>(tolower(static_cast<unsigned char>(*s)));
        low[k] = 0;
        for (const BonusName& b : kBonusNames)
            if (strcmp(low, b.name) == 0) return b.bit;
        return 0;
    }

    uint32_t ReadMask(int team, bool* ok)
    {
        uint32_t v = 0; *ok = false;
        SAFE_TRY { if (uint32_t* m = BonusMask(team)) { v = *m; *ok = true; } }
        SAFE_EXCEPT {}
        return v;
    }

    bool WriteMask(int team, uint32_t v)
    {
        bool ok = false;
        SAFE_TRY { if (uint32_t* m = BonusMask(team)) { *m = v; ok = true; } }
        SAFE_EXCEPT {}
        return ok;
    }

    // SWBFE_SetBonus(team, bonus [, on]) -> 1 or nil. bonus = name or bit; on defaults to 1.
    int __cdecl L_SetBonus(lua_State* L)
    {
        const int team = Lua::isnumber(L, 1) ? static_cast<int>(Lua::tonumber(L, 1)) : -1;
        const uint32_t bit = BonusArg(L, 2);
        const bool on = !Lua::isnumber(L, 3) || Lua::tonumber(L, 3) != 0.0f;
        bool ok = false;
        uint32_t m = ReadMask(team, &ok);
        if (!ok || !bit) return 0;
        m = on ? (m | bit) : (m & ~bit);
        if (!WriteMask(team, m)) return 0;
        Lua::pushnumber(L, 1);
        return 1;
    }

    // SWBFE_HasBonus(team, bonus) -> 1 or nil
    int __cdecl L_HasBonus(lua_State* L)
    {
        const int team = Lua::isnumber(L, 1) ? static_cast<int>(Lua::tonumber(L, 1)) : -1;
        const uint32_t bit = BonusArg(L, 2);
        bool ok = false;
        const uint32_t m = ReadMask(team, &ok);
        if (!ok || !bit || (m & bit) != bit) return 0;
        Lua::pushnumber(L, 1);
        return 1;
    }

    // SWBFE_GetBonusMask(team) -> number or nil
    int __cdecl L_GetBonusMask(lua_State* L)
    {
        const int team = Lua::isnumber(L, 1) ? static_cast<int>(Lua::tonumber(L, 1)) : -1;
        bool ok = false;
        const uint32_t m = ReadMask(team, &ok);
        if (!ok) return 0;
        Lua::pushnumber(L, static_cast<float>(m));
        return 1;
    }

    // SWBFE_SetBonusMask(team, mask) -> 1 or nil
    int __cdecl L_SetBonusMask(lua_State* L)
    {
        const int team = Lua::isnumber(L, 1) ? static_cast<int>(Lua::tonumber(L, 1)) : -1;
        if (!Lua::isnumber(L, 2)) return 0;
        if (!WriteMask(team, static_cast<uint32_t>(Lua::tonumber(L, 2)) & 0xFF)) return 0;
        Lua::pushnumber(L, 1);
        return 1;
    }

    // ---------------------------------------------------------------- scale
    constexpr uintptr_t kSoldierUnitOffset = 0x250;    // soldier: Controllable = entity + 0x250
    constexpr uintptr_t kSoldierClassPtr   = 0x830;    // EntitySoldier -> EntitySoldierClass*
    constexpr uintptr_t kSoldierRenderObj  = 0xA70;    // EntitySoldier -> per-soldier animation object
    constexpr uintptr_t kRenderOwner       = 0x98;     //   -> owning EntitySoldier
    constexpr uintptr_t kRenderAnimScale   = 0x1FEC;   //   -> scale used to pick walk/run animations
    constexpr uintptr_t kClassModel        = 0x1AF8;
    constexpr uintptr_t kClassScale        = 0x1BD4;
    constexpr uint32_t  kRvaModelMgr       = 0x62E380;   // [0xA2E380] (0x4CA820), default "human" skeleton at +0x18
    constexpr uint32_t  kBoneRootHash      = 0x16E27226; // "bone_root", as the game hashes it (0x513FA9)

    using SetBoneScale_t = void(__fastcall*)(void* model, void* edx, uint32_t boneHash, float scale);

    // Soldier entity of character i, or 0 if not on foot.
    uintptr_t SoldierOf(int i)
    {
        const uintptr_t e = reinterpret_cast<uintptr_t>(Units::EntityOf(i));
        const uintptr_t u = reinterpret_cast<uintptr_t>(Units::UnitOf(i));
        return (e && u - e == kSoldierUnitOffset) ? e : 0;
    }

    // Class of a soldier, checked by its vtable so a wrong offset never writes anywhere.
    uintptr_t ClassOf(uintptr_t soldier)
    {
        uintptr_t c = 0;
        SAFE_TRY
        {
            c = *reinterpret_cast<uintptr_t*>(soldier + kSoldierClassPtr);
            if (c && *reinterpret_cast<uintptr_t*>(c) != Game::Base() + Game::Rva::SoldierClassVtbl) c = 0;
        }
        SAFE_EXCEPT { c = 0; }
        return c;
    }

    bool g_boneScaleOk = false;   // signature of Model::SetBoneScale matched

    bool ApplyClassScale(uintptr_t cls, float s)
    {
        bool ok = false;
        SAFE_TRY
        {
            *reinterpret_cast<float*>(cls + kClassScale) = s;
            void* model = *reinterpret_cast<void**>(cls + kClassModel);
            // +0x1AF8 is the class's animation skeleton. Most soldier classes share the default
            // human skeleton ([[0xA2E380]+0x18]); the game's per-frame code (0x513F74..0x513F82) only
            // re-applies the class scale for classes with their own skeleton (e.g. Jub Jub's Jawa).
            // Scaling the shared skeleton here is what makes ordinary soldiers change size, and it
            // changes every class that uses that skeleton.
            if (model && g_boneScaleOk)
                Game::Addr<SetBoneScale_t>(Game::Rva::ModelSetBoneScale)(model, nullptr, kBoneRootHash, s);
            ok = true;
        }
        SAFE_EXCEPT { ok = false; }
        if (!ok) return false;

        // Soldiers already alive keep the animation scale they were created with; update them too.
        const int n = Units::Count();
        for (int k = 0; k < n; ++k)
        {
            const uintptr_t e = SoldierOf(k);
            if (!e || ClassOf(e) != cls) continue;
            SAFE_TRY
            {
                const uintptr_t r = *reinterpret_cast<uintptr_t*>(e + kSoldierRenderObj);
                if (r && *reinterpret_cast<uintptr_t*>(r + kRenderOwner) == e)
                    *reinterpret_cast<float*>(r + kRenderAnimScale) = s;
            }
            SAFE_EXCEPT {}
        }
        return true;
    }

    int ArgIndex(lua_State* L) { return Lua::isnumber(L, 1) ? static_cast<int>(Lua::tonumber(L, 1)) : -1; }

    // SWBFE_GetScale(i) -> scale of character i's soldier class, or nil
    int __cdecl L_GetScale(lua_State* L)
    {
        const uintptr_t e = SoldierOf(ArgIndex(L));
        const uintptr_t c = e ? ClassOf(e) : 0;
        if (!c) return 0;
        float v = 0; bool ok = false;
        SAFE_TRY { v = *reinterpret_cast<float*>(c + kClassScale); ok = true; }
        SAFE_EXCEPT {}
        if (!ok) return 0;
        Lua::pushnumber(L, v);
        return 1;
    }

    // SWBFE_SetScale(i, s) -> 1 or nil. Scales every soldier of character i's class.
    int __cdecl L_SetScale(lua_State* L)
    {
        if (!Lua::isnumber(L, 2)) return 0;
        float s = Lua::tonumber(L, 2);
        if (!(s >= 0.1f)) s = 0.1f;
        if (s > 10.0f) s = 10.0f;
        const uintptr_t e = SoldierOf(ArgIndex(L));
        const uintptr_t c = e ? ClassOf(e) : 0;
        if (!c || !ApplyClassScale(c, s)) return 0;
        Lua::pushnumber(L, 1);
        return 1;
    }

    // SWBFE_SetScaleAll(s) -> number of classes changed. Every soldier class with someone on foot.
    int __cdecl L_SetScaleAll(lua_State* L)
    {
        if (!Lua::isnumber(L, 1)) return 0;
        float s = Lua::tonumber(L, 1);
        if (!(s >= 0.1f)) s = 0.1f;
        if (s > 10.0f) s = 10.0f;
        std::vector<uintptr_t> done;
        const int n = Units::Count();
        for (int k = 0; k < n; ++k)
        {
            const uintptr_t e = SoldierOf(k);
            const uintptr_t c = e ? ClassOf(e) : 0;
            if (!c) continue;
            bool seen = false;
            for (uintptr_t d : done) if (d == c) seen = true;
            if (seen) continue;
            if (ApplyClassScale(c, s)) done.push_back(c);
        }
        Lua::pushnumber(L, static_cast<float>(done.size()));
        return 1;
    }


    // ---------------------------------------------------------------- damage
    // Per character slot. Character slots are reused for the whole match, so index-based is fine;
    // the arrays grow on demand and default to 1.
    std::vector<float> g_dealt, g_taken;
    bool g_anyMultiplier = false;

    float Get(const std::vector<float>& v, int i) { return (i >= 0 && i < static_cast<int>(v.size())) ? v[i] : 1.0f; }

    void Set(std::vector<float>& v, int i, float m)
    {
        if (i < 0 || i >= 4096) return;
        if (i >= static_cast<int>(v.size())) v.resize(i + 1, 1.0f);
        v[i] = m;
        g_anyMultiplier = false;
        for (float f : g_dealt) if (f != 1.0f) g_anyMultiplier = true;
        for (float f : g_taken) if (f != 1.0f) g_anyMultiplier = true;
    }

    using ApplyDamage_t = void(__fastcall*)(void* health, void* edx, void* desc, int flags, float scale, void* a4, void* a5);
    ApplyDamage_t oApplyDamage = nullptr;

    void* ReadAttacker(void* desc)
    {
        void* c = nullptr;
        SAFE_TRY { c = desc ? *reinterpret_cast<void**>(desc) : nullptr; }
        SAFE_EXCEPT { c = nullptr; }
        return c;
    }

    void __fastcall Hk_ApplyDamage(void* health, void* edx, void* desc, int flags, float scale, void* a4, void* a5)
    {
        if (g_anyMultiplier && health)
        {
            const int victim   = Units::IndexOfEntity(static_cast<char*>(health) - 8);
            void* atk          = ReadAttacker(desc);
            const int attacker = atk ? Units::IndexOf(atk) : -1;
            scale *= Get(g_taken, victim) * Get(g_dealt, attacker);
        }
        oApplyDamage(health, edx, desc, flags, scale, a4, a5);
    }

    // SWBFE_SetDamageTaken(i, m) / SWBFE_SetDamageDealt(i, m) -> 1 or nil
    int SetMult(lua_State* L, std::vector<float>& v)
    {
        if (!oApplyDamage) return 0;
        const int i = ArgIndex(L);
        if (i < 0 || !Lua::isnumber(L, 2)) return 0;
        float m = Lua::tonumber(L, 2);
        if (m < 0) m = 0;
        Set(v, i, m);
        Lua::pushnumber(L, 1);
        return 1;
    }
    int __cdecl L_SetDamageTaken(lua_State* L) { return SetMult(L, g_taken); }
    int __cdecl L_SetDamageDealt(lua_State* L) { return SetMult(L, g_dealt); }
    int __cdecl L_GetDamageTaken(lua_State* L) { Lua::pushnumber(L, Get(g_taken, ArgIndex(L))); return 1; }
    int __cdecl L_GetDamageDealt(lua_State* L) { Lua::pushnumber(L, Get(g_dealt, ArgIndex(L))); return 1; }

    // SWBFE_ResetDamage() -- all multipliers back to 1
    int __cdecl L_ResetDamage(lua_State*) { g_dealt.clear(); g_taken.clear(); g_anyMultiplier = false; return 0; }

    // ---------------------------------------------------------------- spawn
    // FNV-1a as the engine does it: every byte OR 0x20 (so '_' hashes as 0x7F).
    uint32_t EngineHash(const char* s)
    {
        uint32_t h = 0x811C9DC5u;
        for (; s && *s; ++s) h = (h ^ (static_cast<uint8_t>(*s) | 0x20u)) * 0x01000193u;
        return h;
    }

    struct alignas(16) SpawnDesc { float m[16]; int32_t a; int32_t b; int32_t pad[2]; };

    using FindClass_t = void*(__cdecl*)(uint32_t hash);
    using Create_t    = void*(__fastcall*)(void* cls, void* edx, SpawnDesc* desc);
    using Activate_t  = void (__fastcall*)(void* obj, void* edx);

    bool g_spawnOk = false;

    void* FindClass(const char* name)
    {
        if (!g_spawnOk || !name || !*name) return nullptr;
        void* c = nullptr;
        SAFE_TRY { c = Game::Addr<FindClass_t>(Game::Rva::FindEntityClass)(EngineHash(name)); }
        SAFE_EXCEPT { c = nullptr; }
        return c;
    }

    bool PoolFull()
    {
        bool full = true;
        SAFE_TRY
        {
            const uintptr_t p = Game::Base() + Game::Rva::EntityPool;
            full = *reinterpret_cast<uint32_t*>(p + 0x38) >= *reinterpret_cast<uint32_t*>(p + 0x34);
        }
        SAFE_EXCEPT { full = true; }
        return full;
    }

    // Returns: 1 ok, 0 class not loaded, -1 pool full, -2 the game failed.
    int SpawnObject(void* cls, SpawnDesc* d)
    {
        if (PoolFull()) return -1;
        int r = -2;
        SAFE_TRY
        {
            void** vt = *reinterpret_cast<void***>(cls);
            void* obj = reinterpret_cast<Create_t>(vt[2])(cls, nullptr, d);
            if (obj)
            {
                void** ovt = *reinterpret_cast<void***>(obj);
                reinterpret_cast<Activate_t>(ovt[4])(obj, nullptr);
                r = 1;
            }
        }
        SAFE_EXCEPT { r = -2; }
        return r;
    }

    // Load(file, heap, ?, ?, hashes, count) -- cdecl, 0x56B430. ReadDataFile passes the level heap
    // [0xAE55C4] and the hashes of the requested sub-sections; ReadDataFileInGame passes heap -1 and
    // no sub-sections (whole file). SWBFE uses the in-game heap with sub-sections.
    using LoadData_t = void(__cdecl*)(const char* file, int heap, int a, int b, const uint32_t* hashes, int count);
    bool g_loadOk = false;

    // SWBFE_LoadClasses(file, name1 [, name2 ...]) -> 1 or nil. EXPERIMENTAL: loads classes mid-match.
    int __cdecl L_LoadClasses(lua_State* L)
    {
        const int top = Lua::gettop(L);
        const char* file = Lua::tostring(L, 1);
        if (!g_loadOk || !file || top < 2) return 0;
        uint32_t hashes[64]; int n = 0;
        for (int k = 2; k <= top && n < 64; ++k)
            if (const char* c = Lua::tostring(L, k)) if (!FindClass(c)) hashes[n++] = EngineHash(c);
        if (n == 0) { Lua::pushnumber(L, 1); return 1; }   // all already loaded
        Crash::Breadcrumb("load classes", file);
        bool ok = false;
        SAFE_TRY { Game::Addr<LoadData_t>(Game::Rva::LoadDataFile)(file, -1, 0, 0, hashes, n); ok = true; }
        SAFE_EXCEPT { ok = false; }
        LOG("SWBFE_LoadClasses(%s, %d classes) -> %s", file, n, ok ? "done" : "failed");
        if (!ok) return 0;
        Lua::pushnumber(L, 1);
        return 1;
    }

    // SWBFE_ClassExists(name) -> 1 if the class is loaded on this map, else nil
    int __cdecl L_ClassExists(lua_State* L)
    {
        const char* n = Lua::tostring(L, 1);
        if (!FindClass(n)) return 0;
        Lua::pushnumber(L, 1);
        return 1;
    }

    // SWBFE_Spawn(name, x, y, z [, yawDegrees]) -> 1, or nil (reason in the log)
    int __cdecl L_Spawn(lua_State* L)
    {
        const char* n = Lua::tostring(L, 1);
        if (!g_spawnOk) { LOG("SWBFE_Spawn: unavailable (exe signature mismatch)"); return 0; }
        if (!Lua::isnumber(L, 2) || !Lua::isnumber(L, 3) || !Lua::isnumber(L, 4)) return 0;
        void* cls = FindClass(n);
        if (!cls) { LOG("SWBFE_Spawn: class '%s' is not loaded on this map", n ? n : "(nil)"); return 0; }

        const float a = (Lua::isnumber(L, 5) ? Lua::tonumber(L, 5) : 0.0f) * 3.14159265f / 180.0f;
        const float sn = sinf(a), cs = cosf(a);
        SpawnDesc d{};
        // right, up, forward, position (same layout as SWBFE_GetMatrix)
        d.m[0] = cs;  d.m[2]  = -sn;
        d.m[5] = 1.0f;
        d.m[8] = sn;  d.m[10] = cs;
        d.m[12] = Lua::tonumber(L, 2); d.m[13] = Lua::tonumber(L, 3); d.m[14] = Lua::tonumber(L, 4); d.m[15] = 1.0f;
        d.a = 0; d.b = -1;

        const int r = SpawnObject(cls, &d);
        if (r == -1) LOG("SWBFE_Spawn: entity limit reached, '%s' not spawned", n);
        if (r == -2) LOG("SWBFE_Spawn: the game failed to create '%s'", n);
        if (r != 1) return 0;
        Lua::pushnumber(L, 1);
        return 1;
    }

    // ---------------------------------------------------------------- floats in the exe
    bool ReadFloat(uint32_t rva, float* out)
    {
        bool ok = false;
        SAFE_TRY { *out = *reinterpret_cast<float*>(Game::Base() + rva); ok = true; }
        SAFE_EXCEPT {}
        return ok;
    }

    bool WriteFloat(uint32_t rva, float v)
    {
        float* p = reinterpret_cast<float*>(Game::Base() + rva);
        DWORD old = 0;
        if (!VirtualProtect(p, sizeof(float), PAGE_READWRITE, &old)) return false;
        bool ok = false;
        SAFE_TRY { *p = v; ok = true; }
        SAFE_EXCEPT {}
        DWORD dummy = 0;
        VirtualProtect(p, sizeof(float), old, &dummy);
        return ok;
    }

    // SWBFE_GetTeamDamage() / SWBFE_SetTeamDamage(m)
    int __cdecl L_GetTeamDamage(lua_State* L)
    {
        float v;
        if (!ReadFloat(Game::Rva::TeamDamageFactor, &v)) return 0;
        Lua::pushnumber(L, v);
        return 1;
    }
    int __cdecl L_SetTeamDamage(lua_State* L)
    {
        if (!Lua::isnumber(L, 1)) return 0;
        float m = Lua::tonumber(L, 1);
        if (m < 0) m = 0;
        if (!WriteFloat(Game::Rva::TeamDamageFactor, m)) return 0;
        Lua::pushnumber(L, 1);
        return 1;
    }

    // SWBFE_GetGravity() -> 9.8 by default / SWBFE_SetGravity(g)
    int __cdecl L_GetGravity(lua_State* L)
    {
        float v;
        if (!ReadFloat(Game::Rva::GravityPos, &v)) return 0;
        Lua::pushnumber(L, v);
        return 1;
    }
    int __cdecl L_SetGravity(lua_State* L)
    {
        if (!Lua::isnumber(L, 1)) return 0;
        float g = Lua::tonumber(L, 1);
        if (g < -100.0f) g = -100.0f;
        if (g > 100.0f) g = 100.0f;
        bool ok = false;
        float neg = 0, pos = 0;
        // Only write if the constants still look like gravity (same exe build).
        if (ReadFloat(Game::Rva::GravityNeg, &neg) && ReadFloat(Game::Rva::GravityPos, &pos) && neg == -pos)
            ok = WriteFloat(Game::Rva::GravityNeg, -g) && WriteFloat(Game::Rva::GravityPos, g);
        if (!ok) return 0;
        Lua::pushnumber(L, 1);
        return 1;
    }
}

bool Props::Install()
{
    g_spawnOk = Game::Matches(Game::Rva::FindEntityClass);
    g_loadOk  = g_spawnOk && Game::Matches(Game::Rva::LoadDataFile);
    if (!g_spawnOk) LOG("%s: signature mismatch, SWBFE_Spawn disabled", Game::Rva::FindEntityClass.name);
    g_boneScaleOk = Game::Matches(Game::Rva::ModelSetBoneScale);
    if (!g_boneScaleOk) LOG("%s: signature mismatch, scale only changes the class value", Game::Rva::ModelSetBoneScale.name);
    const Game::Func& f = Game::Rva::HealthApplyDamage;
    if (!Game::Matches(f)) { LOG("%s: signature mismatch, damage multipliers disabled", f.name); return false; }
    return CreateAndEnableHook(Game::Addr(f), reinterpret_cast<void*>(&Hk_ApplyDamage),
                               reinterpret_cast<void**>(&oApplyDamage), f.name);
}

void Props::Register(lua_State* L)
{
    Lua::Register(L, "SWBFE_SetBonus",       L_SetBonus);
    Lua::Register(L, "SWBFE_HasBonus",       L_HasBonus);
    Lua::Register(L, "SWBFE_GetBonusMask",   L_GetBonusMask);
    Lua::Register(L, "SWBFE_SetBonusMask",   L_SetBonusMask);
    Lua::Register(L, "SWBFE_GetScale",       L_GetScale);
    Lua::Register(L, "SWBFE_SetScale",       L_SetScale);
    Lua::Register(L, "SWBFE_SetScaleAll",    L_SetScaleAll);
    Lua::Register(L, "SWBFE_SetDamageTaken", L_SetDamageTaken);
    Lua::Register(L, "SWBFE_SetDamageDealt", L_SetDamageDealt);
    Lua::Register(L, "SWBFE_GetDamageTaken", L_GetDamageTaken);
    Lua::Register(L, "SWBFE_GetDamageDealt", L_GetDamageDealt);
    Lua::Register(L, "SWBFE_ResetDamage",    L_ResetDamage);
    Lua::Register(L, "SWBFE_ClassExists",    L_ClassExists);
    Lua::Register(L, "SWBFE_Spawn",          L_Spawn);
    Lua::Register(L, "SWBFE_LoadClasses",    L_LoadClasses);
    Lua::Register(L, "SWBFE_GetTeamDamage",  L_GetTeamDamage);
    Lua::Register(L, "SWBFE_SetTeamDamage",  L_SetTeamDamage);
    Lua::Register(L, "SWBFE_GetGravity",     L_GetGravity);
    Lua::Register(L, "SWBFE_SetGravity",     L_SetGravity);
}
