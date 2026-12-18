// Game events for Lua scripts: spawn, death and damage.
//
// * death  -- Character::OnDeath (RVA 0x9B360) is hooked. Before the game handles the death, the hook
//             reads the victim, the killer (the health object's last-damage record, the same value the
//             game's "X killed Y" message uses) and the position, and queues an event.
// * spawn  -- polled every frame: a character that had no living body and now has one.
// * damage -- polled every frame: a living character whose health went down. The attacker is the
//             last-damage record. Healing does not raise an event.
//
// Events are queued and delivered once per frame from the Present hook, on the game thread, to the
// newest Lua state, by calling SWBFE__Dispatch(name, table) (defined in scripts\07_events.lua).
// Running Lua from inside the game's damage code would let scripts change objects that are halfway
// through being killed, so nothing is called from the hook itself.
#include "Hooks.h"
#include "Game.h"
#include "Log.h"
#include "State.h"
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstdio>
#include <string>
#include <vector>

namespace
{
    using OnDeath_t = void(__fastcall*)(void* character, void* edx);
    OnDeath_t oOnDeath = nullptr;

    SRWLOCK                  g_lock = SRWLOCK_INIT;
    std::vector<std::string> g_queue;          // ready-to-run Lua chunks

    // deathQueued: OnDeath reported this life's death. deadSince: tick when the poll saw health reach 0.
    // OnDeath runs a frame or more after health reaches 0 (the game handles deaths in a later pass),
    // so the poll only reports a death itself if OnDeath has not done so within kFallbackMs.
    struct Tracked { int alive; float hp; int deathQueued; ULONGLONG deadSince; };
    constexpr ULONGLONG kFallbackMs = 1000;
    std::vector<Tracked> g_tracked;
    int g_trackedCount = -1;

    void Queue(std::string code)
    {
        AcquireSRWLockExclusive(&g_lock);
        if (g_queue.size() < 1024) g_queue.push_back(std::move(code));
        ReleaseSRWLockExclusive(&g_lock);
    }

    // Builds `SWBFE__Dispatch("name", {k=v, ...})`.
    struct Builder
    {
        std::string s;
        explicit Builder(const char* name) { s = "if SWBFE__Dispatch then SWBFE__Dispatch(\""; s += name; s += "\",{"; }
        Builder& Num(const char* k, double v)
        {
            char buf[64];
            snprintf(buf, sizeof(buf), "%s=%.6g,", k, v);
            s += buf;
            return *this;
        }
        Builder& Index(const char* k, int i) { if (i >= 0) Num(k, i); return *this; }  // nil when -1
        Builder& Str(const char* k, const char* v) { s += k; s += "=\""; s += v; s += "\","; return *this; }
        Builder& Pos(const float p[3]) { return Num("x", p[0]).Num("y", p[1]).Num("z", p[2]); }
        std::string Done() { s += "}) end"; return s; }
    };

    const char* DeathKind(int victim, int victimTeam, int killer, int killerTeam)
    {
        if (killer < 0) return "died";
        if (killer == victim) return "suicide";
        if (killerTeam == victimTeam) return "teamkill";
        return "kill";
    }

    void QueueDeath(int victim, const Units::CharSnap& v)
    {
        Units::CharSnap k{};
        const bool hasKiller = v.attacker >= 0 && Units::Snapshot(v.attacker, &k);
        const int killer = hasKiller ? v.attacker : -1;
        Queue(Builder("death")
              .Num("victim", victim).Index("killer", killer)
              .Str("kind", DeathKind(victim, v.team, killer, k.team))
              .Num("team", v.team).Index("killerTeam", hasKiller ? k.team : -1)
              .Pos(v.pos).Done());
    }

    void __fastcall Hk_OnDeath(void* character, void* edx)
    {
        const int idx = Units::IndexOf(character);
        Units::CharSnap snap{};
        // The game sometimes runs OnDeath twice for one death (seen in the log: same victim and
        // killer a frame apart), so only the first call per life raises an event.
        const bool tracked = idx >= 0 && idx < static_cast<int>(g_tracked.size());
        if (idx >= 0 && !(tracked && g_tracked[idx].deathQueued) && Units::Snapshot(idx, &snap))
        {
            Crash::Breadcrumb("death event", "victim", nullptr, 0);
            QueueDeath(idx, snap);
            if (tracked) g_tracked[idx].deathQueued = 1;
        }
        oOnDeath(character, edx);
    }

    void Poll()
    {
        const int n = Units::Count();
        if (n != g_trackedCount)
        {
            // New match (or none): start fresh; living characters will report a spawn.
            g_tracked.assign(n > 0 ? n : 0, Tracked{ 0, 0.0f, 0, 0 });
            g_trackedCount = n;
        }
        for (int i = 0; i < n; ++i)
        {
            Tracked& t = g_tracked[i];
            Units::CharSnap s{};
            if (!Units::Snapshot(i, &s)) { t = Tracked{ 0, 0.0f, 0, 0 }; continue; }

            const ULONGLONG now = GetTickCount64();
            if (!t.alive && s.alive)
            {
                Queue(Builder("spawn").Num("char", i).Num("team", s.team).Num("health", s.hp).Pos(s.pos).Done());
                t.deathQueued = 0;
                t.deadSince = 0;
            }
            else if (t.alive && !s.alive)
            {
                t.deadSince = now;
            }
            else if (t.alive && s.alive && s.hp < t.hp - 0.01f)
            {
                Queue(Builder("damage").Num("char", i).Index("attacker", s.attacker)
                      .Num("amount", t.hp - s.hp).Num("health", s.hp).Num("maxHealth", s.maxHp)
                      .Num("team", s.team).Pos(s.pos).Done());
            }
            // A death that never went through OnDeath (if there are such paths) is reported late.
            if (!s.alive && t.deadSince && !t.deathQueued && now - t.deadSince > kFallbackMs)
            {
                QueueDeath(i, s);
                t.deathQueued = 1;
            }
            t.alive = s.alive;
            t.hp = s.hp;
        }
    }
}

bool Events::Install()
{
    const Game::Func& f = Game::Rva::CharacterOnDeath;
    if (!Game::Matches(f)) { LOG("%s: signature mismatch, death events disabled", f.name); return false; }
    return CreateAndEnableHook(Game::Addr(f), reinterpret_cast<void*>(&Hk_OnDeath),
                               reinterpret_cast<void**>(&oOnDeath), f.name);
}

void Events::OnPresent()
{
    if (!State::luaReady || GetCurrentThreadId() != State::luaThreadId) return;
    Poll();

    std::vector<std::string> batch;
    AcquireSRWLockExclusive(&g_lock);
    batch.swap(g_queue);
    ReleaseSRWLockExclusive(&g_lock);

    for (const std::string& code : batch)
        LuaUpdate::RunInNewest(code.c_str(), code.size(), "=SWBFE_event");
}
