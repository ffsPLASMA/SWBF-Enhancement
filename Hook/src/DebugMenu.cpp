// In-game debug menu drawn over the game (D3D9), with its entries defined in Lua.
//
//   F1 (MenuKey in SWBFE.ini)  open / close
//   Up / Down                  select
//   Enter                      run the selected entry
//
// Entries come from the Lua global table SWBFE_Menu, re-read every time the menu opens:
//   SWBFE_Menu = {
//       { "Invincible", function() SWBFE_Exec("debugmenu.invincible") end },
//       ...
//   }
// See SWBFE\scripts\10_debugmenu.lua. Anything a Lua function can do can be a menu entry.
#include "Hooks.h"
#include "Config.h"
#include "Game.h"
#include "Lua.h"
#include "Log.h"
#include "State.h"
#include <d3d9.h>
#include <string>
#include <vector>

namespace
{
    // Minimal declaration of ID3DXFont (d3dx9core.h) so the legacy DirectX SDK is not needed.
    // d3dx9_43.dll is already loaded by the game; we fetch D3DXCreateFontA from it at runtime.
    struct ID3DXFontMin : IUnknown
    {
        virtual HRESULT STDMETHODCALLTYPE GetDevice(IDirect3DDevice9**) = 0;
        virtual HRESULT STDMETHODCALLTYPE GetDescA(void*) = 0;
        virtual HRESULT STDMETHODCALLTYPE GetDescW(void*) = 0;
        virtual BOOL    STDMETHODCALLTYPE GetTextMetricsA(TEXTMETRICA*) = 0;
        virtual BOOL    STDMETHODCALLTYPE GetTextMetricsW(TEXTMETRICW*) = 0;
        virtual HDC     STDMETHODCALLTYPE GetDC() = 0;
        virtual HRESULT STDMETHODCALLTYPE GetGlyphData(UINT, IDirect3DTexture9**, RECT*, POINT*) = 0;
        virtual HRESULT STDMETHODCALLTYPE PreloadCharacters(UINT, UINT) = 0;
        virtual HRESULT STDMETHODCALLTYPE PreloadGlyphs(UINT, UINT) = 0;
        virtual HRESULT STDMETHODCALLTYPE PreloadTextA(LPCSTR, INT) = 0;
        virtual HRESULT STDMETHODCALLTYPE PreloadTextW(LPCWSTR, INT) = 0;
        virtual INT     STDMETHODCALLTYPE DrawTextA(void* sprite, LPCSTR text, INT count, LPRECT rect, DWORD format, D3DCOLOR color) = 0;
        virtual INT     STDMETHODCALLTYPE DrawTextW(void* sprite, LPCWSTR text, INT count, LPRECT rect, DWORD format, D3DCOLOR color) = 0;
        virtual HRESULT STDMETHODCALLTYPE OnLostDevice() = 0;
        virtual HRESULT STDMETHODCALLTYPE OnResetDevice() = 0;
    };
    using D3DXCreateFontA_t = HRESULT(WINAPI*)(IDirect3DDevice9*, INT, UINT, UINT, UINT, BOOL, DWORD, DWORD, DWORD, DWORD, LPCSTR, ID3DXFontMin**);

    ID3DXFontMin*            g_font = nullptr;
    bool                     g_fontFailed = false;
    bool                     g_open = false;
    int                      g_selected = 0;
    std::vector<std::string> g_items;
    std::string             g_status;
    ULONGLONG               g_statusTick = 0;

    std::string             g_banner;
    ULONGLONG               g_bannerUntil = 0;

    constexpr int kLineHeight = 20;

    bool KeyPressed(int vk)
    {
        // Low bit = pressed since last call. Good enough for a debug menu; only polled once per frame.
        static SHORT prev[256] = {};
        const SHORT now = GetAsyncKeyState(vk);
        const bool pressed = (now & 0x8000) && !(prev[vk] & 0x8000);
        prev[vk] = now;
        return pressed;
    }

    bool GameHasFocus()
    {
        return State::gameWindow && GetForegroundWindow() == State::gameWindow;
    }

    lua_State* CurrentLua()
    {
        if (!State::luaReady || GetCurrentThreadId() != State::luaThreadId) return nullptr;
        return static_cast<lua_State*>(Game::GetLuaState());
    }

    void RunLua(lua_State* L, const std::string& code)
    {
        const int top = Lua::gettop(L);
        Lua::dobuffer(L, code.c_str(), code.size(), "=debugmenu");
        Lua::settop(L, top);
    }

    void ReloadItems()
    {
        g_items.clear();
        if (lua_State* L = CurrentLua())
            RunLua(L, "if type(SWBFE_Menu) == 'table' then "
                      "  for i = 1, getn(SWBFE_Menu) do SWBFE__MenuItem(tostring(SWBFE_Menu[i][1])) end "
                      "end");
        if (g_selected >= static_cast<int>(g_items.size())) g_selected = 0;
    }

    void Activate(int index)
    {
        lua_State* L = CurrentLua();
        if (!L || index < 0 || index >= static_cast<int>(g_items.size())) return;
        LOG("[menu] %s", g_items[index].c_str());
        RunLua(L, "SWBFE_Menu[" + std::to_string(index + 1) + "][2]()");
        g_status = "Ran: " + g_items[index];
        g_statusTick = GetTickCount64();
    }

    void HandleInput()
    {
        const int menuKey = Config::Get().menuKey;
        if (!GameHasFocus()) return;
        if (KeyPressed(menuKey))
        {
            g_open = !g_open;
            if (g_open) ReloadItems();
        }
        if (!g_open) return;
        const int n = static_cast<int>(g_items.size());
        if (n == 0) return;
        if (KeyPressed(VK_UP))     g_selected = (g_selected + n - 1) % n;
        if (KeyPressed(VK_DOWN))   g_selected = (g_selected + 1) % n;
        if (KeyPressed(VK_RETURN)) Activate(g_selected);
    }

    void EnsureFont(IDirect3DDevice9* dev)
    {
        if (g_font || g_fontFailed) return;
        HMODULE d3dx = GetModuleHandleW(L"d3dx9_43.dll");
        if (!d3dx) d3dx = LoadLibraryW(L"d3dx9_43.dll");
        auto create = d3dx ? reinterpret_cast<D3DXCreateFontA_t>(GetProcAddress(d3dx, "D3DXCreateFontA")) : nullptr;
        if (!create || FAILED(create(dev, 18, 0, FW_BOLD, 1, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                                     ANTIALIASED_QUALITY, DEFAULT_PITCH | FF_DONTCARE, "Consolas", &g_font)))
        {
            g_fontFailed = true;
            LOG("Debug menu: could not create a D3DX font, menu disabled");
        }
    }

    void FillRect(IDirect3DDevice9* dev, int x, int y, int w, int h, D3DCOLOR color)
    {
        D3DRECT r{ x, y, x + w, y + h };
        dev->Clear(1, &r, D3DCLEAR_TARGET, color, 1.0f, 0);
    }

    void Text(int x, int y, const char* s, D3DCOLOR color)
    {
        RECT r{ x, y, x + 1000, y + kLineHeight };
        g_font->DrawTextA(nullptr, s, -1, &r, DT_LEFT | DT_NOCLIP, color);
    }

    void Draw(IDirect3DDevice9* dev)
    {
        const bool showStatus = !g_status.empty() && GetTickCount64() - g_statusTick < 2000;
        const bool showBanner = !g_banner.empty() && GetTickCount64() < g_bannerUntil;
        if (!g_open && !showStatus && !showBanner) return;
        EnsureFont(dev);
        if (!g_font) return;

        // Draw over the whole back buffer regardless of the game's current viewport.
        D3DVIEWPORT9 oldVp;
        dev->GetViewport(&oldVp);
        IDirect3DSurface9* bb = nullptr;
        D3DSURFACE_DESC desc{};
        if (SUCCEEDED(dev->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &bb)) && bb) { bb->GetDesc(&desc); bb->Release(); }
        D3DVIEWPORT9 vp{ 0, 0, desc.Width, desc.Height, 0.0f, 1.0f };
        dev->SetViewport(&vp);

        if (SUCCEEDED(dev->BeginScene()))
        {
            const int x = 20, y = 20, w = 360;
            if (g_open)
            {
                const int n = static_cast<int>(g_items.size());
                const int h = (n + 2) * kLineHeight + 10;
                FillRect(dev, x, y, w, h, D3DCOLOR_XRGB(20, 20, 28));
                FillRect(dev, x, y, w, kLineHeight + 4, D3DCOLOR_XRGB(120, 20, 20));
                Text(x + 8, y + 2, "SWBFE Debug Menu   (Up/Down, Enter)", D3DCOLOR_XRGB(255, 255, 255));
                if (n == 0)
                    Text(x + 8, y + kLineHeight + 8, "SWBFE_Menu is empty or not loaded", D3DCOLOR_XRGB(200, 200, 200));
                for (int i = 0; i < n; ++i)
                {
                    const int ly = y + (i + 1) * kLineHeight + 8;
                    if (i == g_selected) FillRect(dev, x + 4, ly - 1, w - 8, kLineHeight, D3DCOLOR_XRGB(60, 60, 90));
                    Text(x + 12, ly, g_items[i].c_str(), i == g_selected ? D3DCOLOR_XRGB(255, 220, 80) : D3DCOLOR_XRGB(220, 220, 220));
                }
            }
            if (showStatus)
                Text(x, g_open ? y + (static_cast<int>(g_items.size()) + 2) * kLineHeight + 16 : y, g_status.c_str(), D3DCOLOR_XRGB(120, 255, 120));
            if (showBanner)
            {
                // Centered near the top; Consolas 18 px is about 10 px per character.
                const int bw = static_cast<int>(g_banner.size()) * 10 + 24;
                const int bx = (static_cast<int>(desc.Width) - bw) / 2;
                const int by = static_cast<int>(desc.Height) / 8;
                FillRect(dev, bx, by, bw, kLineHeight + 12, D3DCOLOR_XRGB(70, 10, 70));
                Text(bx + 12, by + 6, g_banner.c_str(), D3DCOLOR_XRGB(255, 230, 60));
            }
            dev->EndScene();
        }
        dev->SetViewport(&oldVp);
    }
}

void DebugMenu::AddItem(const char* label) { g_items.emplace_back(label ? label : "?"); }

void DebugMenu::ShowBanner(const char* text, float seconds)
{
    g_banner = text ? text : "";
    g_bannerUntil = GetTickCount64() + static_cast<ULONGLONG>((seconds > 0 ? seconds : 3.0f) * 1000.0f);
}

void DebugMenu::OnPresent(IDirect3DDevice9* dev)
{
    if (!Config::Get().debugMenu) return;
    HandleInput();
    Draw(dev);
}

void DebugMenu::OnLostDevice()  { if (g_font) g_font->OnLostDevice(); }
void DebugMenu::OnResetDevice() { if (g_font) g_font->OnResetDevice(); }
