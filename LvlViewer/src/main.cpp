// LvlViewer - standalone viewer for Star Wars Battlefront (2004) .lvl files.
//
// Left: chunk tree (lazy). Right: Properties / Details / Hex / Preview tabs.
// Preview shows textures (all D3D formats used by the game), models (shaded + wireframe,
// drag to rotate, wheel to zoom) and sound banks (play / export .wav).
#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <windowsx.h>
#include <commctrl.h>
#include <commdlg.h>
#include <mmsystem.h>
#include <shellapi.h>
#include <shlobj.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <cwctype>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

#include "Decode.h"
#include "Hash.h"
#include "Lua4.h"

#ifdef _MSC_VER
#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "comdlg32.lib")
#pragma comment(lib, "winmm.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(linker, "\"/manifestdependency:type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")
#endif

using namespace lvl;

namespace {

constexpr wchar_t kAppName[] = L"SWBF LvlViewer";
constexpr wchar_t kVersion[] = L"1.0";

enum : int {
    IDM_OPEN = 100, IDM_RELOAD, IDM_EXPORT_RAW, IDM_EXPORT_TGA, IDM_EXPORT_DDS, IDM_EXPORT_OBJ, IDM_EXPORT_WAV,
    IDM_EXPORT_LUAC, IDM_SAVE_DETAILS, IDM_EXPORT_ALL_TEX, IDM_LOAD_HASHES, IDM_EXIT, IDM_FIND, IDM_FIND_NEXT,
    IDM_EXPAND, IDM_COLLAPSE, IDM_ABOUT, IDM_COPY_LABEL,
    IDC_TREE = 200, IDC_TABS, IDC_PROPS, IDC_DETAILS, IDC_HEX, IDC_PREVIEW, IDC_STATUS, IDC_SEARCH, IDC_FINDBTN,
    IDC_SND_LIST, IDC_SND_PLAY, IDC_SND_STOP, IDC_SND_EXPORT,
};

// ---- helpers ------------------------------------------------------------------------------
std::wstring W(const std::string& s) {
    if (s.empty()) return {};
    int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), nullptr, 0);
    if (n <= 0) {   // not UTF-8: fall back to Latin-1
        std::wstring w(s.size(), L' ');
        for (size_t i = 0; i < s.size(); ++i) w[i] = wchar_t(uint8_t(s[i]));
        return w;
    }
    std::wstring w(size_t(n), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), &w[0], n);
    return w;
}

std::wstring Crlf(const std::string& s) {
    std::wstring w = W(s), o;
    o.reserve(w.size() + w.size() / 16);
    for (size_t i = 0; i < w.size(); ++i) {
        if (w[i] == L'\n' && (i == 0 || w[i - 1] != L'\r')) o += L'\r';
        o += w[i];
    }
    return o;
}

std::wstring SafeFileName(const std::string& s) {
    std::wstring w = W(s.empty() ? std::string("unnamed") : s);
    for (auto& c : w)
        if (wcschr(L"\\/:*?\"<>|", c) || c < 32) c = L'_';
    return w;
}

std::wstring ExeDir() {
    wchar_t buf[MAX_PATH];
    GetModuleFileNameW(nullptr, buf, MAX_PATH);
    std::wstring p = buf;
    size_t s = p.find_last_of(L"\\/");
    return s == std::wstring::npos ? L"." : p.substr(0, s);
}

bool WriteFileBytes(const std::wstring& path, const void* p, size_t n) {
    FILE* f = _wfopen(path.c_str(), L"wb");
    if (!f) return false;
    size_t w = std::fwrite(p, 1, n, f);
    std::fclose(f);
    return w == n;
}

// ---- application state ------------------------------------------------------------------
struct App {
    HINSTANCE inst = nullptr;
    HWND main = nullptr, tree = nullptr, tabs = nullptr, props = nullptr, details = nullptr, hex = nullptr,
         preview = nullptr, status = nullptr, search = nullptr, findBtn = nullptr;
    HWND sndList = nullptr, sndPlay = nullptr, sndStop = nullptr, sndExport = nullptr;
    HFONT uiFont = nullptr, monoFont = nullptr;
    HACCEL accel = nullptr;
    int splitX = 380;
    bool dragging = false;
    int toolbarH = 30;

    std::unique_ptr<File> file;
    std::unordered_map<const Chunk*, HTREEITEM> items;
    std::unordered_map<const Chunk*, bool> populated;
    const Chunk* sel = nullptr;
    Details details_;

    // preview state
    PreviewKind kind = PreviewKind::None;
    std::wstring previewMsg;
    Image image;                  // decoded texture
    std::vector<uint32_t> composed;
    bool showAlpha = true;
    float texZoom = 0;            // 0 = fit
    const Chunk* meshOwner = nullptr;
    Mesh mesh;
    float yaw = 0.6f, pitch = 0.35f, zoom = 1.0f;
    bool wire = true, solid = true;
    POINT lastMouse{};
    bool rotating = false;
    const Chunk* bankOwner = nullptr;
    SoundBank bank;
    std::vector<uint8_t> playing;
} g;

// ---- tree ---------------------------------------------------------------------------------
HTREEITEM InsertChunk(HTREEITEM parent, const Chunk* c) {
    std::wstring label = W(ChunkLabel(*g.file, c));
    if (!c->parent) {
        const std::wstring& fp = g.file->FilePath();
        label = fp.substr(fp.find_last_of(L"\\/") + 1) + L"  (" + label + L", " + W(FormatSize(g.file->Bytes().size())) + L")";
    }
    TVINSERTSTRUCTW is{};
    is.hParent = parent;
    is.hInsertAfter = TVI_LAST;
    is.item.mask = TVIF_TEXT | TVIF_PARAM | TVIF_CHILDREN;
    is.item.pszText = const_cast<wchar_t*>(label.c_str());
    is.item.lParam = reinterpret_cast<LPARAM>(c);
    is.item.cChildren = c->children.empty() ? 0 : 1;
    HTREEITEM h = reinterpret_cast<HTREEITEM>(SendMessageW(g.tree, TVM_INSERTITEMW, 0, reinterpret_cast<LPARAM>(&is)));
    g.items[c] = h;
    return h;
}

void Populate(const Chunk* c) {
    if (g.populated[c]) return;
    g.populated[c] = true;
    HTREEITEM h = g.items[c];
    SendMessageW(g.tree, WM_SETREDRAW, FALSE, 0);
    for (auto& ch : c->children) InsertChunk(h, ch.get());
    SendMessageW(g.tree, WM_SETREDRAW, TRUE, 0);
    InvalidateRect(g.tree, nullptr, FALSE);
}

void RevealChunk(const Chunk* c) {
    std::vector<const Chunk*> chain;
    for (const Chunk* p = c->parent; p; p = p->parent) chain.push_back(p);
    for (auto it = chain.rbegin(); it != chain.rend(); ++it) {
        Populate(*it);
        TreeView_Expand(g.tree, g.items[*it], TVE_EXPAND);
    }
    auto f = g.items.find(c);
    if (f != g.items.end()) {
        TreeView_SelectItem(g.tree, f->second);
        TreeView_EnsureVisible(g.tree, f->second);
    }
}

// ---- status -------------------------------------------------------------------------------
void SetStatus(int part, const std::wstring& s) { SendMessageW(g.status, SB_SETTEXTW, part, reinterpret_cast<LPARAM>(s.c_str())); }

void UpdateTitle() {
    std::wstring t = kAppName;
    if (g.file) t = g.file->FilePath().substr(g.file->FilePath().find_last_of(L"\\/") + 1) + L" - " + t;
    SetWindowTextW(g.main, t.c_str());
}

// ---- preview ------------------------------------------------------------------------------
void ComposeTexture() {
    g.composed.resize(g.image.pixels.size());
    for (int y = 0; y < g.image.height; ++y)
        for (int x = 0; x < g.image.width; ++x) {
            uint32_t p = g.image.pixels[size_t(y) * g.image.width + x];
            if (!g.showAlpha) { g.composed[size_t(y) * g.image.width + x] = p | 0xff000000u; continue; }
            uint32_t a = p >> 24;
            uint32_t bg = (((x >> 3) ^ (y >> 3)) & 1) ? 0xcc : 0x99;
            uint32_t r = (((p >> 16) & 255) * a + bg * (255 - a)) / 255;
            uint32_t gg = (((p >> 8) & 255) * a + bg * (255 - a)) / 255;
            uint32_t b = ((p & 255) * a + bg * (255 - a)) / 255;
            g.composed[size_t(y) * g.image.width + x] = 0xff000000u | (r << 16) | (gg << 8) | b;
        }
}

void ShowSoundControls(bool show) {
    int cmd = show ? SW_SHOW : SW_HIDE;
    ShowWindow(g.sndList, cmd);
    ShowWindow(g.sndPlay, cmd);
    ShowWindow(g.sndStop, cmd);
    ShowWindow(g.sndExport, cmd);
}

void LayoutPreviewControls() {
    RECT rc;
    GetClientRect(g.preview, &rc);
    int bw = 110, bh = 26, pad = 6;
    MoveWindow(g.sndList, pad, pad, rc.right - bw - 3 * pad, rc.bottom - 2 * pad, TRUE);
    MoveWindow(g.sndPlay, rc.right - bw - pad, pad, bw, bh, TRUE);
    MoveWindow(g.sndStop, rc.right - bw - pad, pad + bh + 4, bw, bh, TRUE);
    MoveWindow(g.sndExport, rc.right - bw - pad, pad + 2 * (bh + 4), bw, bh, TRUE);
}

void UpdatePreview() {
    g.kind = g.details_.preview;
    g.previewMsg.clear();
    ShowSoundControls(false);
    std::string err, desc;
    switch (g.kind) {
    case PreviewKind::Texture:
        if (DecodeTextureFor(*g.file, g.sel, g.image, desc, err)) {
            ComposeTexture();
            g.previewMsg = W(desc) + L"   [A] alpha " + (g.showAlpha ? L"on" : L"off") + L"   wheel: zoom   [0]: fit";
        } else {
            g.kind = PreviewKind::None;
            g.previewMsg = L"Texture preview not available: " + W(err);
        }
        break;
    case PreviewKind::Model: {
        const Chunk* m = EnclosingOf(g.sel, FourCC("modl"));
        if (m != g.meshOwner) {
            g.meshOwner = m;
            if (!ExtractMesh(*g.file, m, g.mesh, err)) {
                g.mesh = Mesh{};
                g.previewMsg = L"Model preview not available: " + W(err);
            }
            g.zoom = 1.0f;
        }
        if (g.mesh.positions.empty()) {
            g.kind = PreviewKind::None;
            if (g.previewMsg.empty()) g.previewMsg = L"Model has no vertices";
        }
        break;
    }
    case PreviewKind::Sound: {
        const Chunk* b = SoundBankOf(g.sel);
        if (b != g.bankOwner) {
            g.bankOwner = b;
            SendMessageW(g.sndList, LB_RESETCONTENT, 0, 0);
            if (ParseSoundBank(*g.file, b, g.bank, err)) {
                for (auto& s : g.bank.samples) {
                    wchar_t line[256];
                    double sec = s.frequency ? double(s.frames) / s.frequency : 0;
                    swprintf(line, 256, L"%-40ls %6u Hz  %6.2f s  %8u bytes", W(HashName(s.id)).c_str(), s.frequency, sec, s.size);
                    SendMessageW(g.sndList, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(line));
                }
                SendMessageW(g.sndList, LB_SETCURSEL, 0, 0);
            } else {
                g.bank = SoundBank{};
            }
        }
        if (g.bank.samples.empty()) { g.kind = PreviewKind::None; g.previewMsg = L"No samples in this sound bank"; }
        else { LayoutPreviewControls(); ShowSoundControls(true); }
        break;
    }
    default:
        g.previewMsg = L"No preview for this chunk type. Select a texture, model or sound bank.";
        break;
    }
    InvalidateRect(g.preview, nullptr, TRUE);
}

void DrawTexture(HDC dc, const RECT& rc) {
    int iw = g.image.width, ih = g.image.height;
    int top = 24;
    int aw = int(rc.right) - 16, ah = int(rc.bottom) - top - 8;
    float scale = g.texZoom > 0 ? g.texZoom : std::min(1.0f * aw / iw, 1.0f * ah / ih);
    if (g.texZoom <= 0 && scale > 4) scale = std::floor(scale);   // crisp pixel scaling for tiny images
    if (g.texZoom <= 0 && scale > 1 && iw >= 64) scale = std::min(scale, 2.0f);
    int dw = std::max(1, int(iw * scale)), dh = std::max(1, int(ih * scale));
    int x = std::max(8, int(rc.right - dw) / 2), y = top + std::max(0, (ah - dh) / 2);
    BITMAPINFO bi{};
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = iw;
    bi.bmiHeader.biHeight = -ih;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;
    SetStretchBltMode(dc, scale < 1 ? HALFTONE : COLORONCOLOR);
    SetBrushOrgEx(dc, 0, 0, nullptr);
    StretchDIBits(dc, x, y, dw, dh, 0, 0, iw, ih, g.composed.data(), &bi, DIB_RGB_COLORS, SRCCOPY);
    wchar_t z[64];
    swprintf(z, 64, L"  zoom %.0f%%", scale * 100);
    std::wstring msg = g.previewMsg + z;
    TextOutW(dc, 8, 4, msg.c_str(), int(msg.size()));
}

void DrawModel(HDC dc, const RECT& rc) {
    const Mesh& m = g.mesh;
    float cx = (m.min[0] + m.max[0]) / 2, cy = (m.min[1] + m.max[1]) / 2, cz = (m.min[2] + m.max[2]) / 2;
    float ext = std::max({m.max[0] - m.min[0], m.max[1] - m.min[1], m.max[2] - m.min[2], 1e-3f});
    float s = std::min(rc.right, rc.bottom - 30) * 0.8f / ext * g.zoom;
    float cyaw = std::cos(g.yaw), syaw = std::sin(g.yaw), cp = std::cos(g.pitch), sp = std::sin(g.pitch);
    size_t nv = m.positions.size() / 3;
    std::vector<float> px(nv), py(nv), pz(nv);
    for (size_t i = 0; i < nv; ++i) {
        float x = m.positions[i * 3] - cx, y = m.positions[i * 3 + 1] - cy, z = m.positions[i * 3 + 2] - cz;
        float x1 = x * cyaw - z * syaw, z1 = x * syaw + z * cyaw;   // yaw around Y
        float y2 = y * cp - z1 * sp, z2 = y * sp + z1 * cp;         // pitch around X
        px[i] = rc.right / 2.0f + x1 * s;
        py[i] = (rc.bottom + 20) / 2.0f - y2 * s;
        pz[i] = z2;
    }
    size_t nt = m.indices.size() / 3;
    std::vector<std::pair<float, uint32_t>> order;
    order.reserve(nt);
    for (uint32_t t = 0; t < nt; ++t) {
        const uint32_t* id = &m.indices[t * 3];
        order.push_back({pz[id[0]] + pz[id[1]] + pz[id[2]], t});
    }
    std::sort(order.begin(), order.end(), [](auto& a, auto& b) { return a.first > b.first; });   // far first
    HPEN wirePen = CreatePen(PS_SOLID, 1, RGB(30, 40, 60));
    HPEN oldPen = static_cast<HPEN>(SelectObject(dc, g.solid ? GetStockObject(NULL_PEN) : wirePen));
    if (g.solid) SelectObject(dc, GetStockObject(DC_BRUSH));
    else SelectObject(dc, GetStockObject(NULL_BRUSH));
    for (auto& o : order) {
        const uint32_t* id = &m.indices[o.second * 3];
        POINT pt[3];
        for (int k = 0; k < 3; ++k) pt[k] = {LONG(px[id[k]]), LONG(py[id[k]])};
        if (g.solid) {
            // face normal in view space -> simple lambert shading
            float ax = px[id[1]] - px[id[0]], ay = py[id[1]] - py[id[0]], az = pz[id[1]] - pz[id[0]];
            float bx = px[id[2]] - px[id[0]], by = py[id[2]] - py[id[0]], bz = pz[id[2]] - pz[id[0]];
            float nx = ay * bz - az * by, ny = az * bx - ax * bz, nz = ax * by - ay * bx;
            float len = std::sqrt(nx * nx + ny * ny + nz * nz) + 1e-9f;
            float l = std::fabs(nz / len) * 0.75f + std::fabs(ny / len) * 0.15f + 0.1f;
            int c = std::min(255, int(60 + 180 * l));
            SetDCBrushColor(dc, RGB(int(c * 0.80f), int(c * 0.86f), c));
            if (g.wire) SelectObject(dc, wirePen);
        }
        Polygon(dc, pt, 3);
    }
    SelectObject(dc, oldPen);
    DeleteObject(wirePen);
    wchar_t info[256];
    swprintf(info, 256, L"%zu vertices, %zu triangles, %zu segments   size %.2f x %.2f x %.2f   drag: rotate  wheel: zoom  [W] wire  [S] solid",
             nv, nt, m.parts.size(), m.max[0] - m.min[0], m.max[1] - m.min[1], m.max[2] - m.min[2]);
    TextOutW(dc, 8, 4, info, int(wcslen(info)));
}

LRESULT CALLBACK PreviewProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC wdc = BeginPaint(h, &ps);
        RECT rc;
        GetClientRect(h, &rc);
        HDC dc = CreateCompatibleDC(wdc);
        HBITMAP bmp = CreateCompatibleBitmap(wdc, std::max<LONG>(1, rc.right), std::max<LONG>(1, rc.bottom));
        HGDIOBJ oldBmp = SelectObject(dc, bmp);
        HGDIOBJ oldFont = SelectObject(dc, g.uiFont);
        FillRect(dc, &rc, reinterpret_cast<HBRUSH>(GetStockObject(g.kind == PreviewKind::Model ? WHITE_BRUSH : LTGRAY_BRUSH)));
        if (g.kind == PreviewKind::Model) {
            HBRUSH bg = CreateSolidBrush(RGB(235, 238, 242));
            FillRect(dc, &rc, bg);
            DeleteObject(bg);
        }
        SetBkMode(dc, TRANSPARENT);
        if (g.kind == PreviewKind::Texture && !g.image.pixels.empty()) DrawTexture(dc, rc);
        else if (g.kind == PreviewKind::Model) DrawModel(dc, rc);
        else if (g.kind != PreviewKind::Sound) {
            RECT t = rc;
            InflateRect(&t, -12, -12);
            DrawTextW(dc, g.previewMsg.c_str(), -1, &t, DT_WORDBREAK);
        }
        BitBlt(wdc, 0, 0, rc.right, rc.bottom, dc, 0, 0, SRCCOPY);
        SelectObject(dc, oldFont);
        SelectObject(dc, oldBmp);
        DeleteObject(bmp);
        DeleteDC(dc);
        EndPaint(h, &ps);
        return 0;
    }
    case WM_SIZE:
        LayoutPreviewControls();
        InvalidateRect(h, nullptr, FALSE);
        return 0;
    case WM_LBUTTONDOWN:
        SetFocus(h);
        if (g.kind == PreviewKind::Model) { g.rotating = true; g.lastMouse = {GET_X_LPARAM(lp), GET_Y_LPARAM(lp)}; SetCapture(h); }
        return 0;
    case WM_MOUSEMOVE:
        if (g.rotating) {
            POINT p{GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
            g.yaw += (p.x - g.lastMouse.x) * 0.01f;
            g.pitch += (p.y - g.lastMouse.y) * 0.01f;
            g.pitch = std::max(-1.55f, std::min(1.55f, g.pitch));
            g.lastMouse = p;
            InvalidateRect(h, nullptr, FALSE);
        }
        return 0;
    case WM_LBUTTONUP:
        if (g.rotating) { g.rotating = false; ReleaseCapture(); }
        return 0;
    case WM_MOUSEWHEEL: {
        float f = GET_WHEEL_DELTA_WPARAM(wp) > 0 ? 1.25f : 0.8f;
        if (g.kind == PreviewKind::Model) g.zoom = std::max(0.05f, std::min(50.0f, g.zoom * f));
        if (g.kind == PreviewKind::Texture) {
            if (g.texZoom <= 0) {
                RECT rc;
                GetClientRect(h, &rc);
                g.texZoom = std::min(1.0f * (rc.right - 16) / std::max(1, g.image.width), 1.0f * (rc.bottom - 32) / std::max(1, g.image.height));
            }
            g.texZoom = std::max(0.02f, std::min(64.0f, g.texZoom * f));
        }
        InvalidateRect(h, nullptr, FALSE);
        return 0;
    }
    case WM_KEYDOWN:
        if (wp == 'A' && g.kind == PreviewKind::Texture) {
            g.showAlpha = !g.showAlpha;
            UpdatePreview();
        } else if (wp == '0') {
            g.texZoom = 0;
            g.zoom = 1;
            InvalidateRect(h, nullptr, FALSE);
        } else if (wp == 'W') {
            g.wire = !g.wire;
            if (!g.wire && !g.solid) g.solid = true;
            InvalidateRect(h, nullptr, FALSE);
        } else if (wp == 'S') {
            g.solid = !g.solid;
            if (!g.wire && !g.solid) g.wire = true;
            InvalidateRect(h, nullptr, FALSE);
        }
        return 0;
    case WM_COMMAND:
        SendMessageW(g.main, WM_COMMAND, wp, lp);   // sound buttons
        return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}

// ---- selection ----------------------------------------------------------------------------
void ShowTab(int i) {
    HWND pages[] = {g.props, g.details, g.hex, g.preview};
    for (int k = 0; k < 4; ++k) ShowWindow(pages[k], k == i ? SW_SHOW : SW_HIDE);
    SetWindowPos(pages[i], HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
}

void SelectChunk(const Chunk* c) {
    g.sel = c;
    if (!c) return;
    HCURSOR old = SetCursor(LoadCursor(nullptr, IDC_WAIT));
    g.details_ = Describe(*g.file, c);

    ListView_DeleteAllItems(g.props);
    int row = 0;
    for (auto& p : g.details_.props) {
        std::wstring k = W(p.key), v = W(p.value);
        LVITEMW it{};
        it.mask = LVIF_TEXT;
        it.iItem = row;
        it.pszText = const_cast<wchar_t*>(k.c_str());
        SendMessageW(g.props, LVM_INSERTITEMW, 0, reinterpret_cast<LPARAM>(&it));
        it.iSubItem = 1;
        it.pszText = const_cast<wchar_t*>(v.c_str());
        SendMessageW(g.props, LVM_SETITEMTEXTW, row, reinterpret_cast<LPARAM>(&it));
        ++row;
    }
    std::string text = g.details_.text.empty() ? "(no extra details for this chunk; see the Properties and Hex tabs)" : g.details_.text;
    SetWindowTextW(g.details, Crlf(text).c_str());

    const auto& bytes = g.file->Bytes();
    size_t n = std::min(bytes.size() - c->offset, size_t(c->size) + 8);
    SetWindowTextW(g.hex, W("chunk header + body (" + std::to_string(n) + " bytes)\r\n\r\n" + HexDump(bytes.data() + c->offset, n, c->offset, 64 * 1024)).c_str());

    UpdatePreview();

    wchar_t s[256];
    swprintf(s, 256, L"%ls   offset 0x%zx   size %u", W(c->Path()).c_str(), c->offset, c->size);
    SetStatus(1, s);
    SetCursor(old);
}

// ---- file loading ---------------------------------------------------------------------------
void OpenFile(const std::wstring& path) {
    HCURSOR old = SetCursor(LoadCursor(nullptr, IDC_WAIT));
    auto f = std::make_unique<File>();
    std::string err;
    if (!f->Load(path, err)) {
        SetCursor(old);
        MessageBoxW(g.main, (L"Could not open\n" + path + L"\n\n" + W(err)).c_str(), kAppName, MB_ICONERROR);
        return;
    }
    PlaySoundW(nullptr, nullptr, 0);
    g.playing.clear();
    Dict().Harvest(*f);
    g.sel = nullptr;
    g.meshOwner = nullptr;
    g.bankOwner = nullptr;
    g.mesh = Mesh{};
    g.bank = SoundBank{};
    g.items.clear();
    g.populated.clear();
    SendMessageW(g.sndList, LB_RESETCONTENT, 0, 0);
    TreeView_DeleteAllItems(g.tree);
    g.file = std::move(f);
    HTREEITEM root = InsertChunk(TVI_ROOT, g.file->Root());
    Populate(g.file->Root());
    TreeView_Expand(g.tree, root, TVE_EXPAND);
    TreeView_SelectItem(g.tree, root);
    UpdateTitle();
    wchar_t s[256];
    swprintf(s, 256, L"%ls, %zu chunks, %zu names known", W(FormatSize(g.file->Bytes().size())).c_str(), g.file->ChunkCount(), Dict().Size());
    SetStatus(0, s);
    SetCursor(old);
}

std::wstring AskOpen(HWND owner, const wchar_t* filter, const wchar_t* title) {
    wchar_t buf[MAX_PATH * 4] = L"";
    OPENFILENAMEW of{};
    of.lStructSize = sizeof of;
    of.hwndOwner = owner;
    of.lpstrFilter = filter;
    of.lpstrFile = buf;
    of.nMaxFile = MAX_PATH * 4;
    of.lpstrTitle = title;
    of.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_EXPLORER;
    return GetOpenFileNameW(&of) ? buf : L"";
}

std::wstring AskSave(const std::wstring& suggested, const wchar_t* filter, const wchar_t* ext) {
    wchar_t buf[MAX_PATH * 4];
    wcsncpy(buf, suggested.c_str(), MAX_PATH * 4 - 1);
    buf[MAX_PATH * 4 - 1] = 0;
    OPENFILENAMEW of{};
    of.lStructSize = sizeof of;
    of.hwndOwner = g.main;
    of.lpstrFilter = filter;
    of.lpstrFile = buf;
    of.nMaxFile = MAX_PATH * 4;
    of.lpstrDefExt = ext;
    of.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST | OFN_EXPLORER;
    return GetSaveFileNameW(&of) ? buf : L"";
}

std::string ChunkBaseName(const Chunk* c) {
    std::string n = g.file->NameOf(c);
    if (!n.empty() && n[0] == '#') n = HashName(uint32_t(std::strtoul(n.c_str() + 1, nullptr, 16)));
    if (n.empty()) n = c->IdString();
    return n;
}

void Report(bool ok, const std::string& err, const std::wstring& path) {
    if (ok) SetStatus(0, L"Saved " + path);
    else MessageBoxW(g.main, (L"Export failed: " + W(err)).c_str(), kAppName, MB_ICONERROR);
}

// ---- find -----------------------------------------------------------------------------------
void FindNext() {
    if (!g.file) return;
    wchar_t buf[256];
    GetWindowTextW(g.search, buf, 256);
    std::wstring needle = buf;
    if (needle.empty()) { SetFocus(g.search); return; }
    std::transform(needle.begin(), needle.end(), needle.begin(), ::towlower);
    std::vector<const Chunk*> all;
    g.file->ForEach([&](const Chunk* c) { all.push_back(c); });
    size_t start = 0;
    if (g.sel)
        for (size_t i = 0; i < all.size(); ++i)
            if (all[i] == g.sel) { start = i + 1; break; }
    HCURSOR old = SetCursor(LoadCursor(nullptr, IDC_WAIT));
    for (size_t k = 0; k < all.size(); ++k) {
        const Chunk* c = all[(start + k) % all.size()];
        std::wstring label = W(ChunkLabel(*g.file, c));
        std::transform(label.begin(), label.end(), label.begin(), ::towlower);
        if (label.find(needle) != std::wstring::npos) {
            SetCursor(old);
            RevealChunk(c);
            SetStatus(0, (start + k) >= all.size() ? L"Search wrapped to the top" : L"");
            return;
        }
    }
    SetCursor(old);
    SetStatus(0, L"Not found: " + std::wstring(buf));
}

// ---- commands ------------------------------------------------------------------------------
void ExportAllTextures() {
    if (!g.file) return;
    BROWSEINFOW bi{};
    bi.hwndOwner = g.main;
    bi.lpszTitle = L"Export every texture of this file as .tga into:";
    bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;
    PIDLIST_ABSOLUTE pidl = SHBrowseForFolderW(&bi);
    if (!pidl) return;
    wchar_t dir[MAX_PATH];
    bool ok = SHGetPathFromIDListW(pidl, dir);
    CoTaskMemFree(pidl);
    if (!ok) return;
    HCURSOR old = SetCursor(LoadCursor(nullptr, IDC_WAIT));
    int done = 0, failed = 0;
    g.file->ForEach([&](const Chunk* c) {
        if (c->id != FourCC("tex_")) return;
        Image img;
        std::string desc, err;
        if (DecodeTextureFor(*g.file, c, img, desc, err) && WriteTga(std::wstring(dir) + L"\\" + SafeFileName(g.file->NameOf(c)) + L".tga", img)) ++done;
        else ++failed;
    });
    SetCursor(old);
    wchar_t msg[256];
    swprintf(msg, 256, L"Exported %d textures to %ls (%d failed).", done, dir, failed);
    MessageBoxW(g.main, msg, kAppName, MB_ICONINFORMATION);
}

void PlaySelectedSample(bool exportInstead) {
    int i = int(SendMessageW(g.sndList, LB_GETCURSEL, 0, 0));
    if (i < 0 || i >= int(g.bank.samples.size())) return;
    std::vector<uint8_t> wav;
    std::string err;
    if (!MakeWav(*g.file, g.bank, g.bank.samples[size_t(i)], wav, err)) { MessageBoxW(g.main, W(err).c_str(), kAppName, MB_ICONERROR); return; }
    if (exportInstead) {
        std::wstring path = AskSave(SafeFileName(HashName(g.bank.samples[size_t(i)].id)) + L".wav", L"WAV sound\0*.wav\0", L"wav");
        if (!path.empty()) Report(WriteFileBytes(path, wav.data(), wav.size()), "write error", path);
        return;
    }
    PlaySoundW(nullptr, nullptr, 0);
    g.playing = std::move(wav);
    PlaySoundW(reinterpret_cast<LPCWSTR>(g.playing.data()), nullptr, SND_MEMORY | SND_ASYNC | SND_NODEFAULT);
}

void OnCommand(int id) {
    const Chunk* c = g.sel;
    switch (id) {
    case IDM_OPEN: {
        std::wstring p = AskOpen(g.main, L"Battlefront level files (*.lvl)\0*.lvl\0All files\0*.*\0", L"Open .lvl file");
        if (!p.empty()) OpenFile(p);
        break;
    }
    case IDM_RELOAD:
        if (g.file) OpenFile(g.file->FilePath());
        break;
    case IDM_EXIT: DestroyWindow(g.main); break;
    case IDM_EXPORT_RAW:
        if (c) {
            std::wstring p = AskSave(SafeFileName(ChunkBaseName(c) + "." + c->IdString()) + L".bin", L"Raw chunk\0*.*\0", L"bin");
            if (!p.empty()) Report(WriteFileBytes(p, g.file->Bytes().data() + c->offset, std::min(g.file->Bytes().size() - c->offset, size_t(c->size) + 8)), "write error", p);
        }
        break;
    case IDM_EXPORT_TGA:
        if (c && EnclosingOf(c, FourCC("tex_"))) {
            Image img;
            std::string desc, err;
            if (!DecodeTextureFor(*g.file, c, img, desc, err)) { Report(false, err, L""); break; }
            std::wstring p = AskSave(SafeFileName(g.file->NameOf(EnclosingOf(c, FourCC("tex_")))) + L".tga", L"Targa image\0*.tga\0", L"tga");
            if (!p.empty()) Report(WriteTga(p, img), "write error", p);
        }
        break;
    case IDM_EXPORT_DDS:
        if (const Chunk* t = EnclosingOf(c, FourCC("tex_"))) {
            std::wstring p = AskSave(SafeFileName(g.file->NameOf(t)) + L".dds", L"DirectDraw surface\0*.dds\0", L"dds");
            std::string err;
            if (!p.empty()) Report(ExportTextureDds(*g.file, t, p, err), err, p);
        }
        break;
    case IDM_EXPORT_OBJ:
        if (const Chunk* m = EnclosingOf(c, FourCC("modl"))) {
            std::wstring p = AskSave(SafeFileName(g.file->NameOf(m)) + L".obj", L"Wavefront OBJ\0*.obj\0", L"obj");
            std::string err;
            if (!p.empty()) Report(ExportObj(*g.file, m, p, err), err, p);
        }
        break;
    case IDM_EXPORT_WAV:
        if (c && SoundBankOf(c)) {
            g.details_.preview = PreviewKind::Sound;
            TabCtrl_SetCurSel(g.tabs, 3);
            ShowTab(3);
            UpdatePreview();
            PlaySelectedSample(true);
        }
        break;
    case IDM_EXPORT_LUAC:
        if (const Chunk* s = EnclosingOf(c, FourCC("scr_"))) {
            const Chunk* body = s->Child(FourCC("BODY"));
            if (!body) break;
            std::wstring p = AskSave(SafeFileName(g.file->NameOf(s)) + L".luac", L"Lua 4 bytecode\0*.luac\0", L"luac");
            if (!p.empty()) Report(WriteFileBytes(p, g.file->BodyPtr(body), body->dataSize), "write error", p);
        }
        break;
    case IDM_SAVE_DETAILS:
        if (c) {
            std::wstring p = AskSave(SafeFileName(ChunkBaseName(c)) + L".txt", L"Text\0*.txt\0", L"txt");
            if (p.empty()) break;
            std::string out = "# " + c->Path() + "\n";
            for (auto& pr : g.details_.props) out += "# " + pr.key + ": " + pr.value + "\n";
            out += "\n" + g.details_.text;
            Report(WriteFileBytes(p, out.data(), out.size()), "write error", p);
        }
        break;
    case IDM_EXPORT_ALL_TEX: ExportAllTextures(); break;
    case IDM_LOAD_HASHES: {
        std::wstring p = AskOpen(g.main, L"Text files (*.txt)\0*.txt\0All files\0*.*\0", L"Load names to resolve hashes (one per line)");
        if (p.empty()) break;
        int n = Dict().LoadTextFile(p);
        wchar_t msg[128];
        swprintf(msg, 128, L"Loaded %d names (%zu known).", n, Dict().Size());
        SetStatus(0, msg);
        if (g.file) OpenFile(g.file->FilePath());
        break;
    }
    case IDM_FIND:
        SetFocus(g.search);
        SendMessageW(g.search, EM_SETSEL, 0, -1);
        break;
    case IDM_FIND_NEXT:
    case IDC_FINDBTN:
        FindNext();
        break;
    case IDM_EXPAND:
        if (c) {
            std::vector<const Chunk*> st{c};
            int budget = 20000;
            while (!st.empty() && budget-- > 0) {
                const Chunk* x = st.back();
                st.pop_back();
                Populate(x);
                TreeView_Expand(g.tree, g.items[x], TVE_EXPAND);
                for (auto& ch : x->children)
                    if (!ch->children.empty()) st.push_back(ch.get());
            }
        }
        break;
    case IDM_COLLAPSE:
        if (c) TreeView_Expand(g.tree, g.items[c], TVE_COLLAPSE);
        break;
    case IDM_COPY_LABEL:
        if (c && OpenClipboard(g.main)) {
            std::wstring t = W(ChunkLabel(*g.file, c));
            EmptyClipboard();
            HGLOBAL h = GlobalAlloc(GMEM_MOVEABLE, (t.size() + 1) * sizeof(wchar_t));
            if (h) {
                std::memcpy(GlobalLock(h), t.c_str(), (t.size() + 1) * sizeof(wchar_t));
                GlobalUnlock(h);
                SetClipboardData(CF_UNICODETEXT, h);
            }
            CloseClipboard();
        }
        break;
    case IDM_ABOUT:
        MessageBoxW(g.main,
                    L"SWBF LvlViewer 1.0\n\n"
                    L"Browse Star Wars Battlefront (2004) .lvl files: chunk tree, textures, models, "
                    L"ODF classes, worlds, effects, Lua scripts (disassembled), localization and sound banks.\n\n"
                    L"Hashed names are resolved from a built-in list, from strings in the opened file and from "
                    L"LvlViewer_hashes.txt next to the exe (one name per line).\n\n"
                    L"Part of the SWBF Enhancement project.",
                    kAppName, MB_ICONINFORMATION);
        break;
    case IDC_SND_PLAY: PlaySelectedSample(false); break;
    case IDC_SND_STOP: PlaySoundW(nullptr, nullptr, 0); break;
    case IDC_SND_EXPORT: PlaySelectedSample(true); break;
    }
}

HMENU BuildMenu() {
    HMENU bar = CreateMenu(), file = CreatePopupMenu(), exp = CreatePopupMenu(), edit = CreatePopupMenu(), help = CreatePopupMenu();
    AppendMenuW(file, MF_STRING, IDM_OPEN, L"&Open...\tCtrl+O");
    AppendMenuW(file, MF_STRING, IDM_RELOAD, L"&Reload\tF5");
    AppendMenuW(file, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(file, MF_STRING, IDM_LOAD_HASHES, L"Load hash &names...");
    AppendMenuW(file, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(file, MF_STRING, IDM_EXIT, L"E&xit");
    AppendMenuW(exp, MF_STRING, IDM_EXPORT_RAW, L"&Raw chunk (.bin)...");
    AppendMenuW(exp, MF_STRING, IDM_SAVE_DETAILS, L"&Details as text (.txt)...\tCtrl+S");
    AppendMenuW(exp, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(exp, MF_STRING, IDM_EXPORT_TGA, L"Texture as &TGA...");
    AppendMenuW(exp, MF_STRING, IDM_EXPORT_DDS, L"Texture as &DDS (all mips)...");
    AppendMenuW(exp, MF_STRING, IDM_EXPORT_ALL_TEX, L"&All textures as TGA...");
    AppendMenuW(exp, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(exp, MF_STRING, IDM_EXPORT_OBJ, L"Model as &OBJ...");
    AppendMenuW(exp, MF_STRING, IDM_EXPORT_WAV, L"Sound sample as &WAV...");
    AppendMenuW(exp, MF_STRING, IDM_EXPORT_LUAC, L"Script &bytecode (.luac)...");
    AppendMenuW(edit, MF_STRING, IDM_FIND, L"&Find...\tCtrl+F");
    AppendMenuW(edit, MF_STRING, IDM_FIND_NEXT, L"Find &next\tF3");
    AppendMenuW(edit, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(edit, MF_STRING, IDM_COPY_LABEL, L"&Copy chunk label");
    AppendMenuW(edit, MF_STRING, IDM_EXPAND, L"&Expand all below\t*");
    AppendMenuW(edit, MF_STRING, IDM_COLLAPSE, L"C&ollapse");
    AppendMenuW(help, MF_STRING, IDM_ABOUT, L"&About");
    AppendMenuW(bar, MF_POPUP, reinterpret_cast<UINT_PTR>(file), L"&File");
    AppendMenuW(bar, MF_POPUP, reinterpret_cast<UINT_PTR>(exp), L"E&xport");
    AppendMenuW(bar, MF_POPUP, reinterpret_cast<UINT_PTR>(edit), L"&Edit");
    AppendMenuW(bar, MF_POPUP, reinterpret_cast<UINT_PTR>(help), L"&Help");
    return bar;
}

void EnableMenuItems(HMENU m) {
    const Chunk* c = g.sel;
    auto en = [&](int id, bool on) { EnableMenuItem(m, UINT(id), MF_BYCOMMAND | (on ? MF_ENABLED : MF_GRAYED)); };
    en(IDM_RELOAD, g.file != nullptr);
    en(IDM_EXPORT_RAW, c != nullptr);
    en(IDM_SAVE_DETAILS, c != nullptr);
    en(IDM_EXPORT_TGA, c && EnclosingOf(c, FourCC("tex_")));
    en(IDM_EXPORT_DDS, c && EnclosingOf(c, FourCC("tex_")));
    en(IDM_EXPORT_ALL_TEX, g.file != nullptr);
    en(IDM_EXPORT_OBJ, c && EnclosingOf(c, FourCC("modl")));
    en(IDM_EXPORT_WAV, c && SoundBankOf(c));
    en(IDM_EXPORT_LUAC, c && EnclosingOf(c, FourCC("scr_")));
    en(IDM_COPY_LABEL, c != nullptr);
    en(IDM_EXPAND, c != nullptr);
    en(IDM_COLLAPSE, c != nullptr);
}

void Layout() {
    RECT rc;
    GetClientRect(g.main, &rc);
    SendMessageW(g.status, WM_SIZE, 0, 0);
    RECT sr;
    GetWindowRect(g.status, &sr);
    int statusH = sr.bottom - sr.top;
    int parts[2] = {std::max<int>(200, rc.right / 3), -1};
    SendMessageW(g.status, SB_SETPARTS, 2, reinterpret_cast<LPARAM>(parts));
    int top = g.toolbarH, h = rc.bottom - statusH - top;
    g.splitX = std::max(120, std::min<int>(g.splitX, rc.right - 200));
    MoveWindow(g.search, 6, 4, std::max(80, g.splitX - 90), g.toolbarH - 8, TRUE);
    MoveWindow(g.findBtn, std::max(80, g.splitX - 90) + 12, 3, 72, g.toolbarH - 6, TRUE);
    MoveWindow(g.tree, 0, top, g.splitX, h, TRUE);
    int x = g.splitX + 5;
    MoveWindow(g.tabs, x, top - 2, rc.right - x, h + 2, TRUE);
    RECT tr{0, 0, rc.right - x, h + 2};
    TabCtrl_AdjustRect(g.tabs, FALSE, &tr);
    HWND pages[] = {g.props, g.details, g.hex, g.preview};
    for (HWND p : pages) MoveWindow(p, x + tr.left, top - 2 + tr.top, tr.right - tr.left, tr.bottom - tr.top, TRUE);
    int w0 = std::max(140, int(tr.right - tr.left) / 3);
    ListView_SetColumnWidth(g.props, 0, w0);
    ListView_SetColumnWidth(g.props, 1, std::max(100, int(tr.right - tr.left) - w0 - 24));
}

HFONT MakeFont(const wchar_t* face, int pt, bool fromSystem) {
    if (fromSystem) {
        NONCLIENTMETRICSW ncm{};
        ncm.cbSize = sizeof ncm;
        SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, sizeof ncm, &ncm, 0);
        return CreateFontIndirectW(&ncm.lfMessageFont);
    }
    HDC dc = GetDC(nullptr);
    int h = -MulDiv(pt, GetDeviceCaps(dc, LOGPIXELSY), 72);
    ReleaseDC(nullptr, dc);
    return CreateFontW(h, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, FIXED_PITCH, face);
}

WNDPROC g_searchProc = nullptr;
LRESULT CALLBACK SearchProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_KEYDOWN && wp == VK_RETURN) { FindNext(); return 0; }
    if (msg == WM_CHAR && (wp == VK_RETURN || wp == 1 /*ctrl+a*/)) {
        if (wp == 1) SendMessageW(h, EM_SETSEL, 0, -1);
        return 0;
    }
    return CallWindowProcW(g_searchProc, h, msg, wp, lp);
}

LRESULT CALLBACK MainProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_CREATE: {
        g.main = h;
        g.uiFont = MakeFont(nullptr, 9, true);
        g.monoFont = MakeFont(L"Consolas", 10, false);
        DWORD es = WS_CHILD | WS_VSCROLL | WS_HSCROLL | ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL | ES_AUTOHSCROLL | ES_NOHIDESEL;
        g.search = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"", WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL, 0, 0, 0, 0, h, reinterpret_cast<HMENU>(IDC_SEARCH), g.inst, nullptr);
        SendMessageW(g.search, EM_SETCUEBANNER, TRUE, reinterpret_cast<LPARAM>(L"Find chunk (name, type, value)..."));
        g_searchProc = reinterpret_cast<WNDPROC>(SetWindowLongPtrW(g.search, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(SearchProc)));
        g.findBtn = CreateWindowExW(0, L"BUTTON", L"Find next", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, 0, 0, 0, 0, h, reinterpret_cast<HMENU>(IDC_FINDBTN), g.inst, nullptr);
        g.tree = CreateWindowExW(WS_EX_CLIENTEDGE, WC_TREEVIEWW, L"", WS_CHILD | WS_VISIBLE | TVS_HASBUTTONS | TVS_HASLINES | TVS_LINESATROOT | TVS_SHOWSELALWAYS,
                                 0, 0, 0, 0, h, reinterpret_cast<HMENU>(IDC_TREE), g.inst, nullptr);
        TreeView_SetExtendedStyle(g.tree, TVS_EX_DOUBLEBUFFER, TVS_EX_DOUBLEBUFFER);
        g.tabs = CreateWindowExW(0, WC_TABCONTROLW, L"", WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS, 0, 0, 0, 0, h, reinterpret_cast<HMENU>(IDC_TABS), g.inst, nullptr);
        const wchar_t* names[] = {L"Properties", L"Details", L"Hex", L"Preview"};
        for (int i = 0; i < 4; ++i) {
            TCITEMW ti{};
            ti.mask = TCIF_TEXT;
            ti.pszText = const_cast<wchar_t*>(names[i]);
            SendMessageW(g.tabs, TCM_INSERTITEMW, i, reinterpret_cast<LPARAM>(&ti));
        }
        g.props = CreateWindowExW(WS_EX_CLIENTEDGE, WC_LISTVIEWW, L"", WS_CHILD | LVS_REPORT | LVS_SHOWSELALWAYS, 0, 0, 0, 0, h, reinterpret_cast<HMENU>(IDC_PROPS), g.inst, nullptr);
        ListView_SetExtendedListViewStyle(g.props, LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES | LVS_EX_DOUBLEBUFFER | LVS_EX_LABELTIP);
        LVCOLUMNW col{};
        col.mask = LVCF_TEXT | LVCF_WIDTH;
        col.cx = 180;
        col.pszText = const_cast<wchar_t*>(L"Property");
        SendMessageW(g.props, LVM_INSERTCOLUMNW, 0, reinterpret_cast<LPARAM>(&col));
        col.cx = 400;
        col.pszText = const_cast<wchar_t*>(L"Value");
        SendMessageW(g.props, LVM_INSERTCOLUMNW, 1, reinterpret_cast<LPARAM>(&col));
        g.details = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"", es, 0, 0, 0, 0, h, reinterpret_cast<HMENU>(IDC_DETAILS), g.inst, nullptr);
        g.hex = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"", es, 0, 0, 0, 0, h, reinterpret_cast<HMENU>(IDC_HEX), g.inst, nullptr);
        SendMessageW(g.details, EM_SETLIMITTEXT, 0x7ffffffe, 0);
        SendMessageW(g.hex, EM_SETLIMITTEXT, 0x7ffffffe, 0);
        g.preview = CreateWindowExW(WS_EX_CLIENTEDGE, L"LvlViewerPreview", L"", WS_CHILD | WS_CLIPCHILDREN | WS_TABSTOP, 0, 0, 0, 0, h, reinterpret_cast<HMENU>(IDC_PREVIEW), g.inst, nullptr);
        g.sndList = CreateWindowExW(WS_EX_CLIENTEDGE, L"LISTBOX", L"", WS_CHILD | WS_VSCROLL | LBS_NOTIFY | LBS_NOINTEGRALHEIGHT, 0, 0, 0, 0, g.preview, reinterpret_cast<HMENU>(IDC_SND_LIST), g.inst, nullptr);
        g.sndPlay = CreateWindowExW(0, L"BUTTON", L"Play", WS_CHILD | BS_PUSHBUTTON, 0, 0, 0, 0, g.preview, reinterpret_cast<HMENU>(IDC_SND_PLAY), g.inst, nullptr);
        g.sndStop = CreateWindowExW(0, L"BUTTON", L"Stop", WS_CHILD | BS_PUSHBUTTON, 0, 0, 0, 0, g.preview, reinterpret_cast<HMENU>(IDC_SND_STOP), g.inst, nullptr);
        g.sndExport = CreateWindowExW(0, L"BUTTON", L"Export WAV...", WS_CHILD | BS_PUSHBUTTON, 0, 0, 0, 0, g.preview, reinterpret_cast<HMENU>(IDC_SND_EXPORT), g.inst, nullptr);
        g.status = CreateWindowExW(0, STATUSCLASSNAMEW, L"", WS_CHILD | WS_VISIBLE | SBARS_SIZEGRIP, 0, 0, 0, 0, h, reinterpret_cast<HMENU>(IDC_STATUS), g.inst, nullptr);
        HWND withUi[] = {g.search, g.findBtn, g.tree, g.tabs, g.props, g.status, g.sndPlay, g.sndStop, g.sndExport};
        for (HWND w : withUi) SendMessageW(w, WM_SETFONT, reinterpret_cast<WPARAM>(g.uiFont), TRUE);
        HWND withMono[] = {g.details, g.hex, g.sndList};
        for (HWND w : withMono) SendMessageW(w, WM_SETFONT, reinterpret_cast<WPARAM>(g.monoFont), TRUE);
        ShowTab(0);
        DragAcceptFiles(h, TRUE);
        SetStatus(0, L"Open a .lvl file (Ctrl+O) or drop one on this window.");
        return 0;
    }
    case WM_SIZE: Layout(); return 0;
    case WM_GETMINMAXINFO: reinterpret_cast<MINMAXINFO*>(lp)->ptMinTrackSize = {640, 400}; return 0;
    case WM_SETCURSOR:
        if (LOWORD(lp) == HTCLIENT) {
            POINT p;
            GetCursorPos(&p);
            ScreenToClient(h, &p);
            if (p.x >= g.splitX && p.x < g.splitX + 5 && p.y > g.toolbarH) { SetCursor(LoadCursor(nullptr, IDC_SIZEWE)); return TRUE; }
        }
        break;
    case WM_LBUTTONDOWN:
        if (GET_X_LPARAM(lp) >= g.splitX && GET_X_LPARAM(lp) < g.splitX + 5) { g.dragging = true; SetCapture(h); }
        return 0;
    case WM_MOUSEMOVE:
        if (g.dragging) { g.splitX = GET_X_LPARAM(lp); Layout(); }
        return 0;
    case WM_LBUTTONUP:
        if (g.dragging) { g.dragging = false; ReleaseCapture(); }
        return 0;
    case WM_DROPFILES: {
        wchar_t p[MAX_PATH * 4];
        if (DragQueryFileW(reinterpret_cast<HDROP>(wp), 0, p, MAX_PATH * 4)) OpenFile(p);
        DragFinish(reinterpret_cast<HDROP>(wp));
        return 0;
    }
    case WM_INITMENUPOPUP: EnableMenuItems(reinterpret_cast<HMENU>(wp)); return 0;
    case WM_COMMAND:
        if (LOWORD(wp) == IDC_SND_LIST && HIWORD(wp) == LBN_DBLCLK) { PlaySelectedSample(false); return 0; }
        OnCommand(LOWORD(wp));
        return 0;
    case WM_CONTEXTMENU:
        if (reinterpret_cast<HWND>(wp) == g.tree && g.file) {
            POINT p{GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
            if (p.x == -1) {   // keyboard
                RECT r;
                if (g.sel && TreeView_GetItemRect(g.tree, g.items[g.sel], &r, TRUE)) { p = {r.left, r.bottom}; ClientToScreen(g.tree, &p); }
            } else {
                TVHITTESTINFO hi{};
                hi.pt = p;
                ScreenToClient(g.tree, &hi.pt);
                if (HTREEITEM it = TreeView_HitTest(g.tree, &hi)) TreeView_SelectItem(g.tree, it);
            }
            HMENU m = CreatePopupMenu();
            AppendMenuW(m, MF_STRING, IDM_COPY_LABEL, L"Copy label");
            AppendMenuW(m, MF_STRING, IDM_EXPAND, L"Expand all below");
            AppendMenuW(m, MF_SEPARATOR, 0, nullptr);
            AppendMenuW(m, MF_STRING, IDM_EXPORT_RAW, L"Export raw chunk...");
            AppendMenuW(m, MF_STRING, IDM_SAVE_DETAILS, L"Save details as text...");
            AppendMenuW(m, MF_STRING, IDM_EXPORT_TGA, L"Export texture as TGA...");
            AppendMenuW(m, MF_STRING, IDM_EXPORT_DDS, L"Export texture as DDS...");
            AppendMenuW(m, MF_STRING, IDM_EXPORT_OBJ, L"Export model as OBJ...");
            AppendMenuW(m, MF_STRING, IDM_EXPORT_WAV, L"Export sound sample as WAV...");
            AppendMenuW(m, MF_STRING, IDM_EXPORT_LUAC, L"Export script bytecode...");
            EnableMenuItems(m);
            TrackPopupMenu(m, TPM_RIGHTBUTTON, p.x, p.y, 0, h, nullptr);
            DestroyMenu(m);
            return 0;
        }
        break;
    case WM_NOTIFY: {
        auto* nm = reinterpret_cast<NMHDR*>(lp);
        if (nm->idFrom == IDC_TREE) {
            if (nm->code == TVN_ITEMEXPANDINGW) {
                auto* tv = reinterpret_cast<NMTREEVIEWW*>(lp);
                if (tv->action == TVE_EXPAND) Populate(reinterpret_cast<const Chunk*>(tv->itemNew.lParam));
            } else if (nm->code == TVN_SELCHANGEDW) {
                auto* tv = reinterpret_cast<NMTREEVIEWW*>(lp);
                SelectChunk(reinterpret_cast<const Chunk*>(tv->itemNew.lParam));
            } else if (nm->code == TVN_KEYDOWN) {
                auto* kd = reinterpret_cast<NMTVKEYDOWN*>(lp);
                if (kd->wVKey == VK_MULTIPLY) { OnCommand(IDM_EXPAND); return 1; }
            }
        } else if (nm->idFrom == IDC_TABS && nm->code == TCN_SELCHANGE) {
            int i = TabCtrl_GetCurSel(g.tabs);
            ShowTab(i);
            if (i == 3) SetFocus(g.preview);
        }
        return 0;
    }
    case WM_DESTROY:
        PlaySoundW(nullptr, nullptr, 0);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}

} // namespace

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, LPWSTR, int show) {
    SetProcessDPIAware();
    g.inst = inst;
    INITCOMMONCONTROLSEX icc{sizeof icc, ICC_TREEVIEW_CLASSES | ICC_LISTVIEW_CLASSES | ICC_TAB_CLASSES | ICC_BAR_CLASSES};
    InitCommonControlsEx(&icc);
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);

    // optional user names for hashes
    Dict().LoadTextFile(ExeDir() + L"\\LvlViewer_hashes.txt");

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof wc;
    wc.lpfnWndProc = PreviewProc;
    wc.hInstance = inst;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.lpszClassName = L"LvlViewerPreview";
    wc.style = CS_HREDRAW | CS_VREDRAW;
    RegisterClassExW(&wc);
    wc.lpfnWndProc = MainProc;
    wc.lpszClassName = L"LvlViewerMain";
    wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_BTNFACE + 1);
    wc.hIcon = LoadIcon(nullptr, IDI_APPLICATION);
    RegisterClassExW(&wc);

    HDC dc = GetDC(nullptr);
    int dpi = GetDeviceCaps(dc, LOGPIXELSX);
    ReleaseDC(nullptr, dc);
    g.splitX = MulDiv(420, dpi, 96);
    g.toolbarH = MulDiv(30, dpi, 96);
    HWND h = CreateWindowExW(0, L"LvlViewerMain", kAppName, WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT,
                             MulDiv(1280, dpi, 96), MulDiv(800, dpi, 96), nullptr, BuildMenu(), inst, nullptr);
    ShowWindow(h, show);
    UpdateWindow(h);

    ACCEL acc[] = {
        {FCONTROL | FVIRTKEY, 'O', IDM_OPEN}, {FVIRTKEY, VK_F5, IDM_RELOAD}, {FCONTROL | FVIRTKEY, 'F', IDM_FIND},
        {FVIRTKEY, VK_F3, IDM_FIND_NEXT}, {FCONTROL | FVIRTKEY, 'S', IDM_SAVE_DETAILS},
    };
    g.accel = CreateAcceleratorTableW(acc, int(sizeof acc / sizeof acc[0]));

    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (argv && argc > 1) OpenFile(argv[1]);
    if (argv) LocalFree(argv);

    MSG m;
    while (GetMessageW(&m, nullptr, 0, 0) > 0) {
        if (TranslateAcceleratorW(h, g.accel, &m)) continue;
        TranslateMessage(&m);
        DispatchMessageW(&m);
    }
    CoUninitialize();
    return int(m.wParam);
}
