// LvlEditor - 3D map viewer for Star Wars Battlefront (2004) .lvl files.
//
// Opens a map .lvl (e.g. GameData\Data\_LVL_PC\GEO\geo1.lvl), renders terrain, water, sky and every
// object instance with its model, plus the invisible parts of a map: dummies (objects without geometry
// such as vehicle spawns), control/capture regions, barriers, AI hint nodes, spawn paths and the AI
// planning graph. Fly around with the right mouse button + WASD. No gameplay or AI is simulated.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <commctrl.h>
#include <commdlg.h>
#include <shellapi.h>

#include "Renderer.h"
#include "World.h"

#include <algorithm>
#include <chrono>
#include <cstdarg>
#include <cstdio>
#include <map>
#include <string>
#include <vector>

#ifdef _MSC_VER
#pragma comment(linker, "\"/manifestdependency:type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")
#pragma comment(lib, "d3d9.lib")
#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "comdlg32.lib")
#pragma comment(lib, "shell32.lib")
#endif

using namespace world;

namespace {

const wchar_t* kTitle = L"SWBF LvlEditor";

enum Cmd : UINT {
    ID_OPEN = 100, ID_ADDRES, ID_RELOAD, ID_EXIT, ID_SCREENSHOT,
    ID_V_TERRAIN = 200, ID_V_TERRAINLIGHT, ID_V_OBJECTS, ID_V_DUMMIES, ID_V_WATER, ID_V_SKY, ID_V_FOG,
    ID_V_REGIONS, ID_V_BARRIERS, ID_V_HINTS, ID_V_PATHS, ID_V_PLANNING, ID_V_HARDPOINTS,
    ID_V_LABELS, ID_V_BOUNDS, ID_V_WIREFRAME, ID_V_GRID, ID_V_HUD,
    ID_CAM_RESET = 300, ID_CAM_FOCUS, ID_CAM_TOP, ID_CAM_FASTER, ID_CAM_SLOWER,
    ID_DIST_1000 = 320, ID_DIST_2000, ID_DIST_4000, ID_DIST_8000,
    ID_LBL_100 = 330, ID_LBL_250, ID_LBL_500, ID_LBL_1000,
    ID_OPT_COMMON = 400, ID_OPT_SIDES,
    ID_HELP_KEYS = 500, ID_HELP_LOG, ID_HELP_ABOUT,
    ID_TREE = 1000, ID_PROPS, ID_FILTER, ID_STATUS,
};

struct App {
    HINSTANCE inst = nullptr;
    HWND main = nullptr, view = nullptr, tree = nullptr, props = nullptr, filter = nullptr, status = nullptr;
    HMENU menu = nullptr;
    HACCEL accel = nullptr;
    HFONT uiFont = nullptr;
    int leftWidth = 330;
    bool dragSplitter = false;

    Renderer renderer;
    bool rendererOk = false;
    Resources res;
    Scene scene;
    bool loaded = false;
    std::wstring mapPath;
    std::vector<std::wstring> extraFiles;
    LoadOptions loadOpt;

    Camera cam;
    ViewOptions view_;
    Selection sel;
    bool showHelp = true;

    bool looking = false, panning = false;
    POINT lookAnchor{};
    POINT lastMouse{};
    Vec3 cursorWorld;
    bool cursorValid = false;
    DWORD lastHover = 0;

    std::map<std::pair<int, int>, HTREEITEM> treeItems;
    bool syncingTree = false;
    double fps = 0;
    std::wstring iniPath;
} g;

// ---- strings --------------------------------------------------------------------------------------
std::wstring W(const std::string& s) {
    if (s.empty()) return {};
    int n = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, s.data(), int(s.size()), nullptr, 0);
    UINT cp = CP_UTF8;
    if (n <= 0) { cp = CP_ACP; n = MultiByteToWideChar(cp, 0, s.data(), int(s.size()), nullptr, 0); }
    std::wstring w(size_t(std::max(0, n)), L'\0');
    if (n > 0) MultiByteToWideChar(cp, 0, s.data(), int(s.size()), &w[0], n);
    return w;
}
std::string U8(const std::wstring& w) {
    if (w.empty()) return {};
    int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), int(w.size()), nullptr, 0, nullptr, nullptr);
    std::string s(size_t(std::max(0, n)), '\0');
    if (n > 0) WideCharToMultiByte(CP_UTF8, 0, w.data(), int(w.size()), &s[0], n, nullptr, nullptr);
    return s;
}
std::string Fmt(const char* f, ...) {
    char b[512];
    va_list a;
    va_start(a, f);
    std::vsnprintf(b, sizeof b, f, a);
    va_end(a);
    return b;
}
std::wstring FileName(const std::wstring& p) {
    size_t s = p.find_last_of(L"\\/");
    return s == std::wstring::npos ? p : p.substr(s + 1);
}
std::wstring Folder(const std::wstring& p) {
    size_t s = p.find_last_of(L"\\/");
    return s == std::wstring::npos ? L"" : p.substr(0, s);
}

// ---- settings (LvlEditor.ini next to the exe) -------------------------------------------------------
int IniInt(const wchar_t* key, int def) { return int(GetPrivateProfileIntW(L"LvlEditor", key, def, g.iniPath.c_str())); }
void IniSetInt(const wchar_t* key, int v) { WritePrivateProfileStringW(L"LvlEditor", key, std::to_wstring(v).c_str(), g.iniPath.c_str()); }
std::wstring IniStr(const wchar_t* key) {
    wchar_t b[MAX_PATH * 2] = {};
    GetPrivateProfileStringW(L"LvlEditor", key, L"", b, MAX_PATH * 2, g.iniPath.c_str());
    return b;
}
void IniSetStr(const wchar_t* key, const std::wstring& v) { WritePrivateProfileStringW(L"LvlEditor", key, v.c_str(), g.iniPath.c_str()); }

struct Toggle { UINT id; bool ViewOptions::*field; const wchar_t* key; };
const Toggle kToggles[] = {
    {ID_V_TERRAIN, &ViewOptions::terrain, L"Terrain"}, {ID_V_TERRAINLIGHT, &ViewOptions::terrainLight, L"TerrainLight"},
    {ID_V_OBJECTS, &ViewOptions::objects, L"Objects"}, {ID_V_DUMMIES, &ViewOptions::dummies, L"Dummies"},
    {ID_V_WATER, &ViewOptions::water, L"Water"}, {ID_V_SKY, &ViewOptions::sky, L"Sky"}, {ID_V_FOG, &ViewOptions::fog, L"Fog"},
    {ID_V_REGIONS, &ViewOptions::regions, L"Regions"}, {ID_V_BARRIERS, &ViewOptions::barriers, L"Barriers"},
    {ID_V_HINTS, &ViewOptions::hints, L"Hints"}, {ID_V_PATHS, &ViewOptions::paths, L"Paths"},
    {ID_V_PLANNING, &ViewOptions::planning, L"Planning"}, {ID_V_HARDPOINTS, &ViewOptions::hardpoints, L"Hardpoints"},
    {ID_V_LABELS, &ViewOptions::labels, L"Labels"}, {ID_V_BOUNDS, &ViewOptions::bounds, L"Bounds"},
    {ID_V_WIREFRAME, &ViewOptions::wireframe, L"Wireframe"}, {ID_V_GRID, &ViewOptions::grid, L"Grid"}, {ID_V_HUD, &ViewOptions::hud, L"Hud"},
};

void LoadSettings() {
    wchar_t exe[MAX_PATH];
    GetModuleFileNameW(nullptr, exe, MAX_PATH);
    g.iniPath = Folder(exe) + L"\\LvlEditor.ini";
    for (auto& t : kToggles) g.view_.*t.field = IniInt(t.key, g.view_.*t.field ? 1 : 0) != 0;
    g.view_.drawDistance = float(IniInt(L"DrawDistance", 3000));
    g.view_.labelDistance = float(IniInt(L"LabelDistance", 250));
    g.loadOpt.autoCommon = IniInt(L"AutoCommon", 1) != 0;
    g.loadOpt.autoSides = IniInt(L"AutoSides", 1) != 0;
    g.leftWidth = std::max(150, IniInt(L"LeftWidth", 330));
    g.showHelp = IniInt(L"ShowHelp", 1) != 0;
}

void SaveSettings() {
    for (auto& t : kToggles) IniSetInt(t.key, g.view_.*t.field ? 1 : 0);
    IniSetInt(L"DrawDistance", int(g.view_.drawDistance));
    IniSetInt(L"LabelDistance", int(g.view_.labelDistance));
    IniSetInt(L"AutoCommon", g.loadOpt.autoCommon);
    IniSetInt(L"AutoSides", g.loadOpt.autoSides);
    IniSetInt(L"LeftWidth", g.leftWidth);
    IniSetInt(L"ShowHelp", g.showHelp);
}

// ---- menus ----------------------------------------------------------------------------------------
void UpdateMenu() {
    for (auto& t : kToggles) CheckMenuItem(g.menu, t.id, (g.view_.*t.field) ? MF_CHECKED : MF_UNCHECKED);
    CheckMenuItem(g.menu, ID_OPT_COMMON, g.loadOpt.autoCommon ? MF_CHECKED : MF_UNCHECKED);
    CheckMenuItem(g.menu, ID_OPT_SIDES, g.loadOpt.autoSides ? MF_CHECKED : MF_UNCHECKED);
    const int dists[] = {1000, 2000, 4000, 8000};
    for (int i = 0; i < 4; ++i) CheckMenuItem(g.menu, ID_DIST_1000 + i, int(g.view_.drawDistance) == dists[i] ? MF_CHECKED : MF_UNCHECKED);
    const int lbl[] = {100, 250, 500, 1000};
    for (int i = 0; i < 4; ++i) CheckMenuItem(g.menu, ID_LBL_100 + i, int(g.view_.labelDistance) == lbl[i] ? MF_CHECKED : MF_UNCHECKED);
    EnableMenuItem(g.menu, ID_RELOAD, g.loaded ? MF_ENABLED : MF_GRAYED);
    EnableMenuItem(g.menu, ID_ADDRES, g.loaded ? MF_ENABLED : MF_GRAYED);
}

HMENU BuildMenu() {
    HMENU bar = CreateMenu();
    HMENU file = CreatePopupMenu();
    AppendMenuW(file, MF_STRING, ID_OPEN, L"&Open map .lvl...\tCtrl+O");
    AppendMenuW(file, MF_STRING, ID_ADDRES, L"&Add resource .lvl (side, common)...\tCtrl+Shift+O");
    AppendMenuW(file, MF_STRING, ID_RELOAD, L"&Reload\tF5");
    AppendMenuW(file, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(file, MF_STRING, ID_EXIT, L"E&xit");
    AppendMenuW(bar, MF_POPUP, UINT_PTR(file), L"&File");

    HMENU view = CreatePopupMenu();
    AppendMenuW(view, MF_STRING, ID_V_TERRAIN, L"&Terrain\tCtrl+1");
    AppendMenuW(view, MF_STRING, ID_V_TERRAINLIGHT, L"Terrain &lighting (baked colours)");
    AppendMenuW(view, MF_STRING, ID_V_OBJECTS, L"&Objects (props, buildings)\tCtrl+2");
    AppendMenuW(view, MF_STRING, ID_V_DUMMIES, L"&Dummies (objects without geometry)\tCtrl+3");
    AppendMenuW(view, MF_STRING, ID_V_WATER, L"&Water\tCtrl+4");
    AppendMenuW(view, MF_STRING, ID_V_SKY, L"S&ky\tCtrl+5");
    AppendMenuW(view, MF_STRING, ID_V_FOG, L"&Fog\tF4");
    AppendMenuW(view, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(view, MF_STRING, ID_V_REGIONS, L"&Regions\tCtrl+6");
    AppendMenuW(view, MF_STRING, ID_V_BARRIERS, L"&Barriers\tCtrl+7");
    AppendMenuW(view, MF_STRING, ID_V_HINTS, L"AI &hint nodes\tCtrl+8");
    AppendMenuW(view, MF_STRING, ID_V_PATHS, L"&Paths (spawn paths)\tCtrl+9");
    AppendMenuW(view, MF_STRING, ID_V_PLANNING, L"AI pla&nning graph\tCtrl+0");
    AppendMenuW(view, MF_STRING, ID_V_HARDPOINTS, L"Model hard&points");
    AppendMenuW(view, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(view, MF_STRING, ID_V_LABELS, L"&Labels\tF2");
    AppendMenuW(view, MF_STRING, ID_V_BOUNDS, L"Bounding bo&xes");
    AppendMenuW(view, MF_STRING, ID_V_WIREFRAME, L"Wire&frame\tF3");
    AppendMenuW(view, MF_STRING, ID_V_GRID, L"&Grid (64 units)");
    AppendMenuW(view, MF_STRING, ID_V_HUD, L"&HUD text\tF6");
    HMENU dist = CreatePopupMenu();
    AppendMenuW(dist, MF_STRING, ID_DIST_1000, L"1000");
    AppendMenuW(dist, MF_STRING, ID_DIST_2000, L"2000");
    AppendMenuW(dist, MF_STRING, ID_DIST_4000, L"4000");
    AppendMenuW(dist, MF_STRING, ID_DIST_8000, L"8000");
    AppendMenuW(view, MF_POPUP, UINT_PTR(dist), L"Draw &distance");
    HMENU lbl = CreatePopupMenu();
    AppendMenuW(lbl, MF_STRING, ID_LBL_100, L"100");
    AppendMenuW(lbl, MF_STRING, ID_LBL_250, L"250");
    AppendMenuW(lbl, MF_STRING, ID_LBL_500, L"500");
    AppendMenuW(lbl, MF_STRING, ID_LBL_1000, L"1000");
    AppendMenuW(view, MF_POPUP, UINT_PTR(lbl), L"Label distanc&e");
    AppendMenuW(bar, MF_POPUP, UINT_PTR(view), L"&View");

    HMENU cam = CreatePopupMenu();
    AppendMenuW(cam, MF_STRING, ID_CAM_RESET, L"&Reset view\tHome");
    AppendMenuW(cam, MF_STRING, ID_CAM_TOP, L"&Top-down overview\tEnd");
    AppendMenuW(cam, MF_STRING, ID_CAM_FOCUS, L"&Focus selection\tF");
    AppendMenuW(cam, MF_STRING, ID_CAM_FASTER, L"F&aster\tPage Up / wheel");
    AppendMenuW(cam, MF_STRING, ID_CAM_SLOWER, L"&Slower\tPage Down / wheel");
    AppendMenuW(bar, MF_POPUP, UINT_PTR(cam), L"&Camera");

    HMENU opt = CreatePopupMenu();
    AppendMenuW(opt, MF_STRING, ID_OPT_COMMON, L"Also load &common.lvl (com_ classes: command posts, droids...)");
    AppendMenuW(opt, MF_STRING, ID_OPT_SIDES, L"Also load &SIDE files for rep_ / cis_ / imp_ / all_ classes");
    AppendMenuW(bar, MF_POPUP, UINT_PTR(opt), L"&Options");

    HMENU help = CreatePopupMenu();
    AppendMenuW(help, MF_STRING, ID_HELP_KEYS, L"&Controls\tF1");
    AppendMenuW(help, MF_STRING, ID_HELP_LOG, L"&Load report");
    AppendMenuW(help, MF_STRING, ID_HELP_ABOUT, L"&About");
    AppendMenuW(bar, MF_POPUP, UINT_PTR(help), L"&Help");
    return bar;
}

HACCEL BuildAccel() {
    std::vector<ACCEL> a = {
        {FCONTROL | FVIRTKEY, 'O', ID_OPEN}, {FCONTROL | FSHIFT | FVIRTKEY, 'O', ID_ADDRES}, {FVIRTKEY, VK_F5, ID_RELOAD},
        {FCONTROL | FVIRTKEY, '1', ID_V_TERRAIN}, {FCONTROL | FVIRTKEY, '2', ID_V_OBJECTS}, {FCONTROL | FVIRTKEY, '3', ID_V_DUMMIES},
        {FCONTROL | FVIRTKEY, '4', ID_V_WATER}, {FCONTROL | FVIRTKEY, '5', ID_V_SKY}, {FCONTROL | FVIRTKEY, '6', ID_V_REGIONS},
        {FCONTROL | FVIRTKEY, '7', ID_V_BARRIERS}, {FCONTROL | FVIRTKEY, '8', ID_V_HINTS}, {FCONTROL | FVIRTKEY, '9', ID_V_PATHS},
        {FCONTROL | FVIRTKEY, '0', ID_V_PLANNING}, {FVIRTKEY, VK_F2, ID_V_LABELS}, {FVIRTKEY, VK_F3, ID_V_WIREFRAME},
        {FVIRTKEY, VK_F4, ID_V_FOG}, {FVIRTKEY, VK_F6, ID_V_HUD}, {FVIRTKEY, VK_F1, ID_HELP_KEYS},
    };
    return CreateAcceleratorTableW(a.data(), int(a.size()));
}

// ---- property list -----------------------------------------------------------------------------------
void ShowProps(const std::vector<KeyValue>& props) {
    SendMessageW(g.props, WM_SETREDRAW, FALSE, 0);
    ListView_DeleteAllItems(g.props);
    int row = 0;
    for (auto& p : props) {
        std::wstring k = W(p.key), v = W(p.value);
        LVITEMW it{};
        it.mask = LVIF_TEXT;
        it.iItem = row;
        it.pszText = &k[0];
        ListView_InsertItem(g.props, &it);
        ListView_SetItemText(g.props, row, 1, &v[0]);
        ++row;
    }
    SendMessageW(g.props, WM_SETREDRAW, TRUE, 0);
}

void ShowMapInfo() {
    std::vector<KeyValue> p;
    const Scene& s = g.scene;
    p.push_back({"Map file", U8(g.mapPath)});
    for (auto& f : g.res.Files()) p.push_back({"Loaded file", U8(f->FilePath()) + "  (" + lvl::FormatSize(f->Bytes().size()) + ")"});
    for (auto& w : s.worlds) p.push_back({"World " + w.name, Fmt("terrain %s, sky %s, %d objects, %d regions, %d barriers, %d hints", w.terrainName.c_str(), w.skyName.c_str(), w.instances, w.regions, w.barriers, w.hints)});
    const Terrain& t = s.terrain;
    if (t.present) {
        p.push_back({"Terrain", t.name});
        p.push_back({"Terrain size", Fmt("%d x %d cells of %.1f units (%.0f x %.0f)", t.gridSize, t.gridSize, t.gridUnit, t.gridSize * t.gridUnit, t.gridSize * t.gridUnit)});
        p.push_back({"Terrain heights", Fmt("%.1f .. %.1f (scale %.3f)", t.min.y, t.max.y, t.heightScale)});
        p.push_back({"Terrain patches", std::to_string(t.patches.size())});
        for (size_t i = 0; i < t.layers.size(); ++i)
            if (!t.layers[i].texture.empty())
                p.push_back({Fmt("Terrain layer %zu", i), Fmt("%s  (tile %.1f, axis %d)%s", t.layers[i].texture.c_str(), t.layers[i].scale, t.layers[i].axis, g.res.Texture(t.layers[i].texture) ? "" : "  - texture missing")});
        for (auto& d : t.detailTextures) p.push_back({"Detail texture", d});
        if (!t.water.empty()) p.push_back({"Water", Fmt("height %.2f, texture %s, %zu patches", t.waterHeight, t.waterTexture.c_str(), t.water.size())});
    }
    p.push_back({"Models loaded", std::to_string(s.models.size())});
    p.push_back({"Textures used", std::to_string(g.renderer.TextureCount())});
    p.push_back({"Paths", std::to_string(s.paths.size())});
    p.push_back({"Planning hubs / connections", Fmt("%zu / %zu", s.hubs.size(), s.arcs.size())});
    if (!s.sky.name.empty()) {
        p.push_back({"Sky", s.sky.name});
        for (auto& m : s.sky.domeModels) p.push_back({"Sky dome model", m});
        for (auto& c : s.sky.config) p.push_back({"sky: " + c.key, c.value});
    }
    for (auto& l : s.log) p.push_back({"Note", l});
    ShowProps(p);
}

// ---- tree -------------------------------------------------------------------------------------------
LPARAM ObjParam(ObjKind k, int i) { return LPARAM((uint32_t(k) << 24) | uint32_t(i & 0xffffff)); }
const LPARAM kMapInfoParam = LPARAM(0xfe000000u);
const LPARAM kGroupParam = LPARAM(0xff000000u);

HTREEITEM AddItem(HTREEITEM parent, const std::string& text, LPARAM param) {
    std::wstring t = W(text);
    TVINSERTSTRUCTW is{};
    is.hParent = parent;
    is.hInsertAfter = TVI_LAST;
    is.item.mask = TVIF_TEXT | TVIF_PARAM;
    is.item.pszText = &t[0];
    is.item.lParam = param;
    return HTREEITEM(SendMessageW(g.tree, TVM_INSERTITEMW, 0, LPARAM(&is)));
}

void RebuildTree() {
    g.syncingTree = true;
    SendMessageW(g.tree, WM_SETREDRAW, FALSE, 0);
    TreeView_DeleteAllItems(g.tree);
    g.treeItems.clear();
    if (!g.loaded) {
        SendMessageW(g.tree, WM_SETREDRAW, TRUE, 0);
        g.syncingTree = false;
        return;
    }
    wchar_t fb[256] = {};
    GetWindowTextW(g.filter, fb, 256);
    std::string filter = Lower(U8(fb));
    auto match = [&](const std::string& a, const std::string& b = std::string()) {
        return filter.empty() || Lower(a).find(filter) != std::string::npos || Lower(b).find(filter) != std::string::npos;
    };
    const Scene& s = g.scene;
    AddItem(TVI_ROOT, "Map: " + (s.worlds.empty() ? U8(FileName(g.mapPath)) : s.worlds[0].name), kMapInfoParam);

    // objects grouped by class
    std::map<std::string, std::vector<int>> byClass;
    for (size_t i = 0; i < s.instances.size(); ++i)
        if (match(s.instances[i].name, s.instances[i].cls)) byClass[s.instances[i].cls].push_back(int(i));
    size_t nObj = 0;
    for (auto& [k, v] : byClass) nObj += v.size();
    HTREEITEM objs = AddItem(TVI_ROOT, Fmt("Objects (%zu)", nObj), kGroupParam);
    for (auto& [cls, list] : byClass) {
        const Instance& first = s.instances[size_t(list[0])];
        std::string tag = !first.classFound ? "  [class not loaded]" : first.model < 0 ? (first.geometry.empty() ? "  [dummy]" : "  [model missing]") : "";
        HTREEITEM ci = AddItem(objs, Fmt("%s (%zu)%s", cls.c_str(), list.size(), tag.c_str()), kGroupParam);
        for (int i : list) {
            const Instance& in = s.instances[size_t(i)];
            g.treeItems[{int(ObjKind::Instance), i}] = AddItem(ci, in.name.empty() ? Fmt("(unnamed #%d)", i) : in.name, ObjParam(ObjKind::Instance, i));
        }
    }
    if (!filter.empty()) TreeView_Expand(g.tree, objs, TVE_EXPAND);

    auto group = [&](ObjKind kind, const char* title, size_t count, auto nameOf) {
        std::vector<int> list;
        for (size_t i = 0; i < count; ++i)
            if (match(nameOf(int(i)))) list.push_back(int(i));
        if (list.empty() && !filter.empty()) return;
        HTREEITEM gi = AddItem(TVI_ROOT, Fmt("%s (%zu)", title, list.size()), kGroupParam);
        for (int i : list) g.treeItems[{int(kind), i}] = AddItem(gi, nameOf(i), ObjParam(kind, i));
        if (!filter.empty()) TreeView_Expand(g.tree, gi, TVE_EXPAND);
    };
    group(ObjKind::Region, "Regions", s.regions.size(), [&](int i) { return s.regions[size_t(i)].name + "  (" + s.regions[size_t(i)].shape + ")"; });
    group(ObjKind::Barrier, "Barriers", s.barriers.size(), [&](int i) { return s.barriers[size_t(i)].name; });
    group(ObjKind::Hint, "AI hint nodes", s.hints.size(), [&](int i) { return s.hints[size_t(i)].name + "  [" + s.hints[size_t(i)].type + "]"; });
    group(ObjKind::PathNode, "Paths", s.paths.size(), [&](int i) { return s.paths[size_t(i)].name + Fmt("  (%zu points)", s.paths[size_t(i)].points.size()); });
    group(ObjKind::Hub, "Planning hubs", s.hubs.size(), [&](int i) { return s.hubs[size_t(i)].name; });
    SendMessageW(g.tree, WM_SETREDRAW, TRUE, 0);
    g.syncingTree = false;
}

void SelectItem(const Selection& s, bool fromTree) {
    g.sel = s;
    if (!s.Valid()) {
        ShowProps({});
        return;
    }
    std::vector<KeyValue> props;
    Describe(g.scene, s.kind, s.index, props);
    ShowProps(props);
    if (!fromTree) {
        auto it = g.treeItems.find({int(s.kind), s.index});
        if (it != g.treeItems.end()) {
            g.syncingTree = true;
            TreeView_SelectItem(g.tree, it->second);
            TreeView_EnsureVisible(g.tree, it->second);
            g.syncingTree = false;
        }
    }
}

// ---- camera -------------------------------------------------------------------------------------------
void ResetCamera() {
    const Scene& s = g.scene;
    // centre on where the objects are (the playable area), not on the whole terrain
    Vec3 c(0, 0, 0);
    int n = 0;
    for (auto& in : s.instances) { c += in.xf.TranslationPart(); ++n; }
    if (n) c = c * (1.f / float(n));
    else c = (s.min + s.max) * 0.5f;
    float ground;
    if (s.terrain.HeightAt(c.x, c.z, ground)) c.y = ground;
    g.cam.pos = c + Vec3(0, 120, -220);
    float h;
    if (s.terrain.HeightAt(g.cam.pos.x, g.cam.pos.z, h) && g.cam.pos.y < h + 30) g.cam.pos.y = h + 30;
    g.cam.LookAt(c);
}

void TopDownCamera() {
    const Scene& s = g.scene;
    float half = s.terrain.present ? s.terrain.gridSize * s.terrain.gridUnit * 0.5f : 1000.f;
    Vec3 c(0, 0, 0);
    int n = 0;
    for (auto& in : s.instances) { c += in.xf.TranslationPart(); ++n; }
    if (n) c = c * (1.f / float(n));
    g.cam.pos = Vec3(c.x, s.max.y + std::min(half, 900.f), c.z - 1.f);
    g.cam.yaw = 0;
    g.cam.pitch = -1.55f;
}

void FocusSelection() {
    if (!g.sel.Valid()) return;
    Mat4 xf;
    Vec3 mn, mx;
    ObjectBounds(g.scene, g.sel.kind, g.sel.index, xf, mn, mx);
    Vec3 center = (g.sel.kind == ObjKind::PathNode || g.sel.kind == ObjKind::Hub) ? (mn + mx) * 0.5f : xf.Point((mn + mx) * 0.5f);
    float r = std::max(2.f, Length(mx - mn) * 0.5f);
    float dist = std::min(1500.f, r / std::tan(g.cam.fovY * 0.5f) + 2.f);
    Vec3 dir = g.cam.Forward();
    if (dir.y > -0.25f) dir = Normalize(Vec3(dir.x, -0.35f, dir.z));
    g.cam.pos = center - dir * dist;
    g.cam.LookAt(center);
    if (g.cam.speed < r * 0.5f) g.cam.speed = std::min(400.f, std::max(10.f, r));
}

// ---- loading ---------------------------------------------------------------------------------------------
void SetStatus(int part, const std::wstring& text) { SendMessageW(g.status, SB_SETTEXTW, WPARAM(part), LPARAM(text.c_str())); }

bool OpenMap(const std::wstring& path, bool keepCamera = false) {
    HCURSOR old = SetCursor(LoadCursor(nullptr, IDC_WAIT));
    SetStatus(0, L"Loading " + FileName(path) + L" ...");
    UpdateWindow(g.status);
    g.renderer.SetScene(nullptr, nullptr);
    g.loadOpt.extraFiles = g.extraFiles;
    std::string err;
    Camera saved = g.cam;
    auto t0 = std::chrono::steady_clock::now();
    bool ok = LoadMap(path, g.res, g.scene, g.loadOpt, err);
    SetCursor(old);
    if (!ok) {
        g.loaded = false;
        g.scene = Scene{};
        g.res.Clear();
        RebuildTree();
        ShowProps({});
        SetStatus(0, L"Could not open " + FileName(path));
        MessageBoxW(g.main, (L"Could not open\n" + path + L"\n\n" + W(err)).c_str(), kTitle, MB_ICONWARNING);
        UpdateMenu();
        return false;
    }
    g.loaded = true;
    g.mapPath = path;
    g.sel = Selection{};
    if (g.rendererOk) g.renderer.SetScene(&g.scene, &g.res);
    double secs = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    RebuildTree();
    ShowMapInfo();
    if (keepCamera) g.cam = saved;
    else ResetCamera();
    IniSetStr(L"LastMap", path);
    SetWindowTextW(g.main, (FileName(path) + L" - " + kTitle).c_str());
    SetStatus(0, W(Fmt("%s: %zu objects, %zu models, %zu files, loaded in %.1f s", U8(FileName(path)).c_str(), g.scene.instances.size(), g.scene.models.size(), g.res.Files().size(), secs)));
    UpdateMenu();
    SetFocus(g.view);
    return true;
}

std::wstring DefaultFolder() {
    std::wstring last = IniStr(L"LastMap");
    if (!last.empty()) return Folder(last);
    wchar_t env[MAX_PATH] = {};
    if (GetEnvironmentVariableW(L"SWBF_GAMEDATA", env, MAX_PATH)) return std::wstring(env) + L"\\Data\\_LVL_PC";
    return L"C:\\Program Files (x86)\\Steam\\steamapps\\common\\Star Wars Battlefront (Classic 2004)\\GameData\\Data\\_LVL_PC";
}

std::wstring AskFile(const wchar_t* title) {
    wchar_t buf[MAX_PATH * 4] = {};
    std::wstring dir = DefaultFolder();
    OPENFILENAMEW of{};
    of.lStructSize = sizeof of;
    of.hwndOwner = g.main;
    of.lpstrFilter = L"Battlefront level files (*.lvl)\0*.lvl\0All files\0*.*\0";
    of.lpstrFile = buf;
    of.nMaxFile = MAX_PATH * 4;
    of.lpstrInitialDir = dir.c_str();
    of.lpstrTitle = title;
    of.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
    return GetOpenFileNameW(&of) ? buf : L"";
}

void ShowControls() {
    MessageBoxW(g.main,
        L"Camera\n"
        L"  Right mouse button (hold) + mouse: look around\n"
        L"  W / A / S / D: fly forward / left / back / right\n"
        L"  Q / E (or Ctrl / Space): down / up\n"
        L"  Shift: 4x faster,  Alt: 4x slower\n"
        L"  Mouse wheel or Page Up / Down: change speed\n"
        L"  Middle mouse button (hold): pan\n"
        L"  Arrow keys: turn\n"
        L"  Home: reset view,  End: top-down overview\n\n"
        L"Selection\n"
        L"  Left click: select the object under the cursor\n"
        L"  Double click / F: fly to the selection\n"
        L"  The tree on the left lists every object; type in the box above it to filter.\n\n"
        L"Display\n"
        L"  Ctrl+1..0: terrain, objects, dummies, water, sky, regions, barriers, AI hints, paths, planning\n"
        L"  F2 labels, F3 wireframe, F4 fog, F5 reload, F6 HUD\n\n"
        L"Missing models? Command posts and droids live in Common\\ENG\\common.lvl, unit and vehicle\n"
        L"classes in SIDE\\*.lvl. Both are loaded automatically when found next to the map\n"
        L"(Options menu); use File > Add resource .lvl for anything else.",
        L"LvlEditor controls", MB_ICONINFORMATION);
}

void Command(UINT id) {
    for (auto& t : kToggles)
        if (t.id == id) {
            g.view_.*t.field = !(g.view_.*t.field);
            UpdateMenu();
            SaveSettings();
            return;
        }
    switch (id) {
    case ID_OPEN: {
        std::wstring p = AskFile(L"Open map .lvl");
        if (!p.empty()) { g.extraFiles.clear(); OpenMap(p); }
        break;
    }
    case ID_ADDRES: {
        if (!g.loaded) break;
        std::wstring p = AskFile(L"Add resource .lvl (classes, models and textures used by the map)");
        if (!p.empty()) { g.extraFiles.push_back(p); OpenMap(g.mapPath, true); }
        break;
    }
    case ID_RELOAD:
        if (g.loaded) OpenMap(g.mapPath, true);
        break;
    case ID_EXIT: PostMessageW(g.main, WM_CLOSE, 0, 0); break;
    case ID_CAM_RESET: if (g.loaded) ResetCamera(); break;
    case ID_CAM_TOP: if (g.loaded) TopDownCamera(); break;
    case ID_CAM_FOCUS: FocusSelection(); break;
    case ID_CAM_FASTER: g.cam.speed = std::min(2000.f, g.cam.speed * 1.5f); break;
    case ID_CAM_SLOWER: g.cam.speed = std::max(1.f, g.cam.speed / 1.5f); break;
    case ID_DIST_1000: case ID_DIST_2000: case ID_DIST_4000: case ID_DIST_8000:
        g.view_.drawDistance = float(1000 << (id - ID_DIST_1000));
        UpdateMenu();
        SaveSettings();
        break;
    case ID_LBL_100: case ID_LBL_250: case ID_LBL_500: case ID_LBL_1000: {
        const float v[] = {100, 250, 500, 1000};
        g.view_.labelDistance = v[id - ID_LBL_100];
        UpdateMenu();
        SaveSettings();
        break;
    }
    case ID_OPT_COMMON:
        g.loadOpt.autoCommon = !g.loadOpt.autoCommon;
        UpdateMenu();
        SaveSettings();
        if (g.loaded) OpenMap(g.mapPath, true);
        break;
    case ID_OPT_SIDES:
        g.loadOpt.autoSides = !g.loadOpt.autoSides;
        UpdateMenu();
        SaveSettings();
        if (g.loaded) OpenMap(g.mapPath, true);
        break;
    case ID_HELP_KEYS: ShowControls(); break;
    case ID_HELP_LOG: {
        std::wstring t;
        for (auto& l : g.scene.log) t += W(l) + L"\n";
        MessageBoxW(g.main, t.empty() ? L"Nothing to report." : t.c_str(), L"Load report", MB_ICONINFORMATION);
        break;
    }
    case ID_HELP_ABOUT:
        MessageBoxW(g.main, (std::wstring(L"SWBF LvlEditor - part of SWBF Enhancement\n\nRenders Star Wars Battlefront (2004) maps from their munged .lvl files.\nGPU: ") + W(g.renderer.DeviceName())).c_str(), kTitle, MB_ICONINFORMATION);
        break;
    default: break;
    }
}

// ---- layout ---------------------------------------------------------------------------------------------
void Layout() {
    if (!g.status || !g.view) return;
    RECT rc;
    GetClientRect(g.main, &rc);
    SendMessageW(g.status, WM_SIZE, 0, 0);
    RECT sr;
    GetWindowRect(g.status, &sr);
    int sh = sr.bottom - sr.top;
    int w = rc.right, h = rc.bottom - sh;
    int left = std::min(g.leftWidth, std::max(150, w - 200));
    int filterH = 24, treeH = (h - filterH) * 58 / 100;
    MoveWindow(g.filter, 0, 0, left, filterH, TRUE);
    MoveWindow(g.tree, 0, filterH, left, treeH, TRUE);
    MoveWindow(g.props, 0, filterH + treeH + 4, left, h - filterH - treeH - 4, TRUE);
    MoveWindow(g.view, left + 5, 0, std::max(1, w - left - 5), std::max(1, h), TRUE);
    int parts[4] = {w - 620, w - 400, w - 120, -1};
    SendMessageW(g.status, SB_SETPARTS, 4, LPARAM(parts));
    ListView_SetColumnWidth(g.props, 0, left * 2 / 5);
    ListView_SetColumnWidth(g.props, 1, left * 3 / 5 - 22);
}

// ---- view window -------------------------------------------------------------------------------------------
LRESULT CALLBACK ViewProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_SIZE:
        if (g.rendererOk) g.renderer.Resize(LOWORD(lp), HIWORD(lp));
        return 0;
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(hwnd, &ps);
        if (!g.rendererOk) {
            RECT rc;
            GetClientRect(hwnd, &rc);
            FillRect(dc, &rc, HBRUSH(GetStockObject(GRAY_BRUSH)));
            DrawTextW(dc, L"Direct3D 9 could not be initialised.", -1, &rc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        }
        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_RBUTTONDOWN:
        SetFocus(hwnd);
        g.looking = true;
        GetCursorPos(&g.lookAnchor);
        SetCapture(hwnd);
        ShowCursor(FALSE);
        return 0;
    case WM_RBUTTONUP:
        if (g.looking) {
            g.looking = false;
            if (!g.panning) ReleaseCapture();
            ShowCursor(TRUE);
        }
        return 0;
    case WM_MBUTTONDOWN:
        SetFocus(hwnd);
        g.panning = true;
        g.lastMouse = {short(LOWORD(lp)), short(HIWORD(lp))};
        SetCapture(hwnd);
        return 0;
    case WM_MBUTTONUP:
        g.panning = false;
        if (!g.looking) ReleaseCapture();
        return 0;
    case WM_CAPTURECHANGED:
        if (g.looking) { g.looking = false; ShowCursor(TRUE); }
        g.panning = false;
        return 0;
    case WM_MOUSEMOVE: {
        POINT p{short(LOWORD(lp)), short(HIWORD(lp))};
        if (g.looking) {
            POINT c;
            GetCursorPos(&c);
            int dx = c.x - g.lookAnchor.x, dy = c.y - g.lookAnchor.y;
            if (dx || dy) {
                g.cam.yaw -= float(dx) * 0.0035f;   // right-handed world: turning right lowers yaw
                g.cam.pitch = std::max(-1.55f, std::min(1.55f, g.cam.pitch - float(dy) * 0.0035f));
                SetCursorPos(g.lookAnchor.x, g.lookAnchor.y);
            }
        } else if (g.panning) {
            float dx = float(p.x - g.lastMouse.x), dy = float(p.y - g.lastMouse.y);
            float s = std::max(0.05f, g.cam.speed * 0.01f);
            Vec3 up = Cross(g.cam.Right(), g.cam.Forward());
            g.cam.pos += g.cam.Right() * (-dx * s) + up * (dy * s);
            g.lastMouse = p;
        } else if (g.loaded && GetTickCount() - g.lastHover > 50) {
            g.lastHover = GetTickCount();
            Vec3 o, d, hit;
            g.renderer.ScreenRay(g.cam, p.x, p.y, o, d);
            g.cursorValid = g.renderer.TerrainHit(o, d, hit);
            g.cursorWorld = hit;
        }
        return 0;
    }
    case WM_MOUSEWHEEL: {
        int z = GET_WHEEL_DELTA_WPARAM(wp);
        g.cam.speed = std::max(1.f, std::min(2000.f, g.cam.speed * (z > 0 ? 1.25f : 0.8f)));
        return 0;
    }
    case WM_LBUTTONDOWN: {
        SetFocus(hwnd);
        if (!g.loaded) return 0;
        PickResult r = g.renderer.Pick(g.cam, g.view_, short(LOWORD(lp)), short(HIWORD(lp)));
        SelectItem(r.sel, false);
        return 0;
    }
    case WM_LBUTTONDBLCLK:
        if (g.loaded) {
            PickResult r = g.renderer.Pick(g.cam, g.view_, short(LOWORD(lp)), short(HIWORD(lp)));
            if (r.sel.Valid()) {
                SelectItem(r.sel, false);
                FocusSelection();
            }
        }
        return 0;
    case WM_KEYDOWN:
        switch (wp) {
        case 'F': FocusSelection(); return 0;
        case VK_HOME: Command(ID_CAM_RESET); return 0;
        case VK_END: Command(ID_CAM_TOP); return 0;
        case VK_PRIOR: Command(ID_CAM_FASTER); return 0;
        case VK_NEXT: Command(ID_CAM_SLOWER); return 0;
        case VK_ESCAPE: SelectItem(Selection{}, false); return 0;
        case 'H': g.showHelp = !g.showHelp; SaveSettings(); return 0;
        default: break;
        }
        return 0;
    case WM_GETDLGCODE: return DLGC_WANTALLKEYS;
    default: break;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

// ---- main window ---------------------------------------------------------------------------------------------
LRESULT CALLBACK FilterProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR, DWORD_PTR) {
    if (msg == WM_KEYDOWN && wp == VK_RETURN) { SetFocus(g.tree); return 0; }
    if (msg == WM_CHAR && wp == VK_RETURN) return 0;
    return DefSubclassProc(hwnd, msg, wp, lp);
}

LRESULT CALLBACK MainProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_CREATE: {
        g.main = hwnd;
        HINSTANCE inst = g.inst;
        g.uiFont = CreateFontW(-12, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
        g.filter = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"", WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL, 0, 0, 10, 10, hwnd, HMENU(ID_FILTER), inst, nullptr);
        SendMessageW(g.filter, EM_SETCUEBANNER, TRUE, LPARAM(L"Filter objects (name or class)..."));
        SetWindowSubclass(g.filter, FilterProc, 1, 0);
        g.tree = CreateWindowExW(WS_EX_CLIENTEDGE, WC_TREEVIEWW, L"", WS_CHILD | WS_VISIBLE | TVS_HASLINES | TVS_HASBUTTONS | TVS_LINESATROOT | TVS_SHOWSELALWAYS,
                                 0, 0, 10, 10, hwnd, HMENU(ID_TREE), inst, nullptr);
        g.props = CreateWindowExW(WS_EX_CLIENTEDGE, WC_LISTVIEWW, L"", WS_CHILD | WS_VISIBLE | LVS_REPORT | LVS_NOSORTHEADER | LVS_SHOWSELALWAYS,
                                  0, 0, 10, 10, hwnd, HMENU(ID_PROPS), inst, nullptr);
        ListView_SetExtendedListViewStyle(g.props, LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES | LVS_EX_LABELTIP | LVS_EX_DOUBLEBUFFER);
        LVCOLUMNW col{};
        col.mask = LVCF_TEXT | LVCF_WIDTH;
        col.cx = 120;
        col.pszText = const_cast<wchar_t*>(L"Property");
        ListView_InsertColumn(g.props, 0, &col);
        col.cx = 200;
        col.pszText = const_cast<wchar_t*>(L"Value");
        ListView_InsertColumn(g.props, 1, &col);
        g.status = CreateWindowExW(0, STATUSCLASSNAMEW, L"", WS_CHILD | WS_VISIBLE | SBARS_SIZEGRIP, 0, 0, 0, 0, hwnd, HMENU(ID_STATUS), inst, nullptr);
        for (HWND c : {g.filter, g.tree, g.props, g.status}) SendMessageW(c, WM_SETFONT, WPARAM(g.uiFont), TRUE);
        g.view = CreateWindowExW(0, L"LvlEditorView", L"", WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS, 0, 0, 10, 10, hwnd, nullptr, inst, nullptr);
        DragAcceptFiles(hwnd, TRUE);
        return 0;
    }
    case WM_SIZE:
        Layout();
        return 0;
    case WM_SETCURSOR: {
        POINT p;
        GetCursorPos(&p);
        ScreenToClient(hwnd, &p);
        if (HWND(wp) == hwnd && p.x >= g.leftWidth && p.x < g.leftWidth + 5) { SetCursor(LoadCursor(nullptr, IDC_SIZEWE)); return TRUE; }
        break;
    }
    case WM_LBUTTONDOWN: {
        int x = short(LOWORD(lp));
        if (x >= g.leftWidth - 2 && x < g.leftWidth + 7) { g.dragSplitter = true; SetCapture(hwnd); }
        return 0;
    }
    case WM_MOUSEMOVE:
        if (g.dragSplitter) {
            RECT rc;
            GetClientRect(hwnd, &rc);
            g.leftWidth = std::max(150, std::min(int(rc.right) - 200, int(short(LOWORD(lp)))));
            Layout();
        }
        return 0;
    case WM_LBUTTONUP:
        if (g.dragSplitter) { g.dragSplitter = false; ReleaseCapture(); SaveSettings(); }
        return 0;
    case WM_COMMAND:
        if (LOWORD(wp) == ID_FILTER && HIWORD(wp) == EN_CHANGE) { RebuildTree(); return 0; }
        Command(LOWORD(wp));
        return 0;
    case WM_NOTIFY: {
        auto* nm = reinterpret_cast<NMHDR*>(lp);
        if (nm->hwndFrom == g.tree) {
            if (nm->code == TVN_SELCHANGEDW && !g.syncingTree) {
                auto* tv = reinterpret_cast<NMTREEVIEWW*>(lp);
                LPARAM p = tv->itemNew.lParam;
                if (p == kMapInfoParam) { g.sel = Selection{}; ShowMapInfo(); }
                else if ((uint32_t(p) >> 24) < uint32_t(ObjKind::Count)) {
                    Selection s;
                    s.kind = ObjKind(uint32_t(p) >> 24);
                    s.index = int(uint32_t(p) & 0xffffff);
                    SelectItem(s, true);
                }
            } else if (nm->code == NM_DBLCLK || (nm->code == TVN_KEYDOWN && reinterpret_cast<NMTVKEYDOWN*>(lp)->wVKey == VK_RETURN)) {
                if (g.sel.Valid()) { FocusSelection(); SetFocus(g.view); }
            }
        }
        return 0;
    }
    case WM_DROPFILES: {
        HDROP drop = HDROP(wp);
        wchar_t path[MAX_PATH * 4];
        if (DragQueryFileW(drop, 0, path, MAX_PATH * 4)) {
            // a second file dropped onto a loaded map that has no world of its own becomes a resource
            lvl::File probe;
            std::string err;
            bool isMap = true;
            if (g.loaded && probe.Load(path, err)) {
                isMap = false;
                probe.ForEach([&](const lvl::Chunk* c) { if (c->id == lvl::FourCC("wrld") || c->id == lvl::FourCC("tern")) isMap = true; });
            }
            if (isMap) { g.extraFiles.clear(); OpenMap(path); }
            else { g.extraFiles.push_back(path); OpenMap(g.mapPath, true); }
        }
        DragFinish(drop);
        return 0;
    }
    case WM_CLOSE:
        SaveSettings();
        DestroyWindow(hwnd);
        return 0;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    default: break;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

// ---- per-frame update -------------------------------------------------------------------------------------------
void Tick(float dt) {
    bool active = GetForegroundWindow() == g.main && (GetFocus() == g.view || g.looking);
    if (active) {
        auto down = [](int vk) { return (GetAsyncKeyState(vk) & 0x8000) != 0; };
        float speed = g.cam.speed;
        if (down(VK_SHIFT)) speed *= 4;
        if (down(VK_MENU)) speed *= 0.25f;
        Vec3 f = g.cam.Forward(), r = g.cam.Right();
        Vec3 move;
        if (down('W')) move += f;
        if (down('S')) move -= f;
        if (down('D')) move += r;
        if (down('A')) move -= r;
        if (down('E') || down(VK_SPACE)) move += Vec3(0, 1, 0);
        if (down('Q') || down(VK_CONTROL)) move -= Vec3(0, 1, 0);
        if (Length(move) > 0) g.cam.pos += Normalize(move) * (speed * dt);
        float turn = 1.6f * dt;
        if (down(VK_LEFT)) g.cam.yaw += turn;
        if (down(VK_RIGHT)) g.cam.yaw -= turn;
        if (down(VK_UP)) g.cam.pitch = std::min(1.55f, g.cam.pitch + turn);
        if (down(VK_DOWN)) g.cam.pitch = std::max(-1.55f, g.cam.pitch - turn);
    }
}

std::vector<std::string> HudLines() {
    std::vector<std::string> l;
    if (!g.loaded) {
        l.push_back("Open a map .lvl with File > Open (Ctrl+O) or drop one onto the window,");
        l.push_back("e.g. GameData\\Data\\_LVL_PC\\GEO\\geo1.lvl");
        return l;
    }
    const Scene& s = g.scene;
    l.push_back(Fmt("%s   %zu objects  %zu regions  %zu barriers  %zu hints  %zu paths", s.worlds.empty() ? "" : s.worlds[0].name.c_str(),
                    s.instances.size(), s.regions.size(), s.barriers.size(), s.hints.size(), s.paths.size()));
    l.push_back(Fmt("Camera %.1f, %.1f, %.1f   heading %.0f   speed %.0f", g.cam.pos.x, g.cam.pos.y, g.cam.pos.z,
                    std::fmod(-g.cam.yaw * 57.29578f + 720.f, 360.f), g.cam.speed));
    if (g.cursorValid) l.push_back(Fmt("Cursor on terrain %.1f, %.1f, %.1f", g.cursorWorld.x, g.cursorWorld.y, g.cursorWorld.z));
    if (g.sel.Valid()) {
        std::vector<KeyValue> props;
        std::string t = Describe(s, g.sel.kind, g.sel.index, props);
        Vec3 p = ObjectPosition(s, g.sel.kind, g.sel.index);
        l.push_back(Fmt("Selected: %s at %.1f, %.1f, %.1f", t.c_str(), p.x, p.y, p.z));
    }
    if (g.showHelp) {
        l.push_back("");
        l.push_back("Hold right mouse + WASD to fly, Q/E down/up, Shift fast, wheel = speed");
        l.push_back("Left click selects, F / double click flies to it, F1 all controls, H hides this");
    }
    return l;
}

} // namespace

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, PWSTR, int show) {
    g.inst = inst;
    INITCOMMONCONTROLSEX icc{sizeof icc, ICC_TREEVIEW_CLASSES | ICC_LISTVIEW_CLASSES | ICC_BAR_CLASSES};
    InitCommonControlsEx(&icc);
    LoadSettings();

    WNDCLASSEXW wc{sizeof wc};
    wc.lpfnWndProc = MainProc;
    wc.hInstance = inst;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hbrBackground = HBRUSH(COLOR_BTNFACE + 1);
    wc.lpszClassName = L"LvlEditorMain";
    wc.hIcon = LoadIcon(nullptr, IDI_APPLICATION);
    RegisterClassExW(&wc);
    WNDCLASSEXW vc{sizeof vc};
    vc.style = CS_DBLCLKS | CS_OWNDC;
    vc.lpfnWndProc = ViewProc;
    vc.hInstance = inst;
    vc.hCursor = LoadCursor(nullptr, IDC_CROSS);
    vc.lpszClassName = L"LvlEditorView";
    RegisterClassExW(&vc);

    g.menu = BuildMenu();
    g.accel = BuildAccel();
    HWND wnd = CreateWindowExW(0, L"LvlEditorMain", kTitle, WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, CW_USEDEFAULT, CW_USEDEFAULT, 1500, 950,
                               nullptr, g.menu, inst, nullptr);
    if (!wnd) return 1;
    Layout();
    ShowWindow(wnd, show);
    UpdateWindow(wnd);

    std::string err;
    g.rendererOk = g.renderer.Init(g.view, err);
    if (!g.rendererOk) MessageBoxW(wnd, (L"Direct3D 9 could not be initialised:\n" + W(err)).c_str(), kTitle, MB_ICONERROR);
    UpdateMenu();

    int argc = 0;
    wchar_t** argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (argv && argc > 1) OpenMap(argv[1]);
    else ShowProps({{"Start", "Open a map with File > Open (Ctrl+O)"}, {"Example", "GameData\\Data\\_LVL_PC\\GEO\\geo1.lvl"}});
    if (argv) LocalFree(argv);

    auto last = std::chrono::steady_clock::now();
    double fpsTime = 0;
    int frames = 0;
    MSG msg{};
    for (;;) {
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) {
                g.renderer.Shutdown();
                return int(msg.wParam);
            }
            // accelerators, but not while typing in the filter box
            if (msg.hwnd != g.filter && TranslateAcceleratorW(g.main, g.accel, &msg)) continue;
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        auto now = std::chrono::steady_clock::now();
        float dt = std::min(0.1f, std::chrono::duration<float>(now - last).count());
        last = now;
        if (IsIconic(g.main) || !g.rendererOk) {
            WaitMessage();
            continue;
        }
        Tick(dt);
        g.renderer.Render(g.cam, g.view_, g.sel, HudLines());
        ++frames;
        fpsTime += dt;
        if (fpsTime >= 0.5) {
            g.fps = frames / fpsTime;
            frames = 0;
            fpsTime = 0;
            SetStatus(1, W(Fmt("Camera %.0f, %.0f, %.0f", g.cam.pos.x, g.cam.pos.y, g.cam.pos.z)));
            SetStatus(2, g.cursorValid ? W(Fmt("Cursor %.1f, %.1f, %.1f", g.cursorWorld.x, g.cursorWorld.y, g.cursorWorld.z)) : L"");
            SetStatus(3, W(Fmt("%.0f fps", g.fps)));
        }
        // the D3D device presents with vsync; when the window is in the background, slow down
        if (GetForegroundWindow() != g.main) MsgWaitForMultipleObjects(0, nullptr, FALSE, 50, QS_ALLINPUT);
    }
}
