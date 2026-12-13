// Free camera fixes.
//
// The engine's FreeCamera (pause menu "Free Cam", Lua ScriptCB_Freecamera()) reads six extra buttons
// from the controller input block: up, down, and move/turn speed up/down. Those come from console pads;
// the PC keyboard mapping never fills them, so on PC the camera stays at one height and its speed is
// fixed. The six getters are used only by the free camera, so SWBFE hooks them and ORs in keyboard keys.
//
// The stock toggle (ScriptCB_Freecamera -> PlayerController toggle) only switches the *view* while the
// pause menu is open, so used anywhere else it switches the controls but not the camera, or the other way
// round. FreeCam::Toggle() (F9, SWBFE_ToggleFreeCam() in Lua) keeps both in step.
#include "Hooks.h"
#include "Config.h"
#include "Game.h"
#include "Log.h"
#include "Lua.h"
#include "State.h"
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstdint>

namespace
{
    // bool __thiscall Getter(InputBlock*) -> __fastcall with an unused EDX.
    using Getter_t = bool(__fastcall*)(void* self, void* edx);

    Getter_t oUp, oDown, oMoveFaster, oMoveSlower, oTurnFaster, oTurnSlower;

    bool GameHasFocus()
    {
        return State::gameWindow && GetForegroundWindow() == State::gameWindow;
    }

    bool Held(int vk)
    {
        return vk > 0 && GameHasFocus() && (GetAsyncKeyState(vk) & 0x8000) != 0;
    }

    bool __fastcall Hk_Up(void* s, void* e)          { return oUp(s, e)          || Held(Config::Get().freeCamUpKey); }
    bool __fastcall Hk_Down(void* s, void* e)        { return oDown(s, e)        || Held(Config::Get().freeCamDownKey); }
    bool __fastcall Hk_MoveFaster(void* s, void* e)  { return oMoveFaster(s, e)  || Held(Config::Get().freeCamFasterKey); }
    bool __fastcall Hk_MoveSlower(void* s, void* e)  { return oMoveSlower(s, e)  || Held(Config::Get().freeCamSlowerKey); }
    bool __fastcall Hk_TurnFaster(void* s, void* e)  { return oTurnFaster(s, e)  || Held(Config::Get().freeCamTurnFasterKey); }
    bool __fastcall Hk_TurnSlower(void* s, void* e)  { return oTurnSlower(s, e)  || Held(Config::Get().freeCamTurnSlowerKey); }

    bool Hook(const Game::Func& f, void* detour, Getter_t* original)
    {
        if (!Game::Matches(f)) { LOG("%s: signature mismatch, not hooked", f.name); return false; }
        return CreateAndEnableHook(Game::Addr(f), detour, reinterpret_cast<void**>(original), f.name);
    }
}

bool Hooks::InstallFreeCamHooks()
{
    if (!Config::Get().freeCamKeys) return true;
    bool ok = true;
    ok &= Hook(Game::Rva::FreeCamUp,         reinterpret_cast<void*>(&Hk_Up),         &oUp);
    ok &= Hook(Game::Rva::FreeCamDown,       reinterpret_cast<void*>(&Hk_Down),       &oDown);
    ok &= Hook(Game::Rva::FreeCamMoveFaster, reinterpret_cast<void*>(&Hk_MoveFaster), &oMoveFaster);
    ok &= Hook(Game::Rva::FreeCamMoveSlower, reinterpret_cast<void*>(&Hk_MoveSlower), &oMoveSlower);
    ok &= Hook(Game::Rva::FreeCamTurnFaster, reinterpret_cast<void*>(&Hk_TurnFaster), &oTurnFaster);
    ok &= Hook(Game::Rva::FreeCamTurnSlower, reinterpret_cast<void*>(&Hk_TurnSlower), &oTurnSlower);
    return ok;
}

void FreeCam::OnPresent()
{
    const int vk = Config::Get().freeCamToggleKey;
    if (vk <= 0) return;

    static bool wasDown = false;
    const bool down = GameHasFocus() && (GetAsyncKeyState(vk) & 0x8000) != 0;
    const bool pressed = down && !wasDown;
    wasDown = down;
    if (!pressed) return;

    if (!State::luaReady || GetCurrentThreadId() != State::luaThreadId) return;
    Toggle();
}

bool FreeCam::Toggle()
{
    using SetView_t = void(__cdecl*)(bool);
    const uintptr_t base = Game::Base();
    auto* camMgr = *reinterpret_cast<void**>(base + Game::Rva::CameraManager);
    auto* ctrls  = *reinterpret_cast<uint8_t**>(base + Game::Rva::PlayerControllers);
    auto* L      = static_cast<lua_State*>(Game::GetLuaState());
    if (!camMgr || !ctrls || !L || !Game::Matches(Game::Rva::SetFreeCameraView))
    {
        LOG("Free camera: no match running");
        return false;
    }

    volatile uint8_t& viewOn     = *reinterpret_cast<uint8_t*>(base + Game::Rva::FreeCameraViewOn);
    volatile uint8_t& controlsOn = ctrls[0x19];   // player 1
    const bool want = !viewOn;

    // Controls: the stock toggle also disables/re-enables the soldier, HUD and minimap input.
    if ((controlsOn != 0) != want)
    {
        static const char kCode[] = "ScriptCB_Freecamera()";
        const int top = Lua::gettop(L);
        Lua::dobuffer(L, kCode, sizeof(kCode) - 1, "=freecam");
        Lua::settop(L, top);
    }
    // View: follow the controls (the game refuses the toggle in some modes; then nothing changes).
    const bool on = controlsOn != 0;
    Game::Addr<SetView_t>(Game::Rva::SetFreeCameraView)(on);
    LOG("Free camera %s", on ? "on" : "off");
    return true;
}
