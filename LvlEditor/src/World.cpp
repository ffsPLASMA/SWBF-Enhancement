// World.cpp - turns the chunks of a map .lvl into terrain, objects and markers (see World.h).
#include "World.h"

#include "../../LvlViewer/src/Hash.h"

#include <cctype>
#include <cstdio>
#include <filesystem>
#include <algorithm>
#include <array>
#include <functional>
#include <set>

namespace world {

using lvl::FourCC;
using lvl::Reader;

std::string Lower(std::string s) {
    for (char& c : s) c = char(std::tolower(uint8_t(c)));
    return s;
}

std::string TexKey(const std::string& name) {
    std::string s = Lower(name);
    size_t dot = s.rfind('.');
    if (dot != std::string::npos && dot + 5 >= s.size()) s.resize(dot);
    return s;
}

namespace {

std::string Str(const File& f, const Chunk* c) { return c ? f.StringOf(c) : std::string(); }

std::vector<std::string> SplitZero(const File& f, const Chunk* c) {
    std::vector<std::string> out;
    if (!c) return out;
    const char* p = reinterpret_cast<const char*>(f.BodyPtr(c));
    size_t n = c->dataSize, start = 0;
    for (size_t i = 0; i < n; ++i)
        if (p[i] == 0) { out.emplace_back(p + start, i - start); start = i + 1; }
    if (start < n) out.emplace_back(p + start, n - start);
    return out;
}

Mat4 ReadXfrm(const File& f, const Chunk* x) {
    float m[12] = {1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0};
    if (x && x->dataSize >= 48) {
        Reader r = f.Body(x);
        for (float& v : m) v = r.F32();
    }
    return Mat4::FromXfrm(m);
}

Vec3 ReadVec3(const File& f, const Chunk* c) {
    Vec3 v;
    if (c && c->dataSize >= 12) {
        Reader r = f.Body(c);
        v.x = r.F32(); v.y = r.F32(); v.z = r.F32();
    }
    return v;
}

std::vector<KeyValue> ReadProps(const File& f, const Chunk* c) {
    std::vector<KeyValue> v;
    for (auto& p : c->children) {
        if (p->id != FourCC("PROP") || p->dataSize < 4) continue;
        Reader r = f.Body(p.get());
        uint32_t h = r.U32();
        v.push_back({lvl::HashName(h), r.CStr()});
    }
    return v;
}

// Strip (with degenerate joins) -> triangle list.
void StripToList(const std::vector<uint16_t>& idx, uint32_t vcount, uint32_t base, std::vector<uint32_t>& out) {
    for (size_t i = 2; i < idx.size(); ++i) {
        uint32_t a = idx[i - 2], b = idx[i - 1], c = idx[i];
        if (i & 1) std::swap(a, b);
        if (a == b || b == c || a == c || a >= vcount || b >= vcount || c >= vcount) continue;
        out.push_back(base + a);
        out.push_back(base + b);
        out.push_back(base + c);
    }
}

std::vector<uint16_t> ReadIbuf(const File& f, const Chunk* c) {
    std::vector<uint16_t> v;
    if (!c || c->dataSize < 4) return v;
    Reader r = f.Body(c);
    uint32_t n = r.U32();
    v.reserve(n);
    for (uint32_t i = 0; i < n && r.Left() >= 2; ++i) v.push_back(r.U16());
    return v;
}

// ---- config chunks (sky_ etc.): DATA hash count values[] tail, SCOP = block of the DATA before it
struct Cfg {
    uint32_t hash = 0;
    std::vector<float> num;
    std::vector<std::string> str;     // "" where the value is a number
    std::vector<Cfg> scope;
    std::string S(size_t i) const { return i < str.size() ? str[i] : std::string(); }
    float F(size_t i, float d = 0) const { return i < num.size() ? num[i] : d; }
};

void ParseCfg(const File& f, const Chunk* c, std::vector<Cfg>& out) {
    for (auto& chp : c->children) {
        const Chunk* ch = chp.get();
        if (ch->id == FourCC("DATA") && ch->dataSize >= 5) {
            Reader r = f.Body(ch);
            Cfg e;
            e.hash = r.U32();
            uint32_t n = r.U8();
            const uint8_t* vals = r.Ptr();
            size_t tail = r.Left();
            for (uint32_t i = 0; i < n && (i + 1) * 4 <= tail; ++i) {
                uint32_t u;
                std::memcpy(&u, vals + i * 4, 4);
                float fv;
                std::memcpy(&fv, &u, 4);
                std::string s;
                if (u >= n * 4 && u + 4 <= tail && (u & 3) == 0) {
                    uint32_t len;
                    std::memcpy(&len, vals + u, 4);
                    if (len > 0 && u + 4 + len <= tail && vals[u + 4 + len - 1] == 0) {
                        s.assign(reinterpret_cast<const char*>(vals + u + 4), len - 1);
                        fv = 0;
                    }
                }
                e.num.push_back(fv);
                e.str.push_back(s);
            }
            out.push_back(std::move(e));
        } else if (ch->id == FourCC("SCOP") && !out.empty()) {
            ParseCfg(f, ch, out.back().scope);
        }
    }
}

uint32_t Color(float r, float g, float b, float a = 255.f) {
    auto c = [](float v) { return uint32_t(std::max(0.f, std::min(255.f, v))); };
    return (c(a) << 24) | (c(r) << 16) | (c(g) << 8) | c(b);
}

} // namespace

// ---- Resources -------------------------------------------------------------------------------
std::string OdfClass::Get(const std::string& key) const {
    std::string k = Lower(key);
    for (auto& p : props)
        if (Lower(p.key) == k) return p.value;
    return {};
}

bool Resources::Has(const std::wstring& path) const {
    for (auto& f : files_)
        if (f->FilePath() == path) return true;
    return false;
}

void Resources::Clear() {
    files_.clear();
    models_.clear();
    textures_.clear();
    gmodLod0_.clear();
    classes_.clear();
}

bool Resources::Add(const std::wstring& path, std::string& err) {
    if (Has(path)) return true;
    auto f = std::make_unique<File>();
    if (!f->Load(path, err)) return false;
    lvl::Dict().Harvest(*f);
    Index(f.get());
    files_.push_back(std::move(f));
    return true;
}

void Resources::Index(const File* f) {
    f->ForEach([&](const Chunk* c) {
        if (c->id == FourCC("tex_")) {
            textures_.emplace(TexKey(f->NameOf(c)), ChunkRef{f, c});
        } else if (c->id == FourCC("modl")) {
            models_.emplace(Lower(Str(*f, c->Child(FourCC("NAME")))), ChunkRef{f, c});
        } else if (c->id == FourCC("gmod")) {
            if (const Chunk* l = c->Child(FourCC("LOD0"))) {
                Reader r = f->Body(l);
                gmodLod0_.emplace(Lower(Str(*f, c->Child(FourCC("NAME")))), Lower(r.CStr()));
            }
        } else if (c->id == FourCC("entc") || c->id == FourCC("ordc") || c->id == FourCC("wpnc") || c->id == FourCC("expc")) {
            OdfClass k;
            k.name = Str(*f, c->Child(FourCC("TYPE")));
            k.base = Str(*f, c->Child(FourCC("BASE")));
            k.kind = c->IdString();
            k.file = f;
            k.props = ReadProps(*f, c);
            classes_.emplace(Lower(k.name), std::move(k));
        }
    });
}

ChunkRef Resources::Model(const std::string& name) const {
    std::string k = Lower(name);
    auto it = models_.find(k);
    if (it != models_.end()) return it->second;
    auto g = gmodLod0_.find(k);
    if (g != gmodLod0_.end()) {
        it = models_.find(g->second);
        if (it != models_.end()) return it->second;
    }
    // GeometryName sometimes carries a .msh extension
    size_t dot = k.rfind('.');
    if (dot != std::string::npos) return Model(k.substr(0, dot));
    return {};
}

ChunkRef Resources::Texture(const std::string& name) const {
    auto it = textures_.find(TexKey(name));
    return it != textures_.end() ? it->second : ChunkRef{};
}

const OdfClass* Resources::Class(const std::string& name) const {
    auto it = classes_.find(Lower(name));
    return it != classes_.end() ? &it->second : nullptr;
}

std::string Resources::ClassProp(const std::string& cls, const std::string& key, int maxDepth) const {
    std::string cur = cls;
    for (int i = 0; i < maxDepth; ++i) {
        const OdfClass* k = Class(cur);
        if (!k) break;
        std::string v = k->Get(key);
        if (!v.empty()) return v;
        if (Lower(k->base) == Lower(cur)) break;
        cur = k->base;
    }
    return {};
}

std::string Resources::RootLabel(const std::string& cls) const {
    std::string cur = cls;
    for (int i = 0; i < 12; ++i) {
        const OdfClass* k = Class(cur);
        if (!k) return i ? Lower(cur) : std::string();
        if (Lower(k->base) == Lower(cur)) return Lower(cur);
        cur = k->base;
    }
    return Lower(cur);
}

// ---- terrain ---------------------------------------------------------------------------------
bool Terrain::HeightAt(float x, float z, float& y) const {
    if (!present || patchesPerSide <= 0) return false;
    float patchSize = patchCells * gridUnit, half = gridSize * gridUnit * 0.5f;
    int px = int(std::floor((x + half) / patchSize)), pz = int(std::floor((z + half - gridUnit) / patchSize));
    if (px < 0 || pz < 0 || px >= patchesPerSide || pz >= patchesPerSide) return false;
    int pi = grid[size_t(pz) * patchesPerSide + px];
    if (pi < 0) return false;
    const TerrainPatch& p = patches[size_t(pi)];
    for (size_t t = 0; t + 2 < p.tris.size(); t += 3) {
        const Vec3& a = p.verts[p.tris[t]].pos;
        const Vec3& b = p.verts[p.tris[t + 1]].pos;
        const Vec3& c = p.verts[p.tris[t + 2]].pos;
        float d = (b.z - c.z) * (a.x - c.x) + (c.x - b.x) * (a.z - c.z);
        if (std::fabs(d) < 1e-6f) continue;
        float l1 = ((b.z - c.z) * (x - c.x) + (c.x - b.x) * (z - c.z)) / d;
        float l2 = ((c.z - a.z) * (x - c.x) + (a.x - c.x) * (z - c.z)) / d;
        float l3 = 1 - l1 - l2;
        if (l1 < -1e-4f || l2 < -1e-4f || l3 < -1e-4f) continue;
        y = l1 * a.y + l2 * b.y + l3 * c.y;
        return true;
    }
    return false;
}

static void LoadTerrain(const File& f, const Chunk* tern, Terrain& t, std::vector<std::string>& log) {
    t = Terrain{};
    t.present = true;
    t.name = Str(f, tern->Child(FourCC("NAME")));
    int texCount = 16;
    if (const Chunk* info = tern->Child(FourCC("INFO")); info && info->dataSize >= 24) {
        Reader r = f.Body(info);
        t.gridUnit = r.F32();
        t.heightScale = r.F32();
        t.heightFloor = r.F32();
        t.heightCeiling = r.F32();
        t.gridSize = r.U16();
        t.patchCells = r.U16();
        r.U16();
        texCount = r.U16();
    }
    if (t.gridUnit <= 0) t.gridUnit = 8;
    if (t.patchCells <= 0 || t.patchCells > 64) t.patchCells = 8;
    auto names = SplitZero(f, tern->Child(FourCC("LTEX")));
    texCount = std::max(1, std::min(16, texCount));
    t.layers.resize(size_t(texCount));
    for (int i = 0; i < texCount; ++i) {
        if (size_t(i) < names.size()) t.layers[size_t(i)].texture = names[size_t(i)];
    }
    if (const Chunk* s = tern->Child(FourCC("SCAL"))) {
        Reader r = f.Body(s);
        for (int i = 0; i < texCount && r.Left() >= 4; ++i) {
            float v = r.F32();
            if (v > 0.001f) t.layers[size_t(i)].scale = v;
        }
    }
    if (const Chunk* a = tern->Child(FourCC("AXIS"))) {
        const uint8_t* p = f.BodyPtr(a);
        for (int i = 0; i < texCount && size_t(i) < a->dataSize; ++i) t.layers[size_t(i)].axis = p[i] <= 5 ? p[i] : 0;
    }
    if (const Chunk* ro = tern->Child(FourCC("ROTN"))) {
        Reader r = f.Body(ro);
        for (int i = 0; i < texCount && r.Left() >= 4; ++i) t.layers[size_t(i)].rotation = r.F32();
    }
    for (auto& s : SplitZero(f, tern->Child(FourCC("DTEX"))))
        if (!s.empty()) t.detailTextures.push_back(s);

    const Chunk* pchs = tern->Child(FourCC("PCHS"));
    if (!pchs) { log.push_back("terrain has no patches (PCHS)"); return; }
    std::vector<uint16_t> common;
    if (const Chunk* cm = pchs->Child(FourCC("COMN"))) common = ReadIbuf(f, cm->Child(FourCC("IBUF")));

    t.patchesPerSide = t.gridSize / t.patchCells;
    if (t.patchesPerSide <= 0) t.patchesPerSide = 32;
    t.grid.assign(size_t(t.patchesPerSide) * t.patchesPerSide, -1);
    const float patchSize = t.patchCells * t.gridUnit, half = t.gridSize * t.gridUnit * 0.5f;
    t.min = Vec3(1e30f, 1e30f, 1e30f);
    t.max = Vec3(-1e30f, -1e30f, -1e30f);

    int index = -1;
    for (auto& pp : pchs->children) {
        const Chunk* pc = pp.get();
        if (pc->id != FourCC("PTCH")) continue;
        ++index;
        TerrainPatch p;
        p.px = index % t.patchesPerSide;
        p.pz = index / t.patchesPerSide;
        if (p.pz >= t.patchesPerSide) break;
        // The grid starts one cell further along +z than -size/2: checked against object, path and
        // hint heights on several maps (shift +1 cell in z matches best, any other shift is worse).
        Vec3 origin(p.px * patchSize - half, 0, p.pz * patchSize - half + t.gridUnit);
        // INFO: layer count, layer ids, then i16 height base, i16 ?, u8 height shift (for the compressed VBUF)
        int heightBase = 0, heightShift = 0;
        if (const Chunk* info = pc->Child(FourCC("INFO")); info && info->dataSize >= 1) {
            const uint8_t* b = f.BodyPtr(info);
            size_t n = std::min<size_t>(b[0], info->dataSize - 1);
            for (size_t i = 0; i < n; ++i) p.layers.push_back(b[1 + i] < t.layers.size() ? b[1 + i] : 0);
            if (info->dataSize >= 1 + n + 5) {
                int16_t hb;
                std::memcpy(&hb, b + 1 + n, 2);
                heightBase = hb;
                heightShift = b[1 + n + 4] & 15;
            }
        }
        if (p.layers.empty()) p.layers.push_back(0);
        const Chunk* packed = nullptr;   // Xbox: the only vertex buffer is the compressed one
        // children: VBUF(compressed) VBUF(0x122 base) [IBUF base] { VBUF(0x82 layer) IBUF }*
        enum { None, Base, Extra } last = None;
        bool baseHasIbuf = false;
        for (auto& cp : pc->children) {
            const Chunk* c = cp.get();
            if (c->id == FourCC("VBUF") && c->dataSize >= 12) {
                Reader r = f.Body(c);
                uint32_t n = r.U32(), stride = r.U32(), flags = r.U32();
                if (12 + size_t(n) * stride > c->dataSize) continue;
                const uint8_t* d = r.Ptr();
                if ((flags & 0x1000) && (flags & 0x800) && stride == 16) packed = c;
                if (flags == 0x122 && stride == 28) {
                    p.verts.resize(n);
                    for (uint32_t i = 0; i < n; ++i) {
                        const float* v = reinterpret_cast<const float*>(d + size_t(i) * stride);
                        TerrainVertex& tv = p.verts[i];
                        tv.pos = Vec3(v[0], v[1], v[2]) + origin;
                        tv.normal = Vec3(v[3], v[4], v[5]);
                        std::memcpy(&tv.color, d + size_t(i) * stride + 24, 4);
                    }
                    last = Base;
                } else if ((flags & 0x1000) == 0 && (flags & 0x2) && (flags & 0x80) && stride == 16) {
                    TerrainLayerPass lp;
                    size_t li = 2 + p.extra.size();
                    lp.layer = li < p.layers.size() ? p.layers[li] : p.layers.back();
                    lp.verts.resize(n);
                    for (uint32_t i = 0; i < n; ++i) {
                        const float* v = reinterpret_cast<const float*>(d + size_t(i) * stride);
                        lp.verts[i].pos = Vec3(v[0], v[1], v[2]) + origin;
                        std::memcpy(&lp.verts[i].color, d + size_t(i) * stride + 12, 4);
                    }
                    p.extra.push_back(std::move(lp));
                    last = Extra;
                }
            } else if (c->id == FourCC("IBUF")) {
                auto idx = ReadIbuf(f, c);
                if (last == Base) {
                    StripToList(idx, uint32_t(p.verts.size()), 0, p.tris);
                    baseHasIbuf = true;
                } else if (last == Extra && !p.extra.empty()) {
                    StripToList(idx, uint32_t(p.extra.back().verts.size()), 0, p.extra.back().tris);
                }
                last = None;
            }
        }
        if (p.verts.empty() && packed) {
            // Xbox patch vertex (16 bytes): x, y, z as i16, normal NORMPACKED3, colour (rgb = light,
            // a = weight of layer 0), weights of layers 1 and 2 (layer 3 gets the rest of 255).
            // x/z span the patch; y = (heightBase + ((y + 32768) >> heightShift)) * heightScale.
            Reader r = f.Body(packed);
            uint32_t n = r.U32(), stride = r.U32();
            r.U32();
            const uint8_t* d = r.Ptr();
            std::vector<std::array<int, 4>> w(n);
            p.verts.resize(n);
            for (uint32_t i = 0; i < n; ++i) {
                const uint8_t* v = d + size_t(i) * stride;
                int16_t q[3];
                std::memcpy(q, v, 6);
                uint32_t nq, col;
                std::memcpy(&nq, v + 6, 4);
                std::memcpy(&col, v + 10, 4);
                auto sx = [](uint32_t x, int bits) { int k = int(x); return k >= (1 << (bits - 1)) ? k - (1 << bits) : k; };
                TerrainVertex& tv = p.verts[i];
                tv.pos = Vec3((float(q[0]) + 32768.f) / 65535.f * patchSize,
                              float(heightBase + ((int(q[1]) + 32768) >> heightShift)) * t.heightScale,
                              (float(q[2]) + 32768.f) / 65535.f * patchSize) + origin;
                tv.normal = Normalize(Vec3(sx(nq & 0x7ff, 11) / 1023.f, sx((nq >> 11) & 0x7ff, 11) / 1023.f, sx(nq >> 22, 10) / 511.f));
                int w0 = int(col >> 24), w1 = v[14], w2 = v[15];
                w[i] = {w0, w1, w2, std::max(0, 255 - w0 - w1 - w2)};
                tv.color = col & 0xffffff;
            }
            StripToList(common, n, 0, p.tris);
            baseHasIbuf = true;
            // layers are blended one over the other: layer k is drawn with alpha w_k / (w_0 + ... + w_k)
            auto over = [&](uint32_t i, size_t k) {
                int sum = 0;
                for (size_t j = 0; j <= k; ++j) sum += w[i][j];
                return sum > 0 ? uint32_t(std::min(255, (w[i][k] * 255 + sum / 2) / sum)) : 0u;
            };
            if (p.layers.size() >= 2)
                for (uint32_t i = 0; i < n; ++i) p.verts[i].color |= over(i, 1) << 24;
            for (size_t k = 2; k < p.layers.size() && k < 4; ++k) {
                TerrainLayerPass lp;
                lp.layer = p.layers[k];
                lp.verts = p.verts;
                bool any = false;
                for (uint32_t i = 0; i < n; ++i) {
                    uint32_t a = over(i, k);
                    any |= a != 0;
                    lp.verts[i].color = (p.verts[i].color & 0xffffff) | (a << 24);
                }
                lp.tris = p.tris;
                if (any) p.extra.push_back(std::move(lp));
            }
        }
        if (p.verts.empty()) continue;
        if (!baseHasIbuf) StripToList(common, uint32_t(p.verts.size()), 0, p.tris);
        // extra layer vertices: take the light colour of the nearest base vertex (they only carry weights)
        for (auto& lp : p.extra)
            for (auto& v : lp.verts) {
                float best = 1e30f;
                uint32_t rgb = 0x808080;
                for (auto& b : p.verts) {
                    float dx = b.pos.x - v.pos.x, dz = b.pos.z - v.pos.z, dd = dx * dx + dz * dz;
                    if (dd < best) { best = dd; rgb = b.color & 0xffffff; }
                }
                v.color = (v.color & 0xff000000u) | rgb;
                v.normal = Vec3(0, 1, 0);
            }
        p.min = Vec3(1e30f, 1e30f, 1e30f);
        p.max = Vec3(-1e30f, -1e30f, -1e30f);
        for (auto& v : p.verts) { p.min = Min(p.min, v.pos); p.max = Max(p.max, v.pos); }
        t.min = Min(t.min, p.min);
        t.max = Max(t.max, p.max);
        t.grid[size_t(p.pz) * t.patchesPerSide + p.px] = int(t.patches.size());
        t.patches.push_back(std::move(p));
    }

    // water
    if (const Chunk* w = tern->Child(FourCC("WATR"))) {
        if (const Chunk* layr = w->Child(FourCC("LAYR")); layr && layr->dataSize > 8) {
            Reader r = f.Body(layr);
            t.waterTexture = r.CStr();
            r.Skip(4);
            if (r.Left() >= 4) t.waterHeight = r.F32();   // name, u32, height, ...
            if (layr->dataSize >= 5) {
                uint32_t c;
                std::memcpy(&c, f.BodyPtr(layr) + layr->dataSize - 5, 4);
                if (c && c != 0xffffffffu) t.waterColor = c;
            }
        }
        // WMAP: 4 bits per cell (high nibble = even cell), bit 0 = water, bit 3 = cell has its own
        // clipped geometry in CPAT/LPTC. Plain water cells are flat quads at the water height.
        int dim = 0;
        float cell = 32.f, halfX = t.gridSize * t.gridUnit * 0.5f, halfZ = halfX;
        if (const Chunk* wi = w->Child(FourCC("INFO")); wi && wi->dataSize >= 20) {
            Reader r = f.Body(wi);
            dim = int(r.U32());
            r.U32();
            cell = r.F32();
            halfX = r.F32();
            halfZ = r.F32();
        }
        if (const Chunk* wm = w->Child(FourCC("WMAP")); wm && dim > 0 && dim <= 1024 && cell > 0 && size_t(dim) * dim / 2 <= wm->dataSize) {
            const uint8_t* m = f.BodyPtr(wm);
            WaterPatch flat;
            for (int z = 0; z < dim; ++z)
                for (int x = 0; x < dim; ++x) {
                    uint8_t b = m[size_t(z) * (dim / 2) + x / 2];
                    uint8_t v = (x & 1) ? (b & 15) : (b >> 4);
                    if (!(v & 1) || (v & 8)) continue;
                    float x0 = x * cell - halfX, z0 = z * cell - halfZ;
                    uint32_t base = uint32_t(flat.pos.size());
                    for (int k = 0; k < 4; ++k) {
                        float px = x0 + ((k & 1) ? cell : 0), pz = z0 + ((k & 2) ? cell : 0);
                        flat.pos.emplace_back(px, t.waterHeight, pz);
                        flat.uv.push_back(px / cell);
                        flat.uv.push_back(pz / cell);
                    }
                    for (uint32_t k : {0u, 2u, 1u, 1u, 2u, 3u}) flat.tris.push_back(base + k);
                }
            if (!flat.tris.empty()) t.water.push_back(std::move(flat));
        }
        bool haveHeight = false;
        for (auto& cpat : w->children) {
            if (cpat->id != FourCC("CPAT")) continue;
            for (auto& lp : cpat->children) {
                if (lp->id != FourCC("LPTC")) continue;
                WaterPatch wp;
                std::vector<uint16_t> idx;
                for (auto& c : lp->children) {
                    if (c->id == FourCC("IBUF")) idx = ReadIbuf(f, c.get());
                    if (c->id != FourCC("VBUF") || c->dataSize < 12) continue;
                    Reader r = f.Body(c.get());
                    uint32_t n = r.U32(), stride = r.U32(), flags = r.U32();
                    if ((flags & 0x1000) || !(flags & 0x2) || 12 + size_t(n) * stride > c->dataSize) continue;
                    size_t uvOff = 12;
                    if (flags & 0x20) uvOff += 12;
                    if (flags & 0x80) uvOff += 4;
                    bool hasUv = (flags & 0x200) && uvOff + 8 <= stride;
                    for (uint32_t i = 0; i < n; ++i) {
                        const uint8_t* v = r.Ptr() + size_t(i) * stride;
                        float p[3], uv[2] = {0, 0};
                        std::memcpy(p, v, 12);
                        if (hasUv) std::memcpy(uv, v + uvOff, 8);
                        wp.pos.emplace_back(p[0], p[1], p[2]);
                        wp.uv.push_back(uv[0]);
                        wp.uv.push_back(uv[1]);
                    }
                }
                StripToList(idx, uint32_t(wp.pos.size()), 0, wp.tris);
                if (wp.tris.empty()) continue;
                if (!haveHeight && t.waterHeight == 0) { t.waterHeight = wp.pos[0].y; haveHeight = true; }
                t.water.push_back(std::move(wp));
            }
        }
    }
}

// ---- models -------------------------------------------------------------------------------------
static void LoadHardpoints(const File& f, const Chunk* modl, const std::string& name, Model& m) {
    if (!modl->parent) return;
    const Chunk* skel = nullptr;
    for (auto& ch : modl->parent->children)
        if (ch->id == FourCC("skel"))
            if (const Chunk* info = ch->Child(FourCC("INFO")); info && Lower(f.StringOf(info)) == Lower(name)) { skel = ch.get(); break; }
    if (!skel) return;
    auto names = SplitZero(f, skel->Child(FourCC("NAME")));
    auto parents = SplitZero(f, skel->Child(FourCC("PRNT")));
    const Chunk* x = skel->Child(FourCC("XFRM"));
    std::map<std::string, size_t> byName;
    for (size_t i = 0; i < names.size(); ++i) byName[names[i]] = i;
    std::vector<Mat4> local(names.size()), worldXf(names.size());
    std::vector<int> state(names.size(), 0);
    for (size_t i = 0; i < names.size(); ++i) {
        float v[12] = {1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0};
        if (x && (i + 1) * 48 <= x->dataSize) std::memcpy(v, f.BodyPtr(x) + i * 48, 48);
        local[i] = Mat4::FromXfrm(v);
    }
    std::function<const Mat4&(size_t)> resolve = [&](size_t i) -> const Mat4& {
        if (state[i] == 2) return worldXf[i];
        if (state[i] == 1) { worldXf[i] = local[i]; state[i] = 2; return worldXf[i]; }   // cycle
        state[i] = 1;
        auto it = i < parents.size() ? byName.find(parents[i]) : byName.end();
        if (it == byName.end() || it->second == i) worldXf[i] = local[i];
        else worldXf[i] = local[i] * resolve(it->second);
        state[i] = 2;
        return worldXf[i];
    };
    for (size_t i = 0; i < names.size(); ++i) {
        std::string ln = Lower(names[i]);
        if (ln.rfind("hp_", 0) == 0) m.hardpoints.push_back({names[i], resolve(i)});
    }
}

int Scene::ModelFor(const Resources& res, const std::string& name) {
    if (name.empty()) return -1;
    std::string key = Lower(name);
    auto it = modelIndex.find(key);
    if (it != modelIndex.end()) return it->second;
    int result = -1;
    ChunkRef ref = res.Model(name);
    if (ref) {
        lvl::Mesh mesh;
        std::string err;
        if (lvl::ExtractMesh(*ref.file, ref.chunk, mesh, err)) {
            Model m;
            m.name = name;
            size_t nv = mesh.positions.size() / 3;
            m.pos.resize(nv);
            for (size_t i = 0; i < nv; ++i) m.pos[i] = Vec3(mesh.positions[i * 3], mesh.positions[i * 3 + 1], mesh.positions[i * 3 + 2]);
            if (mesh.normals.size() == nv * 3) {
                m.normal.resize(nv);
                for (size_t i = 0; i < nv; ++i) m.normal[i] = Normalize(Vec3(mesh.normals[i * 3], mesh.normals[i * 3 + 1], mesh.normals[i * 3 + 2]));
            }
            if (mesh.uvs.size() == nv * 2) m.uv = mesh.uvs;
            m.indices = std::move(mesh.indices);
            for (auto& p : mesh.parts) {
                ModelPart mp;
                mp.texture = p.texture;
                mp.flags = p.flags;
                mp.renderType = p.renderType;
                mp.firstIndex = p.firstIndex;
                mp.indexCount = p.indexCount;
                if (mp.indexCount) m.parts.push_back(mp);
            }
            m.min = Vec3(mesh.min[0], mesh.min[1], mesh.min[2]);
            m.max = Vec3(mesh.max[0], mesh.max[1], mesh.max[2]);
            std::string modelName = ref.file->StringOf(ref.chunk->Child(FourCC("NAME")));
            LoadHardpoints(*ref.file, ref.chunk, modelName, m);
            result = int(models.size());
            models.push_back(std::move(m));
        } else {
            log.push_back("model " + name + ": " + err);
        }
    }
    modelIndex[key] = result;
    return result;
}

// ---- map loading ----------------------------------------------------------------------------------
static void LoadSky(const File& f, const Chunk* sky, Sky& s) {
    s.name = f.NameOf(sky);
    std::vector<Cfg> cfg;
    ParseCfg(f, sky, cfg);
    const uint32_t hSkyInfo = lvl::Fnv("SkyInfo"), hSunInfo = lvl::Fnv("SunInfo"), hDomeInfo = lvl::Fnv("DomeInfo");
    const uint32_t hFogColor = lvl::Fnv("FogColor"), hFogRange = lvl::Fnv("FogRange"), hAmbient = lvl::Fnv("AmbientColor");
    const uint32_t hNear = lvl::Fnv("NearSceneRange"), hFar = lvl::Fnv("FarSceneRange"), hAngle = lvl::Fnv("Angle");
    const uint32_t hColor = lvl::Fnv("Color"), hTexture = lvl::Fnv("Texture"), hDomeModel = lvl::Fnv("DomeModel");
    const uint32_t hGeometry = lvl::Fnv("Geometry");
    std::function<void(const std::vector<Cfg>&, const std::string&)> flatten = [&](const std::vector<Cfg>& v, const std::string& prefix) {
        for (auto& e : v) {
            std::string val;
            for (size_t i = 0; i < e.num.size(); ++i) {
                if (i) val += ", ";
                if (!e.str[i].empty()) val += "\"" + e.str[i] + "\"";
                else {
                    char b[32];
                    std::snprintf(b, sizeof b, "%g", e.num[i]);
                    val += b;
                }
            }
            s.config.push_back({prefix + lvl::HashName(e.hash), val});
            if (!e.scope.empty()) flatten(e.scope, prefix + lvl::HashName(e.hash) + ".");
        }
    };
    flatten(cfg, "");
    for (auto& top : cfg) {
        if (top.hash == hSkyInfo) {
            for (auto& e : top.scope) {
                if (e.hash == hFogColor && e.num.size() >= 3) s.fogColor = Color(e.num[0], e.num[1], e.num[2]);
                if (e.hash == hFogRange && e.num.size() >= 2) { s.fogNear = e.num[0]; s.fogFar = e.num[1]; }
                if (e.hash == hAmbient && e.num.size() >= 3) s.ambient = Color(e.num[0], e.num[1], e.num[2]);
                if (e.hash == hNear && e.num.size() >= 1) s.nearScene = e.num[0];
                if (e.hash == hFar && e.num.size() >= 1) s.farScene = e.num.size() >= 2 ? e.num[1] : e.num[0];
            }
        } else if (top.hash == hSunInfo) {
            for (auto& e : top.scope) {
                if (e.hash == hColor && e.num.size() >= 3) s.sunColor = Color(e.num[0], e.num[1], e.num[2]);
                if (e.hash == hAngle && e.num.size() >= 2) {
                    // Angle(pitch, yaw) in degrees; light travels away from the sun
                    float pitch = e.num[0] * 3.14159265f / 180.f, yaw = e.num[1] * 3.14159265f / 180.f;
                    Vec3 toSun(std::cos(pitch) * std::sin(yaw), std::sin(pitch), std::cos(pitch) * std::cos(yaw));
                    if (toSun.y < 0.05f) toSun.y = std::fabs(toSun.y) + 0.2f;
                    s.sunDir = -Normalize(toSun);
                }
            }
        } else if (top.hash == hDomeInfo) {
            for (auto& e : top.scope) {
                if (e.hash == hTexture) s.domeTexture = e.S(0);
                if (e.hash == hDomeModel)
                    for (auto& g : e.scope)
                        if (g.hash == hGeometry && !g.S(0).empty()) s.domeModels.push_back(g.S(0));
            }
        }
    }
}

bool Scene::ModelSurfaceAt(float x, float z, float maxY, float& y) const {
    bool found = false;
    y = -1e30f;
    for (auto& in : instances) {
        if (in.model < 0) continue;
        const Model& m = models[size_t(in.model)];
        Vec3 c = in.xf.Point((m.min + m.max) * 0.5f);
        float r = Length(m.max - m.min) * 0.5f;
        if (std::fabs(c.x - x) > r || std::fabs(c.z - z) > r || c.y - r > maxY) continue;
        // downward ray in model space
        Mat4 inv = in.xf.Inverse();
        Vec3 o = inv.Point(Vec3(x, maxY, z)), d = inv.Dir(Vec3(0, -1, 0));
        for (auto& part : m.parts) {
            if (part.flags & kMatTransparent) continue;   // glass, holograms, invisible collision boxes
            for (uint32_t i = part.firstIndex; i + 2 < part.firstIndex + part.indexCount; i += 3) {
                const Vec3& a = m.pos[m.indices[i]];
                const Vec3& b = m.pos[m.indices[i + 1]];
                const Vec3& cc = m.pos[m.indices[i + 2]];
                Vec3 e1 = b - a, e2 = cc - a, pv = Cross(d, e2);
                float det = Dot(e1, pv);
                if (std::fabs(det) < 1e-9f) continue;
                float idet = 1.f / det;
                Vec3 tv = o - a;
                float u = Dot(tv, pv) * idet;
                if (u < 0 || u > 1) continue;
                Vec3 qv = Cross(tv, e1);
                float v = Dot(d, qv) * idet;
                if (v < 0 || u + v > 1) continue;
                float t = Dot(e2, qv) * idet;
                if (t < 0) continue;
                float hy = in.xf.Point(o + d * t).y;
                if (hy <= maxY && hy > y) { y = hy; found = true; }
            }
        }
    }
    return found;
}

// On some maps the AI data is flat: Bespin Platforms stores every barrier, planning hub and most hint
// nodes on the (unwalkable) cloud terrain at y ~ 0 while the platforms are at ~100; the game only uses
// their x/z. Barriers are always stored at y = 0. Detect maps whose spawn paths float far above the
// terrain and show such markers on the highest model surface under them instead.
void SnapAiMarkers(Scene& s) {
    const Terrain& t = s.terrain;
    std::vector<float> above;
    for (auto& p : s.paths)
        for (auto& q : p.points) {
            float h;
            if (t.HeightAt(q.x, q.z, h)) above.push_back(q.y - h);
        }
    bool floating = false;
    if (!above.empty()) {
        std::nth_element(above.begin(), above.begin() + above.size() / 2, above.end());
        floating = above[above.size() / 2] > 20.f;
    }
    auto onTerrain = [&](float x, float y, float z) {
        float h;
        return !t.HeightAt(x, z, h) || std::fabs(y - h) < 5.f;
    };
    for (auto& h : s.hubs) {
        h.storedY = h.pos.y;
        float y;
        if (floating && onTerrain(h.pos.x, h.pos.y, h.pos.z) && s.ModelSurfaceAt(h.pos.x, h.pos.z, 1e5f, y)) { h.pos.y = y; h.snapped = true; }
    }
    for (auto& h : s.hints) {
        h.storedY = h.xf.m[13];
        float y;
        if (floating && onTerrain(h.xf.m[12], h.xf.m[13], h.xf.m[14]) && s.ModelSurfaceAt(h.xf.m[12], h.xf.m[14], 1e5f, y)) { h.xf.m[13] = y; h.snapped = true; }
    }
    for (auto& b : s.barriers) {
        b.storedY = b.xf.m[13];
        float y;
        if (!floating) continue;
        // a barrier often straddles a platform edge, so test its centre and corners and keep the highest hit
        bool hit = false; float best = -1e30f;
        for (int k = 0; k < 9; ++k) {
            float fx = float(k % 3 - 1) * 0.9f, fz = float(k / 3 - 1) * 0.9f;
            Vec3 q = b.xf.Point(Vec3(fx * b.size.x, 0, fz * b.size.z));
            if (s.ModelSurfaceAt(q.x, q.z, 1e5f, y) && y > best) { best = y; hit = true; }
        }
        if (hit) { b.xf.m[13] = best; b.snapped = true; }
    }
    if (floating) s.log.push_back("AI markers (barriers, hubs, hint nodes) are stored on the terrain here; shown on the model surface above them");
}

bool LoadMap(const std::wstring& path, Resources& res, Scene& scene, const LoadOptions& opt, std::string& err) {
    namespace fs = std::filesystem;
    scene = Scene{};
    scene.mapPath = path;
    res.Clear();
    if (!res.Add(path, err)) return false;
    const File& f = *res.Files().front();

    fs::path mapDir = fs::path(path).parent_path();
    fs::path lvlRoot = mapDir.parent_path();   // ..._LVL_PC
    auto tryAdd = [&](const fs::path& p) {
        std::error_code ec;
        if (!fs::exists(p, ec)) return false;
        std::string e;
        if (res.Add(p.wstring(), e)) { scene.log.push_back("loaded " + p.filename().u8string() + " (" + p.parent_path().filename().u8string() + ")"); return true; }
        scene.log.push_back("could not load " + p.u8string() + ": " + e);
        return false;
    };
    if (opt.autoCommon) {
        std::error_code ec;
        if (!tryAdd(lvlRoot / "Common" / "ENG" / "common.lvl") && !tryAdd(lvlRoot / "common.lvl")) {   // PC / Xbox layout
            if (fs::is_directory(lvlRoot / "Common", ec))
                for (auto& d : fs::directory_iterator(lvlRoot / "Common", ec))
                    if (tryAdd(d.path() / "common.lvl")) break;
        }
    }

    for (auto& x : opt.extraFiles) tryAdd(fs::path(x));

    // ---- world chunks ----
    std::vector<const Chunk*> worlds, terrains, skies, paths, plans;
    f.ForEach([&](const Chunk* c) {
        if (c->id == FourCC("wrld")) worlds.push_back(c);
        else if (c->id == FourCC("tern")) terrains.push_back(c);
        else if (c->id == FourCC("sky_")) skies.push_back(c);
        else if (c->id == FourCC("path") && c->parent && c->parent->id == FourCC("PATH")) paths.push_back(c);
        else if (c->id == FourCC("plan")) plans.push_back(c);
    });
    if (worlds.empty() && terrains.empty()) {
        err = "this .lvl has no world (wrld) or terrain (tern) chunk - open a map file such as GEO\\geo1.lvl";
        return false;
    }

    for (const Chunk* w : worlds) {
        WorldInfo wi;
        wi.name = Str(f, w->Child(FourCC("NAME")));
        wi.terrainName = Str(f, w->Child(FourCC("TNAM")));
        wi.skyName = Str(f, w->Child(FourCC("SNAM")));
        for (auto& cp : w->children) {
            const Chunk* c = cp.get();
            const Chunk* info = c->Child(FourCC("INFO"));
            if (!info) continue;
            if (c->id == FourCC("inst")) {
                Instance in;
                in.worldName = wi.name;
                in.cls = Str(f, info->Child(FourCC("TYPE")));
                in.name = Str(f, info->Child(FourCC("NAME")));
                in.xf = ReadXfrm(f, info->Child(FourCC("XFRM")));
                in.props = ReadProps(f, c);
                scene.instances.push_back(std::move(in));
                ++wi.instances;
            } else if (c->id == FourCC("regn")) {
                Region r;
                r.worldName = wi.name;
                r.shape = Lower(Str(f, info->Child(FourCC("TYPE"))));
                r.name = Str(f, info->Child(FourCC("NAME")));
                r.xf = ReadXfrm(f, info->Child(FourCC("XFRM")));
                r.size = ReadVec3(f, info->Child(FourCC("SIZE")));
                r.props = ReadProps(f, c);
                scene.regions.push_back(std::move(r));
                ++wi.regions;
            } else if (c->id == FourCC("BARR")) {
                Barrier b;
                b.worldName = wi.name;
                b.name = Str(f, info->Child(FourCC("NAME")));
                b.xf = ReadXfrm(f, info->Child(FourCC("XFRM")));
                // Barrier XFRMs are stored mirrored in z: the position's z has the opposite sign of every
                // other world object (checked on bes1/bes2/end1/geo1/nab2/tat2: negated, the barriers line
                // up with the props they surround), and the matrix has determinant -1 with the z axis
                // flipped. The x axis already gives the right heading, so only the position and the z axis
                // (which a symmetric box doesn't care about) are flipped.
                b.xf.m[14] = -b.xf.m[14];
                if (Dot(Cross(b.xf.Row(0), b.xf.Row(1)), b.xf.Row(2)) < 0) {
                    b.xf.m[8] = -b.xf.m[8];
                    b.xf.m[9] = -b.xf.m[9];
                    b.xf.m[10] = -b.xf.m[10];
                }
                b.size = ReadVec3(f, info->Child(FourCC("SIZE")));
                if (const Chunk* fl = info->Child(FourCC("FLAG")); fl && fl->dataSize >= 4) b.flags = f.Body(fl).U32();
                scene.barriers.push_back(std::move(b));
                ++wi.barriers;
            } else if (c->id == FourCC("Hint")) {
                Hint h;
                h.worldName = wi.name;
                h.type = Str(f, info->Child(FourCC("TYPE")));
                h.name = Str(f, info->Child(FourCC("NAME")));
                h.xf = ReadXfrm(f, info->Child(FourCC("XFRM")));
                h.props = ReadProps(f, c);
                scene.hints.push_back(std::move(h));
                ++wi.hints;
            }
        }
        scene.worlds.push_back(wi);
    }

    // side files for classes the map and common.lvl do not define (rep_*, cis_*, imp_*, all_* ...)
    if (opt.autoSides) {
        std::set<std::string> tried;
        for (auto& in : scene.instances) {
            if (res.Class(in.cls)) continue;
            std::string lc = Lower(in.cls);
            size_t us = lc.find('_');
            if (us == std::string::npos || us == 0 || us > 8) continue;
            std::string prefix = lc.substr(0, us);
            if (!tried.insert(prefix).second) continue;
            if (tryAdd(lvlRoot / "SIDE" / (prefix + ".lvl"))) continue;
            // Xbox: no SIDE folder, each map folder has <side><map><variant>.lvl (e.g. GEO\REPGEO1r.lvl)
            std::string stem = Lower(fs::path(path).stem().u8string());
            std::error_code ec;
            std::vector<fs::path> cands;
            for (auto& de : fs::directory_iterator(mapDir, ec)) {
                std::string fn = Lower(de.path().filename().u8string());
                if (fn.size() > prefix.size() + stem.size() && fn.compare(0, prefix.size() + stem.size(), prefix + stem) == 0 &&
                    fn.size() >= 4 && fn.compare(fn.size() - 4, 4, ".lvl") == 0)
                    cands.push_back(de.path());
            }
            std::sort(cands.begin(), cands.end());
            if (!cands.empty()) tryAdd(cands.front());
        }
    }

    // resolve classes -> models
    std::map<std::string, int> missing;
    for (auto& in : scene.instances) {
        in.classFound = res.Class(in.cls) != nullptr;
        if (!in.classFound) { missing[in.cls]++; continue; }
        in.geometry = res.ClassProp(in.cls, "GeometryName");
        in.label = res.RootLabel(in.cls);
        for (auto& p : in.props)
            if (Lower(p.key) == "geometryname" && !p.value.empty()) in.geometry = p.value;
        in.model = scene.ModelFor(res, in.geometry);
        if (!in.geometry.empty() && in.model < 0) scene.log.push_back("no model \"" + in.geometry + "\" for " + in.cls);
    }
    for (auto& [k, n] : missing) scene.log.push_back("class not found: " + k + " (x" + std::to_string(n) + ")");

    // terrain: the one the world names, else the first
    const Chunk* tern = nullptr;
    for (const Chunk* t : terrains) {
        if (!tern) tern = t;
        if (!scene.worlds.empty() && Lower(Str(f, t->Child(FourCC("NAME")))) == Lower(scene.worlds[0].terrainName)) { tern = t; break; }
    }
    if (tern) LoadTerrain(f, tern, scene.terrain, scene.log);

    const Chunk* sky = nullptr;
    for (const Chunk* s : skies) {
        if (!sky) sky = s;
        if (!scene.worlds.empty() && Lower(f.NameOf(s)) == Lower(scene.worlds[0].skyName)) { sky = s; break; }
    }
    if (sky) {
        LoadSky(f, sky, scene.sky);
        for (auto& m : scene.sky.domeModels) {
            int mi = scene.ModelFor(res, m);
            if (mi >= 0) scene.sky.skyModels.push_back(mi);
        }
    }

    // paths
    for (const Chunk* pc : paths) {
        Path p;
        p.name = Str(f, pc->Child(FourCC("NAME")));
        uint32_t count = 0;
        if (const Chunk* info = pc->Child(FourCC("INFO")); info && info->dataSize >= 4) count = f.Body(info).U32();
        if (const Chunk* pr = pc->Child(FourCC("PROP")))
            for (auto& s : SplitZero(f, pr))
                if (!s.empty()) p.props.push_back(s);
        if (const Chunk* pts = pc->Child(FourCC("PNTS")); pts && count) {
            size_t stride = pts->dataSize / count;
            for (uint32_t i = 0; i < count && stride >= 28; ++i) {
                Reader r(f.BodyPtr(pts) + i * stride, stride);
                float v[7];
                for (float& x : v) x = r.F32();
                p.points.emplace_back(v[0], v[1], v[2]);
                p.rotations.push_back(Quat{v[4], v[5], v[6], v[3]});
            }
        }
        scene.paths.push_back(std::move(p));
    }
    // AI planning graph
    for (const Chunk* pl : plans) {
        int hubBase = int(scene.hubs.size());
        uint32_t hubs = 0, arcs = 0;
        if (const Chunk* info = pl->Child(FourCC("INFO")); info && info->dataSize >= 4) {
            Reader r = f.Body(info);
            hubs = r.U16();
            arcs = r.U16();
        }
        if (const Chunk* n = pl->Child(FourCC("NODE")); n && hubs) {
            size_t stride = n->dataSize / hubs;
            for (uint32_t i = 0; i < hubs && stride >= 32; ++i) {
                Reader r(f.BodyPtr(n) + i * stride, stride);
                Hub h;
                h.name = r.FixedStr(16);
                h.pos.x = r.F32(); h.pos.y = r.F32(); h.pos.z = r.F32();
                h.radius = r.F32();
                scene.hubs.push_back(h);
            }
        }
        if (const Chunk* a = pl->Child(FourCC("ARCS")); a && arcs) {
            size_t stride = a->dataSize / arcs;
            for (uint32_t i = 0; i < arcs && stride >= 22; ++i) {
                Reader r(f.BodyPtr(a) + i * stride, stride);
                Arc arc;
                arc.name = r.FixedStr(16);
                arc.from = hubBase + r.U8();
                arc.to = hubBase + r.U8();
                arc.flags = r.U32();
                if (arc.from < int(scene.hubs.size()) && arc.to < int(scene.hubs.size())) scene.arcs.push_back(arc);
            }
        }
    }

    SnapAiMarkers(scene);

    // overall bounds
    scene.min = Vec3(1e30f, 1e30f, 1e30f);
    scene.max = Vec3(-1e30f, -1e30f, -1e30f);
    if (scene.terrain.present && !scene.terrain.patches.empty()) { scene.min = scene.terrain.min; scene.max = scene.terrain.max; }
    for (auto& in : scene.instances) {
        Vec3 p = in.xf.TranslationPart();
        scene.min = Min(scene.min, p);
        scene.max = Max(scene.max, p);
    }
    if (scene.min.x > scene.max.x) { scene.min = Vec3(-100, -10, -100); scene.max = Vec3(100, 50, 100); }
    return true;
}

// ---- object helpers --------------------------------------------------------------------------------
const char* KindName(ObjKind k) {
    switch (k) {
    case ObjKind::Instance: return "Object";
    case ObjKind::Region: return "Region";
    case ObjKind::Barrier: return "Barrier";
    case ObjKind::Hint: return "AI hint";
    case ObjKind::PathNode: return "Path";
    case ObjKind::Hub: return "Planning hub";
    default: return "?";
    }
}

static std::string V3(const Vec3& v) {
    char b[96];
    std::snprintf(b, sizeof b, "%.2f, %.2f, %.2f", v.x, v.y, v.z);
    return b;
}

static std::string Yaw(const Mat4& m) {
    Vec3 fwd = m.Row(2);
    char b[32];
    std::snprintf(b, sizeof b, "%.1f", std::atan2(fwd.x, fwd.z) * 57.29578f);
    return b;
}

std::string Describe(const Scene& s, ObjKind k, int i, std::vector<KeyValue>& props) {
    props.clear();
    switch (k) {
    case ObjKind::Instance: {
        const Instance& in = s.instances[size_t(i)];
        props.push_back({"Name", in.name});
        props.push_back({"Class", in.cls + (in.classFound ? "" : "  (class not loaded)")});
        if (!in.label.empty()) props.push_back({"Class label", in.label});
        props.push_back({"Geometry", in.geometry.empty() ? "(none - dummy)" : in.geometry + (in.model < 0 ? "  (model not found)" : "")});
        props.push_back({"Position", V3(in.xf.TranslationPart())});
        props.push_back({"Yaw", Yaw(in.xf)});
        props.push_back({"World", in.worldName});
        if (in.model >= 0) {
            const Model& m = s.models[size_t(in.model)];
            props.push_back({"Model bounds", V3(m.min) + "  ..  " + V3(m.max)});
            props.push_back({"Model parts", std::to_string(m.parts.size()) + ", " + std::to_string(m.indices.size() / 3) + " triangles"});
            if (!m.hardpoints.empty()) props.push_back({"Hardpoints", std::to_string(m.hardpoints.size())});
        }
        for (auto& p : in.props) props.push_back(p);
        return in.name + "  (" + in.cls + ")";
    }
    case ObjKind::Region: {
        const Region& r = s.regions[size_t(i)];
        props.push_back({"Name", r.name});
        props.push_back({"Shape", r.shape});
        props.push_back({"Position", V3(r.xf.TranslationPart())});
        props.push_back({"Size", V3(r.size)});
        props.push_back({"Yaw", Yaw(r.xf)});
        for (auto& p : r.props) props.push_back(p);
        return "Region " + r.name;
    }
    case ObjKind::Barrier: {
        const Barrier& b = s.barriers[size_t(i)];
        props.push_back({"Name", b.name});
        props.push_back({"Position", V3(b.xf.TranslationPart())});
        props.push_back({"Size", V3(b.size)});
        props.push_back({"Yaw", Yaw(b.xf)});
        char fl[16];
        std::snprintf(fl, sizeof fl, "0x%x", b.flags);
        std::string blocks;
        static const char* kNames[] = {"soldier", "small", "medium", "huge", "flyer"};
        for (int bit = 0; bit < 5; ++bit)
            if (b.flags & (1u << bit)) blocks += (blocks.empty() ? "" : ", ") + std::string(kNames[bit]);
        props.push_back({"Flags", std::string(fl) + (blocks.empty() ? "" : "  (" + blocks + ")")});
        if (b.snapped) props.push_back({"Stored height", std::to_string(b.storedY) + "  (shown on the surface above)"});
        return "Barrier " + b.name;
    }
    case ObjKind::Hint: {
        const Hint& h = s.hints[size_t(i)];
        static const char* kTypes[] = {"snipe", "patrol", "cover", "access", "jet jump", "mine", "land", "fly", "slice"};
        int t = std::atoi(h.type.c_str());
        props.push_back({"Name", h.name});
        props.push_back({"Type", h.type + (t >= 0 && t < 9 ? std::string("  (") + kTypes[t] + "?)" : "")});
        props.push_back({"Position", V3(h.xf.TranslationPart())});
        props.push_back({"Yaw", Yaw(h.xf)});
        if (h.snapped) props.push_back({"Stored height", std::to_string(h.storedY) + "  (shown on the surface above)"});
        for (auto& p : h.props) props.push_back(p);
        return "Hint " + h.name;
    }
    case ObjKind::PathNode: {
        const Path& p = s.paths[size_t(i)];
        props.push_back({"Name", p.name});
        props.push_back({"Points", std::to_string(p.points.size())});
        for (size_t n = 0; n < p.points.size(); ++n) props.push_back({"Point " + std::to_string(n), V3(p.points[n])});
        for (auto& x : p.props) props.push_back({"Property", x});
        return "Path " + p.name;
    }
    case ObjKind::Hub: {
        const Hub& h = s.hubs[size_t(i)];
        props.push_back({"Name", h.name});
        props.push_back({"Position", V3(h.pos)});
        char r[32];
        std::snprintf(r, sizeof r, "%.2f", h.radius);
        props.push_back({"Radius", r});
        if (h.snapped) props.push_back({"Stored height", std::to_string(h.storedY) + "  (shown on the surface above)"});
        int links = 0;
        for (auto& a : s.arcs)
            if (a.from == i || a.to == i) {
                ++links;
                const Hub& o = s.hubs[size_t(a.from == i ? a.to : a.from)];
                props.push_back({"Connection " + std::to_string(links), o.name + "  (" + a.name + ")"});
            }
        return "Hub " + h.name;
    }
    default: return {};
    }
}

Vec3 ObjectPosition(const Scene& s, ObjKind k, int i) {
    switch (k) {
    case ObjKind::Instance: return s.instances[size_t(i)].xf.TranslationPart();
    case ObjKind::Region: return s.regions[size_t(i)].xf.TranslationPart();
    case ObjKind::Barrier: return s.barriers[size_t(i)].xf.TranslationPart();
    case ObjKind::Hint: return s.hints[size_t(i)].xf.TranslationPart();
    case ObjKind::PathNode: return s.paths[size_t(i)].points.empty() ? Vec3() : s.paths[size_t(i)].points[0];
    case ObjKind::Hub: return s.hubs[size_t(i)].pos;
    default: return {};
    }
}

void ObjectBounds(const Scene& s, ObjKind k, int i, Mat4& xf, Vec3& mn, Vec3& mx) {
    xf = Mat4::Identity();
    mn = Vec3(-1, -1, -1);
    mx = Vec3(1, 1, 1);
    switch (k) {
    case ObjKind::Instance: {
        const Instance& in = s.instances[size_t(i)];
        xf = in.xf;
        if (in.model >= 0) {
            mn = s.models[size_t(in.model)].min;
            mx = s.models[size_t(in.model)].max;
        } else {
            mn = Vec3(-1, 0, -1);
            mx = Vec3(1, 2, 1);
        }
        break;
    }
    case ObjKind::Region: {
        const Region& r = s.regions[size_t(i)];
        xf = r.xf;
        Vec3 h = r.size;
        if (r.shape == "sphere") h = Vec3(r.size.x, r.size.x, r.size.x);
        else if (r.shape == "cylinder") h = Vec3(r.size.x, r.size.y, r.size.x);
        mn = -h;
        mx = h;
        break;
    }
    case ObjKind::Barrier: {
        const Barrier& b = s.barriers[size_t(i)];
        xf = b.xf;
        float h;   // barriers are stored at y = 0; they are drawn on the ground
        if (!b.snapped && s.terrain.HeightAt(xf.m[12], xf.m[14], h)) xf.m[13] = h;
        mn = Vec3(-b.size.x, -0.5f, -b.size.z);
        mx = Vec3(b.size.x, 3.f, b.size.z);
        break;
    }
    case ObjKind::Hint:
        xf = s.hints[size_t(i)].xf;
        mn = Vec3(-0.5f, 0, -0.5f);
        mx = Vec3(0.5f, 1.5f, 0.5f);
        break;
    case ObjKind::PathNode: {
        const Path& p = s.paths[size_t(i)];
        if (p.points.empty()) break;
        mn = mx = p.points[0];
        for (auto& v : p.points) { mn = Min(mn, v); mx = Max(mx, v); }
        mn -= Vec3(0.5f, 0.5f, 0.5f);
        mx += Vec3(0.5f, 0.5f, 0.5f);
        break;
    }
    case ObjKind::Hub: {
        const Hub& h = s.hubs[size_t(i)];
        float r = std::max(1.f, h.radius);
        mn = h.pos - Vec3(r, 1, r);
        mx = h.pos + Vec3(r, 1, r);
        break;
    }
    default: break;
    }
}

} // namespace world
