// Renderer.cpp - Direct3D 9 fixed-function renderer (no D3DX needed).
#include "Renderer.h"

#include "../../LvlViewer/src/Texture.h"

#include <algorithm>
#include <array>
#include <cstdio>

using namespace world;

namespace {

template <class T> void SafeRelease(T*& p) {
    if (p) { p->Release(); p = nullptr; }
}

DWORD F2DW(float f) { DWORD d; std::memcpy(&d, &f, 4); return d; }

const DWORD kTerrainFvf = D3DFVF_XYZ | D3DFVF_DIFFUSE | D3DFVF_TEX1;
const DWORD kModelFvf = D3DFVF_XYZ | D3DFVF_NORMAL | D3DFVF_TEX1;
const DWORD kLineFvf = D3DFVF_XYZ | D3DFVF_DIFFUSE;
const DWORD kTextFvf = D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_TEX1;

struct TerrainVtx { float x, y, z; DWORD color; float u, v; };
struct ModelVtx { float x, y, z, nx, ny, nz, u, v; };

bool IsDxt(uint32_t fmt) { return fmt == MAKEFOURCC('D', 'X', 'T', '1') || fmt == MAKEFOURCC('D', 'X', 'T', '2') || fmt == MAKEFOURCC('D', 'X', 'T', '3') || fmt == MAKEFOURCC('D', 'X', 'T', '4') || fmt == MAKEFOURCC('D', 'X', 'T', '5'); }

int BytesPerPixel(uint32_t fmt) {
    switch (fmt) {
    case D3DFMT_A8R8G8B8: case D3DFMT_X8R8G8B8: return 4;
    case D3DFMT_R5G6B5: case D3DFMT_A1R5G5B5: case D3DFMT_X1R5G5B5: case D3DFMT_A4R4G4B4: case D3DFMT_A8L8: return 2;
    case D3DFMT_L8: case D3DFMT_A8: return 1;
    default: return 0;
    }
}

bool FormatHasAlpha(uint32_t fmt) {
    return fmt == MAKEFOURCC('D', 'X', 'T', '3') || fmt == MAKEFOURCC('D', 'X', 'T', '5') || fmt == MAKEFOURCC('D', 'X', 'T', '1') ||
           fmt == D3DFMT_A8R8G8B8 || fmt == D3DFMT_A1R5G5B5 || fmt == D3DFMT_A4R4G4B4 || fmt == D3DFMT_A8L8 || fmt == D3DFMT_A8;
}

DWORD RegionColor(const std::string& name) {
    std::string n = Lower(name);
    if (n.find("capture") != std::string::npos) return 0xffffe040;
    if (n.find("control") != std::string::npos) return 0xffff9020;
    if (n.find("death") != std::string::npos || n.find("kill") != std::string::npos) return 0xffff3030;
    if (n.find("sound") != std::string::npos || n.find("snd") != std::string::npos) return 0xffa0a0a0;
    return 0xff40e0ff;
}

DWORD LabelColor(const std::string& label) {
    if (label == "commandpost") return 0xffffd040;
    if (label == "vehiclespawn") return 0xff40a0ff;
    if (label == "soldier" || label == "hover" || label == "walker" || label == "flyer" || label == "commandwalker") return 0xff60ff60;
    if (label == "armedbuilding" || label == "destructablebuilding" || label == "powerupstation") return 0xffff8040;
    if (label == "soundambientstatic" || label == "soundambient" || label.find("sound") != std::string::npos) return 0xffb0b0b0;
    return 0xffe080ff;
}

} // namespace

// ---- device ---------------------------------------------------------------------------------------
bool Renderer::Init(HWND wnd, std::string& err) {
    wnd_ = wnd;
    RECT rc;
    GetClientRect(wnd, &rc);
    width_ = std::max<int>(1, rc.right - rc.left);
    height_ = std::max<int>(1, rc.bottom - rc.top);
    d3d_ = Direct3DCreate9(D3D_SDK_VERSION);
    if (!d3d_) { err = "Direct3DCreate9 failed (is DirectX 9 available?)"; return false; }
    D3DADAPTER_IDENTIFIER9 id{};
    if (SUCCEEDED(d3d_->GetAdapterIdentifier(D3DADAPTER_DEFAULT, 0, &id))) deviceName_ = id.Description;
    if (!CreateDevice(err)) return false;
    CreateFontTexture();
    return true;
}

bool Renderer::CreateDevice(std::string& err) {
    pp_ = D3DPRESENT_PARAMETERS{};
    pp_.Windowed = TRUE;
    pp_.SwapEffect = D3DSWAPEFFECT_DISCARD;
    pp_.BackBufferFormat = D3DFMT_UNKNOWN;
    pp_.BackBufferWidth = UINT(width_);
    pp_.BackBufferHeight = UINT(height_);
    pp_.EnableAutoDepthStencil = TRUE;
    pp_.AutoDepthStencilFormat = D3DFMT_D24S8;
    pp_.PresentationInterval = D3DPRESENT_INTERVAL_ONE;
    pp_.hDeviceWindow = wnd_;
    if (FAILED(d3d_->CheckDeviceFormat(D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, D3DFMT_X8R8G8B8, D3DUSAGE_DEPTHSTENCIL, D3DRTYPE_SURFACE, D3DFMT_D24S8)))
        pp_.AutoDepthStencilFormat = D3DFMT_D16;
    D3DCAPS9 caps{};
    d3d_->GetDeviceCaps(D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, &caps);
    DWORD vp = (caps.DevCaps & D3DDEVCAPS_HWTRANSFORMANDLIGHT) ? D3DCREATE_HARDWARE_VERTEXPROCESSING : D3DCREATE_SOFTWARE_VERTEXPROCESSING;
    HRESULT hr = d3d_->CreateDevice(D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, wnd_, vp | D3DCREATE_FPU_PRESERVE, &pp_, &dev_);
    if (FAILED(hr)) hr = d3d_->CreateDevice(D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, wnd_, D3DCREATE_SOFTWARE_VERTEXPROCESSING | D3DCREATE_FPU_PRESERVE, &pp_, &dev_);
    if (FAILED(hr)) {
        char b[64];
        std::snprintf(b, sizeof b, "CreateDevice failed (0x%08lx)", static_cast<unsigned long>(hr));
        err = b;
        return false;
    }
    index32_ = caps.MaxVertexIndex > 0xffff;
    return true;
}

void Renderer::Shutdown() {
    ReleaseScene();
    SafeRelease(font_);
    SafeRelease(dev_);
    SafeRelease(d3d_);
}

void Renderer::Resize(int w, int h) {
    if (w <= 0 || h <= 0 || !dev_) return;
    if (w == width_ && h == height_) return;
    width_ = w;
    height_ = h;
    pp_.BackBufferWidth = UINT(w);
    pp_.BackBufferHeight = UINT(h);
    // every resource lives in the managed pool, so a reset needs no reloading
    if (FAILED(dev_->Reset(&pp_))) lost_ = true;
}

// ---- scene resources ------------------------------------------------------------------------------
void Renderer::ReleaseScene() {
    for (auto& [k, t] : textures_) SafeRelease(t.tex);
    textures_.clear();
    for (auto& b : terrain_)
        for (auto& x : b.buffers) { SafeRelease(x.vb); SafeRelease(x.ib); }
    terrain_.clear();
    for (auto& x : water_) { SafeRelease(x.vb); SafeRelease(x.ib); }
    water_.clear();
    waterTex_ = nullptr;
    for (auto& m : models_) { SafeRelease(m.vb); SafeRelease(m.ib); }
    models_.clear();
}

void Renderer::SetScene(const Scene* scene, const Resources* res) {
    ReleaseScene();
    scene_ = scene;
    res_ = res;
    if (!scene_ || !dev_) return;
    BuildTerrain();
    BuildModels();
}

IDirect3DTexture9* Renderer::UploadTexture(const File& f, const Chunk* tex, bool& alpha) {
    auto formats = lvl::TextureFormats(f, tex);
    for (auto& L : formats) {
        if (L.type != 1 || L.width <= 0 || L.height <= 0) continue;
        bool dxt = IsDxt(L.format);
        int bpp = BytesPerPixel(L.format);
        if (!dxt && !bpp) continue;
        if (FAILED(d3d_->CheckDeviceFormat(D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, D3DFMT_X8R8G8B8, 0, D3DRTYPE_TEXTURE, D3DFORMAT(L.format)))) continue;
        // every mip in linear (PC) layout; Xbox data is unswizzled by TextureMip
        std::vector<std::vector<uint8_t>> mips;
        for (int mip = 0; mip < std::max(1, L.mips); ++mip) {
            std::vector<uint8_t> d;
            if (!lvl::TextureMip(f, L, 0, mip, d)) break;
            mips.push_back(std::move(d));
        }
        if (mips.empty()) continue;
        IDirect3DTexture9* t = nullptr;
        if (FAILED(dev_->CreateTexture(UINT(L.width), UINT(L.height), UINT(mips.size()), 0, D3DFORMAT(L.format), D3DPOOL_MANAGED, &t, nullptr))) continue;
        bool ok = true;
        for (UINT mip = 0; mip < mips.size() && ok; ++mip) {
            int w = std::max(1, L.width >> mip), h = std::max(1, L.height >> mip);
            size_t rows, rowBytes;
            if (dxt) {
                rows = size_t(std::max(1, (h + 3) / 4));
                rowBytes = size_t(std::max(1, (w + 3) / 4)) * (L.format == MAKEFOURCC('D', 'X', 'T', '1') ? 8 : 16);
            } else {
                rows = size_t(h);
                rowBytes = size_t(w) * size_t(bpp);
            }
            D3DLOCKED_RECT lr;
            if (FAILED(t->LockRect(mip, &lr, nullptr, 0))) { ok = false; break; }
            const uint8_t* src = mips[mip].data();
            for (size_t r = 0; r < rows; ++r)
                std::memcpy(static_cast<uint8_t*>(lr.pBits) + r * size_t(lr.Pitch), src + r * rowBytes, std::min(rowBytes, size_t(lr.Pitch)));
            t->UnlockRect(mip);
        }
        if (!ok) { t->Release(); continue; }
        alpha = FormatHasAlpha(L.format);
        return t;
    }
    // fallback: decode to A8R8G8B8 and let the driver build mips
    lvl::Image img;
    std::string desc, err;
    if (!lvl::DecodeTextureFor(f, tex, img, desc, err) || img.width <= 0) return nullptr;
    IDirect3DTexture9* t = nullptr;
    if (FAILED(dev_->CreateTexture(UINT(img.width), UINT(img.height), 0, D3DUSAGE_AUTOGENMIPMAP, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &t, nullptr)) &&
        FAILED(dev_->CreateTexture(UINT(img.width), UINT(img.height), 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &t, nullptr)))
        return nullptr;
    D3DLOCKED_RECT lr;
    if (SUCCEEDED(t->LockRect(0, &lr, nullptr, 0))) {
        for (int y = 0; y < img.height; ++y)
            std::memcpy(static_cast<uint8_t*>(lr.pBits) + size_t(y) * size_t(lr.Pitch), img.pixels.data() + size_t(y) * img.width, size_t(img.width) * 4);
        t->UnlockRect(0);
    }
    alpha = img.hasAlpha;
    return t;
}

IDirect3DTexture9* Renderer::Texture(const std::string& name, bool* hasAlpha) {
    if (name.empty() || !res_) return nullptr;
    std::string key = TexKey(name);
    auto it = textures_.find(key);
    if (it == textures_.end()) {
        GpuTexture g;
        ChunkRef r = res_->Texture(key);
        if (r) g.tex = UploadTexture(*r.file, r.chunk, g.alpha);
        it = textures_.emplace(key, g).first;
    }
    if (hasAlpha) *hasAlpha = it->second.alpha;
    return it->second.tex;
}

template <class V>
void Renderer::AppendBuffers(std::vector<Buffer>& out, const std::vector<V>& verts, const std::vector<uint32_t>& tris, DWORD fvf) {
    // split into chunks of at most 65535 vertices with 16-bit indices
    size_t i = 0;
    while (i + 2 < tris.size()) {
        std::vector<V> cv;
        std::vector<uint16_t> ci;
        std::vector<int32_t> remap(verts.size(), -1);
        while (i + 2 < tris.size() && cv.size() + 3 < 0xffff) {
            for (int k = 0; k < 3; ++k) {
                uint32_t src = tris[i + size_t(k)];
                if (remap[src] < 0) {
                    remap[src] = int32_t(cv.size());
                    cv.push_back(verts[src]);
                }
                ci.push_back(uint16_t(remap[src]));
            }
            i += 3;
        }
        Buffer b;
        b.stride = sizeof(V);
        b.fvf = fvf;
        b.verts = UINT(cv.size());
        b.tris = UINT(ci.size() / 3);
        void* p = nullptr;
        if (FAILED(dev_->CreateVertexBuffer(UINT(cv.size() * sizeof(V)), D3DUSAGE_WRITEONLY, fvf, D3DPOOL_MANAGED, &b.vb, nullptr))) return;
        if (SUCCEEDED(b.vb->Lock(0, 0, &p, 0))) { std::memcpy(p, cv.data(), cv.size() * sizeof(V)); b.vb->Unlock(); }
        if (FAILED(dev_->CreateIndexBuffer(UINT(ci.size() * 2), D3DUSAGE_WRITEONLY, D3DFMT_INDEX16, D3DPOOL_MANAGED, &b.ib, nullptr))) { SafeRelease(b.vb); return; }
        if (SUCCEEDED(b.ib->Lock(0, 0, &p, 0))) { std::memcpy(p, ci.data(), ci.size() * 2); b.ib->Unlock(); }
        out.push_back(b);
    }
}

static void LayerUv(const TerrainLayer& L, const Vec3& p, float& u, float& v) {
    float a, b;
    switch (L.axis) {
    case 1: a = p.x; b = p.y; break;
    case 2: a = p.y; b = p.z; break;
    case 3: a = p.z; b = p.x; break;
    case 4: a = p.y; b = p.x; break;
    case 5: a = p.z; b = p.y; break;
    default: a = p.x; b = p.z; break;
    }
    float s = L.scale > 0.001f ? L.scale : 16.f;
    u = a / s;
    v = b / s;
    if (L.rotation != 0) {
        float c = std::cos(L.rotation), sn = std::sin(L.rotation);
        float ru = u * c - v * sn, rv = u * sn + v * c;
        u = ru;
        v = rv;
    }
}

void Renderer::BuildTerrain() {
    const Terrain& t = scene_->terrain;
    if (!t.present || t.patches.empty()) return;
    // key: (pass, layer) -> geometry
    struct Geo { std::vector<TerrainVtx> v; std::vector<uint32_t> i; };
    std::map<std::pair<int, int>, Geo> geo;
    auto add = [&](int pass, int layer, const std::vector<TerrainVertex>& verts, const std::vector<uint32_t>& tris, bool useAlpha, bool light) {
        Geo& g = geo[{pass, layer}];
        uint32_t base = uint32_t(g.v.size());
        const TerrainLayer* L = layer >= 0 && size_t(layer) < t.layers.size() ? &t.layers[size_t(layer)] : nullptr;
        for (auto& tv : verts) {
            TerrainVtx o;
            o.x = tv.pos.x; o.y = tv.pos.y; o.z = tv.pos.z;
            o.u = o.v = 0;
            if (L) LayerUv(*L, tv.pos, o.u, o.v);
            if (light) o.color = 0xff000000u | (tv.color & 0xffffff);
            else o.color = useAlpha ? ((tv.color & 0xff000000u) | 0xffffff) : 0xffffffffu;
            g.v.push_back(o);
        }
        for (uint32_t i : tris) g.i.push_back(base + i);
    };
    for (auto& p : t.patches) {
        add(0, p.layers[0], p.verts, p.tris, false, false);
        if (p.layers.size() >= 2) add(1, p.layers[1], p.verts, p.tris, true, false);
        for (size_t e = 0; e < p.extra.size(); ++e) add(2 + int(e), p.extra[e].layer, p.extra[e].verts, p.extra[e].tris, true, false);
        add(100, -1, p.verts, p.tris, false, true);
    }
    for (auto& [key, g] : geo) {
        TerrainBatch b;
        b.pass = key.first == 100 ? -1 : key.first;
        if (key.second >= 0) b.tex = Texture(t.layers[size_t(key.second)].texture);
        AppendBuffers(b.buffers, g.v, g.i, kTerrainFvf);
        terrain_.push_back(std::move(b));
    }
    // light pass last
    std::stable_sort(terrain_.begin(), terrain_.end(), [](const TerrainBatch& a, const TerrainBatch& b) {
        auto k = [](int p) { return p < 0 ? 1000 : p; };
        return k(a.pass) < k(b.pass);
    });

    // water
    if (!t.water.empty()) {
        waterTex_ = Texture(t.waterTexture);
        std::vector<TerrainVtx> v;
        std::vector<uint32_t> idx;
        DWORD c = t.waterColor;
        if ((c >> 24) == 0 || (c >> 24) == 0xff) c = (c & 0xffffff) | 0x99000000u;
        if ((c & 0xffffff) == 0xffffff && !waterTex_) c = 0x99305878;
        for (auto& w : t.water) {
            uint32_t base = uint32_t(v.size());
            for (size_t i = 0; i < w.pos.size(); ++i) v.push_back({w.pos[i].x, w.pos[i].y, w.pos[i].z, c, w.uv[i * 2], w.uv[i * 2 + 1]});
            for (uint32_t i : w.tris) idx.push_back(base + i);
        }
        AppendBuffers(water_, v, idx, kTerrainFvf);
    }
}

void Renderer::BuildModels() {
    models_.resize(scene_->models.size());
    for (size_t mi = 0; mi < scene_->models.size(); ++mi) {
        const Model& m = scene_->models[mi];
        GpuModel& g = models_[mi];
        g.verts = UINT(m.pos.size());
        g.hasNormals = !m.normal.empty();
        g.center = (m.min + m.max) * 0.5f;
        g.radius = Length(m.max - m.min) * 0.5f;
        if (m.pos.empty() || m.indices.empty()) continue;
        bool big = m.pos.size() > 0xffff;
        if (big && !index32_) continue;
        std::vector<ModelVtx> v(m.pos.size());
        for (size_t i = 0; i < m.pos.size(); ++i) {
            ModelVtx& o = v[i];
            o.x = m.pos[i].x; o.y = m.pos[i].y; o.z = m.pos[i].z;
            Vec3 n = g.hasNormals ? m.normal[i] : Vec3(0, 1, 0);
            o.nx = n.x; o.ny = n.y; o.nz = n.z;
            o.u = m.uv.empty() ? 0 : m.uv[i * 2];
            o.v = m.uv.empty() ? 0 : m.uv[i * 2 + 1];
        }
        void* p = nullptr;
        if (FAILED(dev_->CreateVertexBuffer(UINT(v.size() * sizeof(ModelVtx)), D3DUSAGE_WRITEONLY, kModelFvf, D3DPOOL_MANAGED, &g.vb, nullptr))) continue;
        if (SUCCEEDED(g.vb->Lock(0, 0, &p, 0))) { std::memcpy(p, v.data(), v.size() * sizeof(ModelVtx)); g.vb->Unlock(); }
        UINT isize = UINT(m.indices.size() * (big ? 4 : 2));
        if (FAILED(dev_->CreateIndexBuffer(isize, D3DUSAGE_WRITEONLY, big ? D3DFMT_INDEX32 : D3DFMT_INDEX16, D3DPOOL_MANAGED, &g.ib, nullptr))) { SafeRelease(g.vb); continue; }
        if (SUCCEEDED(g.ib->Lock(0, 0, &p, 0))) {
            if (big) std::memcpy(p, m.indices.data(), isize);
            else {
                auto* d = static_cast<uint16_t*>(p);
                for (size_t i = 0; i < m.indices.size(); ++i) d[i] = uint16_t(m.indices[i]);
            }
            g.ib->Unlock();
        }
        for (auto& part : m.parts) {
            GpuPart gp;
            gp.tex = Texture(part.texture, &gp.texAlpha);
            gp.flags = part.flags;
            gp.firstIndex = part.firstIndex;
            gp.tris = part.indexCount / 3;
            g.parts.push_back(gp);
        }
    }
}

// ---- font -------------------------------------------------------------------------------------------
void Renderer::CreateFontTexture() {
    const int size = 512, cell = 20;
    HDC dc = CreateCompatibleDC(nullptr);
    BITMAPINFO bi{};
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = size;
    bi.bmiHeader.biHeight = -size;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    void* bits = nullptr;
    HBITMAP bmp = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (!bmp) { DeleteDC(dc); return; }
    HGDIOBJ oldBmp = SelectObject(dc, bmp);
    HFONT font = CreateFontW(-13, 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                             ANTIALIASED_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Segoe UI");
    HGDIOBJ oldFont = SelectObject(dc, font);
    std::memset(bits, 0, size_t(size) * size * 4);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, RGB(255, 255, 255));
    TEXTMETRICW tm{};
    GetTextMetricsW(dc, &tm);
    fontHeight_ = float(tm.tmHeight);
    for (int ch = 32; ch < 128; ++ch) {
        int gi = ch - 32, cx = (gi % 16) * cell, cy = (gi / 16) * cell;
        wchar_t w = wchar_t(ch);
        SIZE sz{};
        GetTextExtentPoint32W(dc, &w, 1, &sz);
        TextOutW(dc, cx + 1, cy, &w, 1);
        glyphU_[gi] = float(cx) / size;
        glyphV_[gi] = float(cy) / size;
        glyphW_[gi] = float(std::min<LONG>(sz.cx, cell - 1));
    }
    fontCell_ = float(cell);
    fontTexSize_ = float(size);
    if (SUCCEEDED(dev_->CreateTexture(size, size, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &font_, nullptr))) {
        D3DLOCKED_RECT lr;
        if (SUCCEEDED(font_->LockRect(0, &lr, nullptr, 0))) {
            for (int y = 0; y < size; ++y) {
                const uint32_t* s = static_cast<const uint32_t*>(bits) + size_t(y) * size;
                uint32_t* d = reinterpret_cast<uint32_t*>(static_cast<uint8_t*>(lr.pBits) + size_t(y) * size_t(lr.Pitch));
                for (int x = 0; x < size; ++x) {
                    uint32_t a = std::max({(s[x] >> 16) & 255u, (s[x] >> 8) & 255u, s[x] & 255u});
                    d[x] = (a << 24) | 0xffffff;
                }
            }
            font_->UnlockRect(0);
        }
    }
    SelectObject(dc, oldFont);
    SelectObject(dc, oldBmp);
    DeleteObject(font);
    DeleteObject(bmp);
    DeleteDC(dc);
}

float Renderer::TextWidth(const std::string& text) const {
    float w = 0;
    for (char c : text) {
        int gi = uint8_t(c) - 32;
        if (gi < 0 || gi >= 96) gi = '?' - 32;
        w += glyphW_[gi];
    }
    return w;
}

void Renderer::Text2D(float x, float y, const std::string& text, DWORD color) {
    if (!font_) return;
    for (int pass = 0; pass < 2; ++pass) {   // shadow, then text
        float cx = x + (pass ? 0 : 1), cy = y + (pass ? 0 : 1);
        DWORD c = pass ? color : (color & 0xff000000u);
        for (char ch : text) {
            int gi = uint8_t(ch) - 32;
            if (gi < 0 || gi >= 96) gi = '?' - 32;
            float w = glyphW_[gi] + 1, h = fontCell_;
            float u0 = glyphU_[gi], v0 = glyphV_[gi], u1 = u0 + w / fontTexSize_, v1 = v0 + h / fontTexSize_;
            float x0 = std::floor(cx) - 0.5f, y0 = std::floor(cy) - 0.5f;
            TextVertex q[6] = {{x0, y0, 0, 1, c, u0, v0}, {x0 + w, y0, 0, 1, c, u1, v0}, {x0, y0 + h, 0, 1, c, u0, v1},
                               {x0 + w, y0, 0, 1, c, u1, v0}, {x0 + w, y0 + h, 0, 1, c, u1, v1}, {x0, y0 + h, 0, 1, c, u0, v1}};
            text_.insert(text_.end(), q, q + 6);
            cx += glyphW_[gi];
        }
    }
}

// ---- frame ------------------------------------------------------------------------------------------
bool Renderer::Project(const Vec3& p, float& sx, float& sy) const {
    const float* m = viewProj_.m;
    float x = p.x * m[0] + p.y * m[4] + p.z * m[8] + m[12];
    float y = p.x * m[1] + p.y * m[5] + p.z * m[9] + m[13];
    float w = p.x * m[3] + p.y * m[7] + p.z * m[11] + m[15];
    if (w < 0.05f) return false;
    sx = (x / w * 0.5f + 0.5f) * width_;
    sy = (0.5f - y / w * 0.5f) * height_;
    return sx > -200 && sy > -50 && sx < width_ + 50 && sy < height_ + 50;
}

void Renderer::SetupFrame(const Camera& cam, const ViewOptions& opt) {
    float aspect = float(width_) / float(std::max(1, height_));
    float farZ = std::max(500.f, opt.drawDistance * 1.2f);
    view_ = Mat4::LookAtRH(cam.pos, cam.Forward(), Vec3(0, 1, 0));
    proj_ = Mat4::PerspectiveRH(cam.fovY, aspect, 0.5f, farZ);
    viewProj_ = view_ * proj_;
    camPos_ = cam.pos;
}

void Renderer::DrawSky(const Camera& cam, const ViewOptions& opt) {
    if (!opt.sky || !scene_ || scene_->sky.skyModels.empty()) return;
    Mat4 view = view_;
    view.m[12] = view.m[13] = view.m[14] = 0;   // rotation only: the dome stays around the camera
    Mat4 proj = Mat4::PerspectiveRH(cam.fovY, float(width_) / float(std::max(1, height_)), 1.f, 200000.f);
    dev_->SetTransform(D3DTS_VIEW, reinterpret_cast<const D3DMATRIX*>(view.m));
    dev_->SetTransform(D3DTS_PROJECTION, reinterpret_cast<const D3DMATRIX*>(proj.m));
    dev_->SetRenderState(D3DRS_ZENABLE, FALSE);
    dev_->SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
    dev_->SetRenderState(D3DRS_FOGENABLE, FALSE);
    for (int mi : scene_->sky.skyModels) {
        if (mi < 0 || size_t(mi) >= models_.size()) continue;
        DrawModel(models_[size_t(mi)], Mat4::Identity(), false, false);
        DrawModel(models_[size_t(mi)], Mat4::Identity(), true, false);
    }
    dev_->SetRenderState(D3DRS_ZENABLE, TRUE);
    dev_->SetRenderState(D3DRS_ZWRITEENABLE, TRUE);
    dev_->SetTransform(D3DTS_VIEW, reinterpret_cast<const D3DMATRIX*>(view_.m));
    dev_->SetTransform(D3DTS_PROJECTION, reinterpret_cast<const D3DMATRIX*>(proj_.m));
}

void Renderer::DrawTerrain(const ViewOptions& opt) {
    if (!opt.terrain || terrain_.empty()) return;
    Mat4 id;
    dev_->SetTransform(D3DTS_WORLD, reinterpret_cast<const D3DMATRIX*>(id.m));
    dev_->SetRenderState(D3DRS_LIGHTING, FALSE);
    dev_->SetFVF(kTerrainFvf);
    for (auto& b : terrain_) {
        if (b.pass < 0) {
            if (!opt.terrainLight) continue;
            // modulate 2x with the baked colour of the vertices
            dev_->SetTexture(0, nullptr);
            dev_->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
            dev_->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_DIFFUSE);
            dev_->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
            dev_->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_DESTCOLOR);
            dev_->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_SRCCOLOR);
            dev_->SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
            // fog towards mid grey = "no change" for a 2x modulate, the texture passes are fogged already
            dev_->SetRenderState(D3DRS_FOGENABLE, opt.fog);
            dev_->SetRenderState(D3DRS_FOGCOLOR, 0xff808080);
        } else {
            dev_->SetTexture(0, b.tex);
            dev_->SetTextureStageState(0, D3DTSS_COLOROP, b.tex ? D3DTOP_MODULATE : D3DTOP_SELECTARG2);
            dev_->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
            dev_->SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
            dev_->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
            dev_->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_DIFFUSE);
            bool blend = b.pass > 0;
            dev_->SetRenderState(D3DRS_ALPHABLENDENABLE, blend);
            dev_->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
            dev_->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
            dev_->SetRenderState(D3DRS_ZWRITEENABLE, !blend);
            dev_->SetRenderState(D3DRS_FOGENABLE, opt.fog);
        }
        for (auto& x : b.buffers) {
            dev_->SetStreamSource(0, x.vb, 0, x.stride);
            dev_->SetIndices(x.ib);
            dev_->DrawIndexedPrimitive(D3DPT_TRIANGLELIST, 0, 0, x.verts, 0, x.tris);
        }
    }
    dev_->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
    dev_->SetRenderState(D3DRS_ZWRITEENABLE, TRUE);
    dev_->SetRenderState(D3DRS_FOGENABLE, opt.fog);
    if (scene_) dev_->SetRenderState(D3DRS_FOGCOLOR, scene_->sky.fogColor);
}

void Renderer::DrawWater(const ViewOptions& opt) {
    if (!opt.water || water_.empty()) return;
    Mat4 id;
    dev_->SetTransform(D3DTS_WORLD, reinterpret_cast<const D3DMATRIX*>(id.m));
    dev_->SetRenderState(D3DRS_LIGHTING, FALSE);
    dev_->SetFVF(kTerrainFvf);
    dev_->SetTexture(0, waterTex_);
    dev_->SetTextureStageState(0, D3DTSS_COLOROP, waterTex_ ? D3DTOP_MODULATE : D3DTOP_SELECTARG2);
    dev_->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
    dev_->SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
    dev_->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
    dev_->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_DIFFUSE);
    dev_->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
    dev_->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
    dev_->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
    dev_->SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
    for (auto& x : water_) {
        dev_->SetStreamSource(0, x.vb, 0, x.stride);
        dev_->SetIndices(x.ib);
        dev_->DrawIndexedPrimitive(D3DPT_TRIANGLELIST, 0, 0, x.verts, 0, x.tris);
    }
    dev_->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
    dev_->SetRenderState(D3DRS_ZWRITEENABLE, TRUE);
}

void Renderer::DrawModel(const GpuModel& m, const Mat4& world, bool transparentPass, bool lighting) {
    if (!m.vb || !m.ib) return;
    bool any = false;
    for (auto& p : m.parts) {
        // SWBF1 flags: only bit 4 means alpha blending here. Bit 0x40 (additive in SWBF2) is set on
        // opaque bump-mapped interiors (Bespin), and 0x10 on lit buildings, so neither is used.
        bool transparent = (p.flags & kMatTransparent) != 0 && !(p.flags & kMatHardEdged);
        if (transparent != transparentPass || !p.tris) continue;
        if (!any) {
            dev_->SetTransform(D3DTS_WORLD, reinterpret_cast<const D3DMATRIX*>(world.m));
            dev_->SetFVF(kModelFvf);
            dev_->SetStreamSource(0, m.vb, 0, sizeof(ModelVtx));
            dev_->SetIndices(m.ib);
            any = true;
        }
        bool lit = lighting && m.hasNormals;
        dev_->SetRenderState(D3DRS_LIGHTING, lit);
        dev_->SetTexture(0, p.tex);
        dev_->SetTextureStageState(0, D3DTSS_COLOROP, p.tex ? D3DTOP_MODULATE : D3DTOP_SELECTARG2);
        dev_->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
        dev_->SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
        dev_->SetTextureStageState(0, D3DTSS_ALPHAOP, p.tex ? D3DTOP_SELECTARG1 : D3DTOP_SELECTARG2);
        dev_->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
        dev_->SetTextureStageState(0, D3DTSS_ALPHAARG2, D3DTA_DIFFUSE);
        bool alphaTest = (p.flags & kMatHardEdged) && p.tex;
        dev_->SetRenderState(D3DRS_ALPHATESTENABLE, alphaTest);
        if (transparentPass) {
            dev_->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
            dev_->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
            dev_->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
        }
        dev_->DrawIndexedPrimitive(D3DPT_TRIANGLELIST, 0, 0, m.verts, p.firstIndex, p.tris);
    }
    if (any) {
        dev_->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
        dev_->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
    }
}

void Renderer::DrawModels(const Camera& cam, const ViewOptions& opt, bool transparentPass) {
    if (!opt.objects || !scene_) return;
    if (transparentPass) dev_->SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
    for (auto& in : scene_->instances) {
        if (in.model < 0 || size_t(in.model) >= models_.size()) continue;
        const GpuModel& gm = models_[size_t(in.model)];
        Vec3 c = in.xf.Point(gm.center);
        Vec3 sc(Length(in.xf.Row(0)), Length(in.xf.Row(1)), Length(in.xf.Row(2)));
        float r = gm.radius * std::max({1.f, sc.x, sc.y, sc.z}) * 1.1f + 1.f;   // generous: never cull too early
        if (Length(c - cam.pos) - r > opt.drawDistance) continue;
        // no frustum culling: every model inside the draw distance is drawn (cheap for this game's
        // assets, and it can never drop a model that is partly on screen)
        DrawModel(gm, in.xf, transparentPass, true);
    }
    dev_->SetRenderState(D3DRS_ZWRITEENABLE, TRUE);
}

void Renderer::Box(const Mat4& xf, const Vec3& mn, const Vec3& mx, DWORD c) {
    Vec3 p[8];
    for (int i = 0; i < 8; ++i) p[i] = xf.Point(Vec3((i & 1) ? mx.x : mn.x, (i & 2) ? mx.y : mn.y, (i & 4) ? mx.z : mn.z));
    static const int e[12][2] = {{0, 1}, {2, 3}, {4, 5}, {6, 7}, {0, 2}, {1, 3}, {4, 6}, {5, 7}, {0, 4}, {1, 5}, {2, 6}, {3, 7}};
    for (auto& k : e) Line(p[k[0]], p[k[1]], c);
}

void Renderer::Circle(const Mat4& xf, float r, float y, DWORD c, int seg) {
    Vec3 prev = xf.Point(Vec3(r, y, 0));
    for (int i = 1; i <= seg; ++i) {
        float a = 6.2831853f * float(i) / float(seg);
        Vec3 p = xf.Point(Vec3(std::cos(a) * r, y, std::sin(a) * r));
        Line(prev, p, c);
        prev = p;
    }
}

void Renderer::Axes(const Mat4& xf, float len) {
    Vec3 o = xf.TranslationPart();
    Line(o, o + Normalize(xf.Row(0)) * len, 0xffff4040);
    Line(o, o + Normalize(xf.Row(1)) * len, 0xff40ff40);
    Line(o, o + Normalize(xf.Row(2)) * len, 0xff4080ff);
}

void Renderer::Label(const Camera& cam, const ViewOptions& opt, const Vec3& p, const std::string& text, DWORD color, bool force) {
    if (!opt.labels && !force) return;
    if (text.empty()) return;
    float d = Length(p - cam.pos);
    if (!force && d > opt.labelDistance) return;
    float sx, sy;
    if (!Project(p, sx, sy)) return;
    // fade with distance
    if (!force) {
        float a = std::min(1.f, 1.5f * (1.f - d / opt.labelDistance) + 0.25f);
        color = (DWORD(a * 255.f) << 24) | (color & 0xffffff);
    }
    Text2D(sx - TextWidth(text) * 0.5f, sy - fontHeight_ - 2, text, color);
}

void Renderer::BuildOverlay(const Camera& cam, const ViewOptions& opt, const Selection& sel) {
    lines_.clear();
    linesTop_.clear();
    text_.clear();
    if (!scene_) return;
    const Scene& s = *scene_;
    depthLines_ = true;
    auto inRange = [&](const Vec3& p, float extra = 0) { return Length(p - cam.pos) < opt.drawDistance + extra; };

    if (opt.grid) {
        const float step = 64.f, half = s.terrain.present ? s.terrain.gridSize * s.terrain.gridUnit * 0.5f : 1024.f;
        float y = s.terrain.present ? s.terrain.min.y : 0;
        for (float v = -half; v <= half + 0.1f; v += step) {
            DWORD c = std::fabs(v) < 0.1f ? 0x90ffffff : 0x50ffffff;
            Line(Vec3(v, y, -half), Vec3(v, y, half), c);
            Line(Vec3(-half, y, v), Vec3(half, y, v), c);
        }
    }

    // object instances: dummies, labels, bounds, hardpoints
    int labels = 0;
    for (size_t i = 0; i < s.instances.size(); ++i) {
        const Instance& in = s.instances[i];
        Vec3 p = in.xf.TranslationPart();
        if (!inRange(p)) continue;
        bool dummy = in.model < 0;
        DWORD c = LabelColor(in.label);
        if (dummy && opt.dummies) {
            if (Length(p - cam.pos) < opt.drawDistance * 0.5f) {
                Box(in.xf, Vec3(-0.75f, 0, -0.75f), Vec3(0.75f, 1.5f, 0.75f), c);
                Vec3 f = Normalize(in.xf.Row(2));
                Line(p + Vec3(0, 0.75f, 0), p + Vec3(0, 0.75f, 0) + f * 2.5f, c);
            }
        }
        if (opt.bounds && !dummy && in.model < int(s.models.size()))
            Box(in.xf, s.models[size_t(in.model)].min, s.models[size_t(in.model)].max, 0x80ffffff);
        if (opt.hardpoints && !dummy && Length(p - cam.pos) < opt.labelDistance)
            for (auto& hp : s.models[size_t(in.model)].hardpoints) Axes(hp.second * in.xf, 0.6f);
        if (opt.labels && (dummy ? opt.dummies : opt.objects) && labels < 400 && Length(p - cam.pos) < opt.labelDistance) {
            std::string t = in.name.empty() ? in.cls : in.name + " (" + in.cls + ")";
            Vec3 top = p + Vec3(0, dummy ? 2.f : 1.f, 0);
            if (!dummy) {
                const Model& m = s.models[size_t(in.model)];
                top = in.xf.Point(Vec3((m.min.x + m.max.x) * 0.5f, m.max.y, (m.min.z + m.max.z) * 0.5f));
            }
            Label(cam, opt, top, t, dummy ? c : 0xffffffff);
            ++labels;
        }
    }
    if (opt.regions)
        for (auto& r : s.regions) {
            Vec3 p = r.xf.TranslationPart();
            if (!inRange(p, 200)) continue;
            DWORD c = RegionColor(r.name);
            if (r.shape == "sphere") {
                Circle(r.xf, r.size.x, 0, c);
                Mat4 rx = Mat4::FromQuat(Quat{0.7071068f, 0, 0, 0.7071068f}, Vec3()) * r.xf;
                Mat4 rz = Mat4::FromQuat(Quat{0, 0, 0.7071068f, 0.7071068f}, Vec3()) * r.xf;
                Circle(rx, r.size.x, 0, c);
                Circle(rz, r.size.x, 0, c);
            } else if (r.shape == "cylinder") {
                Circle(r.xf, r.size.x, -r.size.y, c);
                Circle(r.xf, r.size.x, r.size.y, c);
                for (int k = 0; k < 4; ++k) {
                    float a = 1.5707963f * float(k);
                    Line(r.xf.Point(Vec3(std::cos(a) * r.size.x, -r.size.y, std::sin(a) * r.size.x)),
                         r.xf.Point(Vec3(std::cos(a) * r.size.x, r.size.y, std::sin(a) * r.size.x)), c);
                }
            } else {
                Box(r.xf, -r.size, r.size, c);
            }
            Label(cam, opt, p, r.name, c);
        }
    if (opt.barriers)
        for (auto& b : s.barriers) {
            Vec3 p = b.xf.TranslationPart();
            if (!inRange(p)) continue;
            Vec3 corner[4];
            for (int k = 0; k < 4; ++k) {
                corner[k] = b.xf.Point(Vec3((k == 1 || k == 2) ? b.size.x : -b.size.x, 0, (k >= 2) ? b.size.z : -b.size.z));
                float y;
                if (b.snapped) corner[k].y = p.y;
                else corner[k].y = s.terrain.HeightAt(corner[k].x, corner[k].z, y) ? y : p.y;
            }
            for (int k = 0; k < 4; ++k) {
                Vec3 a = corner[k], c = corner[(k + 1) % 4];
                Line(a + Vec3(0, 0.2f, 0), c + Vec3(0, 0.2f, 0), 0xffff5050);
                Line(a + Vec3(0, 2.5f, 0), c + Vec3(0, 2.5f, 0), 0xffff5050);
                Line(a + Vec3(0, 0.2f, 0), a + Vec3(0, 2.5f, 0), 0xffff5050);
            }
            Label(cam, opt, (corner[0] + corner[2]) * 0.5f + Vec3(0, 2.5f, 0), b.name, 0xffff8080);
        }
    if (opt.hints)
        for (auto& h : s.hints) {
            Vec3 p = h.xf.TranslationPart();
            if (!inRange(p)) continue;
            DWORD c = 0xff60ffd0;
            Line(p, p + Vec3(0, 1.8f, 0), c);
            Vec3 f = Normalize(h.xf.Row(2));
            Line(p + Vec3(0, 1.8f, 0), p + Vec3(0, 1.8f, 0) + f * 1.2f, c);
            Circle(h.xf, 0.5f, 0.05f, c, 8);
            Label(cam, opt, p + Vec3(0, 2.f, 0), h.name + " [" + h.type + "]", c);
        }
    if (opt.paths)
        for (auto& path : s.paths) {
            std::string ln = Lower(path.name);
            DWORD c = ln.find("spawn") != std::string::npos ? 0xff60ff60 : 0xffa0ff40;
            bool spawn = ln.find("spawn") != std::string::npos;
            for (size_t k = 0; k < path.points.size(); ++k) {
                const Vec3& p = path.points[k];
                if (!inRange(p)) continue;
                Line(p - Vec3(0.4f, 0, 0), p + Vec3(0.4f, 0, 0), c);
                Line(p - Vec3(0, 0, 0.4f), p + Vec3(0, 0, 0.4f), c);
                Line(p, p + Vec3(0, 1.2f, 0), c);
                if (k < path.rotations.size()) {
                    Mat4 r = Mat4::FromQuat(path.rotations[k], p);
                    Line(p + Vec3(0, 0.6f, 0), p + Vec3(0, 0.6f, 0) + Normalize(r.Row(2)) * 1.5f, c);
                }
                if (!spawn && k + 1 < path.points.size()) Line(p, path.points[k + 1], c);
            }
            if (!path.points.empty()) Label(cam, opt, path.points[0] + Vec3(0, 1.5f, 0), path.name, c);
        }
    if (opt.planning) {
        for (auto& h : s.hubs) {
            if (!inRange(h.pos)) continue;
            Circle(Mat4::Translation(h.pos), std::max(0.5f, h.radius), 0.2f, 0xffc080ff, 20);
            Label(cam, opt, h.pos + Vec3(0, 1, 0), h.name, 0xffc080ff);
        }
        for (auto& a : s.arcs) {
            const Vec3& p = s.hubs[size_t(a.from)].pos;
            const Vec3& q = s.hubs[size_t(a.to)].pos;
            if (!inRange(p) && !inRange(q)) continue;
            Line(p + Vec3(0, 0.3f, 0), q + Vec3(0, 0.3f, 0), 0xb0a060ff);
        }
    }

    // selection on top of everything
    if (sel.Valid()) {
        depthLines_ = false;
        Mat4 xf;
        Vec3 mn, mx;
        ObjectBounds(s, sel.kind, sel.index, xf, mn, mx);
        Box(xf, mn, mx, 0xffffff00);
        if (sel.kind != ObjKind::PathNode && sel.kind != ObjKind::Hub) Axes(xf, std::max(2.f, Length(mx - mn) * 0.3f));
        if (sel.kind == ObjKind::PathNode) {
            const Path& p = s.paths[size_t(sel.index)];
            for (size_t k = 0; k + 1 < p.points.size(); ++k) Line(p.points[k], p.points[k + 1], 0xffffff00);
        }
        if (sel.kind == ObjKind::Instance && s.instances[size_t(sel.index)].model >= 0)
            for (auto& hp : s.models[size_t(s.instances[size_t(sel.index)].model)].hardpoints) {
                Mat4 w = hp.second * s.instances[size_t(sel.index)].xf;
                Axes(w, 0.8f);
                if (opt.labels) Label(cam, opt, w.TranslationPart(), hp.first, 0xffc0c0ff, true);
            }
        std::vector<KeyValue> props;
        std::string title = Describe(s, sel.kind, sel.index, props);
        Vec3 c = xf.Point((mn + mx) * 0.5f);
        if (sel.kind == ObjKind::PathNode || sel.kind == ObjKind::Hub) c = (mn + mx) * 0.5f;
        Label(cam, opt, c, title, 0xffffff60, true);
        depthLines_ = true;
    }
}

void Renderer::FlushLines(bool depthTest) {
    auto& v = depthTest ? lines_ : linesTop_;
    if (v.empty()) return;
    Mat4 id;
    dev_->SetTransform(D3DTS_WORLD, reinterpret_cast<const D3DMATRIX*>(id.m));
    dev_->SetRenderState(D3DRS_LIGHTING, FALSE);
    dev_->SetRenderState(D3DRS_FOGENABLE, FALSE);
    dev_->SetRenderState(D3DRS_ZENABLE, depthTest);
    dev_->SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
    dev_->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
    dev_->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
    dev_->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
    dev_->SetTexture(0, nullptr);
    dev_->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG2);
    dev_->SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
    dev_->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG2);
    dev_->SetTextureStageState(0, D3DTSS_ALPHAARG2, D3DTA_DIFFUSE);
    dev_->SetFVF(kLineFvf);
    const size_t chunk = 60000;
    for (size_t i = 0; i < v.size(); i += chunk) {
        size_t n = std::min(chunk, v.size() - i) / 2;
        dev_->DrawPrimitiveUP(D3DPT_LINELIST, UINT(n), &v[i], sizeof(LineVertex));
    }
    dev_->SetRenderState(D3DRS_ZENABLE, TRUE);
    dev_->SetRenderState(D3DRS_ZWRITEENABLE, TRUE);
    dev_->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
}

void Renderer::Render(const Camera& cam, const ViewOptions& opt, const Selection& sel, const std::vector<std::string>& hud) {
    if (!dev_) return;
    if (lost_) {
        HRESULT hr = dev_->TestCooperativeLevel();
        if (hr == D3DERR_DEVICELOST) { Sleep(50); return; }
        if (hr == D3DERR_DEVICENOTRESET && FAILED(dev_->Reset(&pp_))) { Sleep(50); return; }
        lost_ = false;
    }
    SetupFrame(cam, opt);
    DWORD clear = 0xff405068;
    if (scene_ && opt.sky) clear = 0xff000000u | (scene_->sky.fogColor & 0xffffff);
    dev_->Clear(0, nullptr, D3DCLEAR_TARGET | D3DCLEAR_ZBUFFER, clear, 1.f, 0);
    if (FAILED(dev_->BeginScene())) return;

    dev_->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
    dev_->SetRenderState(D3DRS_ZENABLE, TRUE);
    dev_->SetRenderState(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
    // low alpha reference: mip-mapped cut-out textures (foliage, fences, grilles) lose alpha in the
    // smaller mips and would vanish at a distance or at grazing angles with the usual 0x80
    dev_->SetRenderState(D3DRS_ALPHAREF, 0x40);
    dev_->SetRenderState(D3DRS_ALPHAFUNC, D3DCMP_GREATEREQUAL);
    dev_->SetRenderState(D3DRS_FILLMODE, opt.wireframe ? D3DFILL_WIREFRAME : D3DFILL_SOLID);
    dev_->SetRenderState(D3DRS_NORMALIZENORMALS, TRUE);
    for (DWORD s = 0; s < 1; ++s) {
        dev_->SetSamplerState(s, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
        dev_->SetSamplerState(s, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
        dev_->SetSamplerState(s, D3DSAMP_MIPFILTER, D3DTEXF_LINEAR);
        dev_->SetSamplerState(s, D3DSAMP_ADDRESSU, D3DTADDRESS_WRAP);
        dev_->SetSamplerState(s, D3DSAMP_ADDRESSV, D3DTADDRESS_WRAP);
    }
    dev_->SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
    dev_->SetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_DISABLE);

    // lighting: sun + ambient from the sky config
    D3DLIGHT9 light{};
    light.Type = D3DLIGHT_DIRECTIONAL;
    Vec3 sunDir = scene_ ? scene_->sky.sunDir : Vec3(-0.4f, -0.8f, -0.3f);
    DWORD sun = scene_ ? scene_->sky.sunColor : 0xffffffff, amb = scene_ ? scene_->sky.ambient : 0xff606060;
    auto chan = [](DWORD c, int sh) { return float((c >> sh) & 255) / 255.f; };
    light.Diffuse = {std::max(0.55f, chan(sun, 16)), std::max(0.55f, chan(sun, 8)), std::max(0.55f, chan(sun, 0)), 1};
    light.Direction = {sunDir.x, sunDir.y, sunDir.z};
    dev_->SetLight(0, &light);
    dev_->LightEnable(0, TRUE);
    D3DMATERIAL9 mat{};
    mat.Diffuse = {1, 1, 1, 1};
    mat.Ambient = {1, 1, 1, 1};
    dev_->SetMaterial(&mat);
    dev_->SetRenderState(D3DRS_AMBIENT, D3DCOLOR_XRGB(int(std::max(0.35f, chan(amb, 16)) * 255), int(std::max(0.35f, chan(amb, 8)) * 255), int(std::max(0.35f, chan(amb, 0)) * 255)));

    // fog
    dev_->SetRenderState(D3DRS_FOGENABLE, opt.fog);
    if (scene_) {
        float fn = scene_->sky.fogNear, ff = scene_->sky.fogFar;
        if (ff <= fn + 1) { fn = opt.drawDistance * 0.3f; ff = opt.drawDistance; }
        dev_->SetRenderState(D3DRS_FOGCOLOR, scene_->sky.fogColor);
        dev_->SetRenderState(D3DRS_FOGTABLEMODE, D3DFOG_LINEAR);
        dev_->SetRenderState(D3DRS_FOGSTART, F2DW(fn));
        dev_->SetRenderState(D3DRS_FOGEND, F2DW(ff));
    }

    DrawSky(cam, opt);
    dev_->SetTransform(D3DTS_VIEW, reinterpret_cast<const D3DMATRIX*>(view_.m));
    dev_->SetTransform(D3DTS_PROJECTION, reinterpret_cast<const D3DMATRIX*>(proj_.m));
    DrawTerrain(opt);
    DrawModels(cam, opt, false);
    DrawWater(opt);
    DrawModels(cam, opt, true);
    dev_->SetRenderState(D3DRS_FILLMODE, D3DFILL_SOLID);
    dev_->SetRenderState(D3DRS_FOGENABLE, FALSE);

    BuildOverlay(cam, opt, sel);
    FlushLines(true);
    FlushLines(false);

    // HUD
    if (opt.hud) {
        float y = 6;
        for (auto& l : hud) {
            Text2D(8, y, l, 0xffffffff);
            y += fontHeight_ + 1;
        }
    }
    if (!text_.empty() && font_) {
        dev_->SetRenderState(D3DRS_ZENABLE, FALSE);
        dev_->SetRenderState(D3DRS_LIGHTING, FALSE);
        dev_->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
        dev_->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
        dev_->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
        dev_->SetTexture(0, font_);
        dev_->SetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_POINT);
        dev_->SetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_POINT);
        dev_->SetSamplerState(0, D3DSAMP_MIPFILTER, D3DTEXF_NONE);
        dev_->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
        dev_->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
        dev_->SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
        dev_->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_MODULATE);
        dev_->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
        dev_->SetTextureStageState(0, D3DTSS_ALPHAARG2, D3DTA_DIFFUSE);
        dev_->SetFVF(kTextFvf);
        const size_t chunk = 60000;
        for (size_t i = 0; i < text_.size(); i += chunk) {
            size_t n = std::min(chunk, text_.size() - i) / 3;
            dev_->DrawPrimitiveUP(D3DPT_TRIANGLELIST, UINT(n), &text_[i], sizeof(TextVertex));
        }
        dev_->SetRenderState(D3DRS_ZENABLE, TRUE);
        dev_->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
    }
    dev_->EndScene();
    if (dev_->Present(nullptr, nullptr, nullptr, nullptr) == D3DERR_DEVICELOST) lost_ = true;
}

// ---- picking ----------------------------------------------------------------------------------------
void Renderer::ScreenRay(const Camera& cam, int x, int y, Vec3& origin, Vec3& dir) const {
    float aspect = float(width_) / float(std::max(1, height_));
    float ty = std::tan(cam.fovY * 0.5f), tx = ty * aspect;
    float nx = (2.f * (float(x) + 0.5f) / float(width_) - 1.f) * tx;
    float ny = (1.f - 2.f * (float(y) + 0.5f) / float(height_)) * ty;
    Vec3 f = cam.Forward(), r = cam.Right(), u = Cross(r, f);
    origin = cam.pos;
    dir = Normalize(f + r * nx + u * ny);
}

bool Renderer::TerrainHit(const Vec3& o, const Vec3& d, Vec3& hit) const {
    if (!scene_ || !scene_->terrain.present) return false;
    const Terrain& t = scene_->terrain;
    float step = 1.0f, prevDiff = 0;
    bool havePrev = false;
    for (float s = 0; s < 4000.f; s += step) {
        Vec3 p = o + d * s;
        float h;
        if (!t.HeightAt(p.x, p.z, h)) {
            havePrev = false;
            if (s > 50 && (p.y < t.min.y - 10 || std::fabs(p.x) > 1e4f)) break;
            step = std::min(8.f, step * 1.2f);
            continue;
        }
        float diff = p.y - h;
        if (diff <= 0) {
            if (havePrev) {
                float a = prevDiff / (prevDiff - diff);
                hit = o + d * (s - step + step * a);
            } else hit = p;
            return true;
        }
        prevDiff = diff;
        havePrev = true;
        step = std::max(0.5f, std::min(8.f, diff * 0.5f));
    }
    return false;
}

PickResult Renderer::Pick(const Camera& cam, const ViewOptions& opt, int x, int y) const {
    PickResult best;
    if (!scene_) return best;
    const Scene& s = *scene_;
    Vec3 o, d;
    ScreenRay(cam, x, y, o, d);
    float terrainDist = 1e30f;
    Vec3 hit;
    if (opt.terrain && TerrainHit(o, d, hit)) terrainDist = Length(hit - o);
    auto test = [&](ObjKind k, int i, bool enabled) {
        if (!enabled) return;
        Mat4 xf;
        Vec3 mn, mx;
        ObjectBounds(s, k, i, xf, mn, mx);
        Mat4 inv = xf.Inverse();
        Vec3 lo = inv.Point(o), ld = inv.Dir(d);
        float len = Length(ld);
        if (len < 1e-9f) return;
        float t = RayBox(lo, ld * (1.f / len), mn, mx);
        if (t < 0) return;
        t /= len;
        if (t > opt.drawDistance || t > terrainDist + 2.f) return;
        // prefer small objects when boxes nest (a prop inside a big region)
        float size = Length(mx - mn);
        float score = t + std::min(size, 200.f) * 0.05f;
        if (best.distance < 0 || score < best.distance) {
            best.distance = score;
            best.sel.kind = k;
            best.sel.index = i;
        }
    };
    for (size_t i = 0; i < s.instances.size(); ++i) test(ObjKind::Instance, int(i), s.instances[i].model >= 0 ? opt.objects : opt.dummies);
    for (size_t i = 0; i < s.hints.size(); ++i) test(ObjKind::Hint, int(i), opt.hints);
    for (size_t i = 0; i < s.hubs.size(); ++i) test(ObjKind::Hub, int(i), opt.planning);
    for (size_t i = 0; i < s.barriers.size(); ++i) test(ObjKind::Barrier, int(i), opt.barriers);
    if (!best.sel.Valid())
        for (size_t i = 0; i < s.regions.size(); ++i) test(ObjKind::Region, int(i), opt.regions);
    return best;
}
