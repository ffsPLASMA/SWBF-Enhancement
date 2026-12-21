// Model.cpp - mesh extraction from modl chunks (for the wireframe preview and .obj export).
#include "Decode.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <map>

namespace lvl {

namespace {

struct Bone {
    std::string name, parent;
    float local[12];
    float world[12];
    bool done = false;
};

// Row-vector convention: p' = p.x*R0 + p.y*R1 + p.z*R2 + T
void Mul(const float a[12], const float b[12], float out[12]) {   // out = a * b (apply a, then b)
    for (int r = 0; r < 3; ++r)
        for (int c = 0; c < 3; ++c)
            out[r * 3 + c] = a[r * 3 + 0] * b[0 * 3 + c] + a[r * 3 + 1] * b[1 * 3 + c] + a[r * 3 + 2] * b[2 * 3 + c];
    for (int c = 0; c < 3; ++c) out[9 + c] = a[9] * b[c] + a[10] * b[3 + c] + a[11] * b[6 + c] + b[9 + c];
}

void Apply(const float m[12], const float* p, float* o) {
    float x = p[0], y = p[1], z = p[2];
    o[0] = x * m[0] + y * m[3] + z * m[6] + m[9];
    o[1] = x * m[1] + y * m[4] + z * m[7] + m[10];
    o[2] = x * m[2] + y * m[5] + z * m[8] + m[11];
}

std::vector<std::string> Strings(const File& f, const Chunk* c) {
    std::vector<std::string> v;
    if (!c) return v;
    Reader r = f.Body(c);
    while (r.Left()) v.push_back(r.CStr());
    return v;
}

// Finds the skeleton of the same name next to the model and computes bone world transforms.
std::map<std::string, Bone> LoadSkeleton(const File& f, const Chunk* modl, const std::string& name,
                                         std::vector<std::string>& order) {
    std::map<std::string, Bone> bones;
    if (!modl->parent) return bones;
    const Chunk* skel = nullptr;
    for (auto& ch : modl->parent->children)
        if (ch->id == FourCC("skel"))
            if (const Chunk* info = ch->Child(FourCC("INFO")); info && f.StringOf(info) == name) { skel = ch.get(); break; }
    if (!skel) return bones;
    auto names = Strings(f, skel->Child(FourCC("NAME")));
    order = names;
    auto parents = Strings(f, skel->Child(FourCC("PRNT")));
    const Chunk* x = skel->Child(FourCC("XFRM"));
    for (size_t i = 0; i < names.size(); ++i) {
        Bone b;
        b.name = names[i];
        b.parent = i < parents.size() ? parents[i] : "";
        static const float kIdentity[12] = {1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0};
        std::memcpy(b.local, kIdentity, sizeof kIdentity);
        if (x && (i + 1) * 48 <= x->dataSize) std::memcpy(b.local, f.BodyPtr(x) + i * 48, 48);
        bones[b.name] = b;
    }
    // resolve world transforms
    for (int pass = 0; pass < 64; ++pass) {
        bool progress = false;
        for (auto& [n, b] : bones) {
            if (b.done) continue;
            auto it = bones.find(b.parent);
            if (b.parent.empty() || it == bones.end() || it->first == n) {
                std::memcpy(b.world, b.local, sizeof b.world);
                b.done = progress = true;
            } else if (it->second.done) {
                Mul(b.local, it->second.world, b.world);
                b.done = progress = true;
            }
        }
        if (!progress) break;
    }
    return bones;
}

} // namespace

bool ExtractMesh(const File& f, const Chunk* modlIn, Mesh& m, std::string& err) {
    const Chunk* modl = EnclosingOf(modlIn, FourCC("modl"));
    if (!modl) { err = "not a model"; return false; }
    m = Mesh{};
    std::string name = f.StringOf(modl->Child(FourCC("NAME")));
    float bmin[3] = {-1, -1, -1}, bmax[3] = {1, 1, 1};
    if (const Chunk* info = modl->Child(FourCC("INFO")); info && info->dataSize >= 36) {
        Reader r = f.Body(info);
        // PC: 3 u32 before the bounding box (68 bytes in all); Xbox: 2 u32 (64 bytes)
        r.Skip(info->dataSize == 64 ? 8 : 12);
        for (float& v : bmin) v = r.F32();
        for (float& v : bmax) v = r.F32();
    }
    std::vector<std::string> boneOrder;
    auto bones = LoadSkeleton(f, modl, name, boneOrder);
    auto boneByIndex = [&](size_t i) -> const float* {
        if (i >= boneOrder.size()) return nullptr;
        auto it = bones.find(boneOrder[i]);
        return it != bones.end() && it->second.done ? it->second.world : nullptr;
    };

    for (auto& sp : modl->children) {
        const Chunk* s = sp.get();
        if (s->id != FourCC("segm")) continue;
        uint32_t primType = 5;
        if (const Chunk* info = s->Child(FourCC("INFO"))) primType = f.Body(info).U32();
        const Chunk* vb = nullptr;
        uint32_t vbFlags = 0, vbStride = 0, vbCount = 0;
        for (auto& vp : s->children) {
            if (vp->id != FourCC("VBUF") || vp->dataSize < 12) continue;
            Reader r = f.Body(vp.get());
            uint32_t n = r.U32(), st = r.U32(), fl = r.U32();
            if (!(fl & 0x2)) continue;
            bool better = !vb || ((vbFlags & 0x1000) && !(fl & 0x1000));
            if (better) { vb = vp.get(); vbFlags = fl; vbStride = st; vbCount = n; }
        }
        const Chunk* ib = s->Child(FourCC("IBUF"));
        if (!vb || !ib || !vbStride || 12 + size_t(vbCount) * vbStride > vb->dataSize) continue;

        // segment attached to a bone (rigid parts)
        const float* segXf = nullptr;
        if (const Chunk* bn = s->Child(FourCC("BNAM"))) {
            auto it = bones.find(f.StringOf(bn));
            if (it != bones.end() && it->second.done) segXf = it->second.world;
        }
        // skinned segments: every vertex is stored in the space of one bone. The bone is
        // BMAP[palette index]; the palette index comes from the vertex (byte 2 of the blend
        // field) or from the per-vertex SKIN table.
        std::vector<uint8_t> bmap, skin;
        if (const Chunk* bm = s->Child(FourCC("BMAP"))) {
            Reader r = f.Body(bm);
            uint32_t n = r.U32();
            for (uint32_t i = 0; i < n && r.Left(); ++i) bmap.push_back(r.U8());
        }
        if (const Chunk* sk = s->Child(FourCC("SKIN")); sk && sk->dataSize >= 8) {
            Reader r = f.Body(sk);
            uint32_t n = r.U32();
            r.U32();   // type
            for (uint32_t i = 0; i < n && r.Left(); ++i) skin.push_back(r.U8());
        }

        uint32_t base = uint32_t(m.positions.size() / 3);
        const uint8_t* vd = f.BodyPtr(vb) + 12;
        bool compressed = (vbFlags & 0x1000) != 0;
        // uncompressed layout: pos, blend idx, normal, tangents, color, static light, uv
        size_t off = 12, nrmOff = 0, uvOff = 0, palOff = 0;
        // compressed layouts: positions are int16 scaled to the model's bounding box, UVs int16 / 2048.
        //   PC:   pos 3 x i16 + pad, [blend 4], [weights 4], normal (D3DCOLOR), [tangents 8], [color 4], uv 2 x i16
        //   Xbox: pos 3 x i16, [weights 2], [blend indices 3], normal (NORMPACKED3 11:11:10), [color 4], uv 2 x i16
        bool xboxPacked = false;
        if (compressed) {
            auto layout = [&](bool xbox) {
                size_t o = xbox ? 6 : 8, n = 0, u = 0, pal = 0;
                if (xbox) {
                    if (vbFlags & 0x8) o += 2;
                    if (vbFlags & 0x4) { pal = o; o += 3; }
                } else {
                    if (vbFlags & 0x4) o += 4;
                    if (vbFlags & 0x8) o += 4;
                }
                if (vbFlags & 0x20) { n = o; o += 4; }
                if (vbFlags & 0x40) o += 8;
                if (vbFlags & 0x80) o += 4;
                if (vbFlags & 0x200) { u = o; o += 4; }
                if (o != vbStride) return false;
                nrmOff = n; uvOff = u; palOff = pal; xboxPacked = xbox;
                return true;
            };
            if (!layout(false)) layout(true);
        }
        if (!compressed) {
            if (vbFlags & 0x4) off += 4;
            if (vbFlags & 0x8) off += 4;
            if (vbFlags & 0x20) { nrmOff = off; off += 12; }
            if (vbFlags & 0x40) off += 24;
            if (vbFlags & 0x80) off += 4;
            if (vbFlags & 0x100) off += 4;
            if (vbFlags & 0x200) { uvOff = off; off += 8; }
            if (off != vbStride) nrmOff = uvOff = 0;   // unknown layout: positions only
        }
        for (uint32_t i = 0; i < vbCount; ++i) {
            const uint8_t* v = vd + size_t(i) * vbStride;
            float p[3];
            if (compressed) {
                int16_t q[3];
                std::memcpy(q, v, 6);
                for (int k = 0; k < 3; ++k) p[k] = bmin[k] + (float(q[k]) + 32768.f) / 65535.f * (bmax[k] - bmin[k]);
            } else {
                std::memcpy(p, v, 12);
            }
            const float* xf = segXf;
            // Xbox skinned vertices (weights + 3 bone indices) are already in bind-pose model space
            if (!bmap.empty() && !(xboxPacked && palOff)) {
                int pal = -1;
                if (!compressed && (vbFlags & 0x4)) pal = v[14];
                else if (i < skin.size()) pal = skin[i];
                if (pal >= 0 && size_t(pal) < bmap.size())
                    if (const float* bx = boneByIndex(bmap[size_t(pal)])) xf = bx;
            }
            if (xf) Apply(xf, p, p);
            m.positions.insert(m.positions.end(), p, p + 3);
            if (nrmOff) {
                float n[3];
                if (!compressed) {
                    std::memcpy(n, v + nrmOff, 12);
                } else if (xboxPacked) {
                    uint32_t q;
                    std::memcpy(&q, v + nrmOff, 4);
                    auto sx = [](uint32_t x, int bits) { int s = int(x); return s >= (1 << (bits - 1)) ? s - (1 << bits) : s; };
                    n[0] = float(sx(q & 0x7ff, 11)) / 1023.f;
                    n[1] = float(sx((q >> 11) & 0x7ff, 11)) / 1023.f;
                    n[2] = float(sx(q >> 22, 10)) / 511.f;
                } else {   // D3DCOLOR: x = R, y = G, z = B
                    n[0] = v[nrmOff + 2] / 127.5f - 1.f;
                    n[1] = v[nrmOff + 1] / 127.5f - 1.f;
                    n[2] = v[nrmOff] / 127.5f - 1.f;
                }
                if (xf) {
                    float z[3] = {0, 0, 0}, o[3], t[3];
                    Apply(xf, n, o);
                    Apply(xf, z, t);
                    n[0] = o[0] - t[0]; n[1] = o[1] - t[1]; n[2] = o[2] - t[2];
                }
                m.normals.insert(m.normals.end(), n, n + 3);
            }
            if (uvOff) {
                float uv[2];
                if (compressed) {
                    int16_t q[2];
                    std::memcpy(q, v + uvOff, 4);
                    uv[0] = q[0] / 2048.f;
                    uv[1] = q[1] / 2048.f;
                } else {
                    std::memcpy(uv, v + uvOff, 8);
                }
                m.uvs.insert(m.uvs.end(), uv, uv + 2);
            }
        }
        // keep attribute arrays aligned across segments
        size_t nv = m.positions.size() / 3;
        if (!m.normals.empty() && m.normals.size() / 3 != nv) m.normals.resize(nv * 3, 0.f);
        if (!m.uvs.empty() && m.uvs.size() / 2 != nv) m.uvs.resize(nv * 2, 0.f);

        Reader r = f.Body(ib);
        uint32_t ni = r.U32();
        std::vector<uint16_t> idx;
        idx.reserve(ni);
        for (uint32_t i = 0; i < ni && r.Left() >= 2; ++i) idx.push_back(r.U16());
        Mesh::Part part;
        part.firstIndex = uint32_t(m.indices.size());
        if (const Chunk* tn = s->Child(FourCC("TNAM"))) { Reader t = f.Body(tn); t.U32(); part.texture = t.CStr(); }
        if (const Chunk* bn = s->Child(FourCC("BNAM"))) part.bone = f.StringOf(bn);
        if (const Chunk* mt = s->Child(FourCC("MTRL")); mt && mt->dataSize >= 4) part.flags = f.Body(mt).U32();
        if (const Chunk* rt = s->Child(FourCC("RTYP"))) part.renderType = f.StringOf(rt);
        auto tri = [&](uint32_t a, uint32_t b, uint32_t c) {
            if (a == b || b == c || a == c || a >= vbCount || b >= vbCount || c >= vbCount) return;
            m.indices.push_back(base + a);
            m.indices.push_back(base + b);
            m.indices.push_back(base + c);
        };
        if (primType == 4) {
            for (size_t i = 0; i + 2 < idx.size(); i += 3) tri(idx[i], idx[i + 1], idx[i + 2]);
        } else {   // strip (SWBF uses degenerate triangles to join strips)
            for (size_t i = 2; i < idx.size(); ++i) {
                if (i & 1) tri(idx[i - 1], idx[i - 2], idx[i]);
                else tri(idx[i - 2], idx[i - 1], idx[i]);
            }
        }
        part.indexCount = uint32_t(m.indices.size()) - part.firstIndex;
        m.parts.push_back(part);
    }
    if (m.positions.empty()) { err = "model has no readable vertex data"; return false; }
    for (int k = 0; k < 3; ++k) { m.min[k] = 1e30f; m.max[k] = -1e30f; }
    for (size_t i = 0; i < m.positions.size(); i += 3)
        for (int k = 0; k < 3; ++k) {
            m.min[k] = std::min(m.min[k], m.positions[i + k]);
            m.max[k] = std::max(m.max[k], m.positions[i + k]);
        }
    return true;
}

bool ExportObj(const File& f, const Chunk* modl, const std::wstring& path, std::string& err) {
    Mesh m;
    if (!ExtractMesh(f, modl, m, err)) return false;
#ifdef _WIN32
    FILE* o = _wfopen(path.c_str(), L"wb");
#else
    FILE* o = std::fopen(std::string(path.begin(), path.end()).c_str(), "wb");
#endif
    if (!o) { err = "cannot create file"; return false; }
    std::fprintf(o, "# exported by SWBF LvlViewer from model '%s'\n", f.StringOf(EnclosingOf(modl, FourCC("modl"))->Child(FourCC("NAME"))).c_str());
    size_t nv = m.positions.size() / 3;
    for (size_t i = 0; i < nv; ++i) std::fprintf(o, "v %g %g %g\n", m.positions[i * 3], m.positions[i * 3 + 1], m.positions[i * 3 + 2]);
    bool hasN = m.normals.size() == nv * 3, hasT = m.uvs.size() == nv * 2;
    if (hasT) for (size_t i = 0; i < nv; ++i) std::fprintf(o, "vt %g %g\n", m.uvs[i * 2], 1.0f - m.uvs[i * 2 + 1]);
    if (hasN) for (size_t i = 0; i < nv; ++i) std::fprintf(o, "vn %g %g %g\n", m.normals[i * 3], m.normals[i * 3 + 1], m.normals[i * 3 + 2]);
    int pi = 0;
    for (auto& p : m.parts) {
        std::fprintf(o, "g segment%d%s%s\n", pi++, p.texture.empty() ? "" : "_", p.texture.c_str());
        if (!p.texture.empty()) std::fprintf(o, "usemtl %s\n", p.texture.c_str());
        for (uint32_t i = 0; i < p.indexCount; i += 3) {
            uint32_t a = m.indices[p.firstIndex + i] + 1, b = m.indices[p.firstIndex + i + 1] + 1, c = m.indices[p.firstIndex + i + 2] + 1;
            if (hasN && hasT) std::fprintf(o, "f %u/%u/%u %u/%u/%u %u/%u/%u\n", a, a, a, b, b, b, c, c, c);
            else if (hasT) std::fprintf(o, "f %u/%u %u/%u %u/%u\n", a, a, b, b, c, c);
            else if (hasN) std::fprintf(o, "f %u//%u %u//%u %u//%u\n", a, a, b, b, c, c);
            else std::fprintf(o, "f %u %u %u\n", a, b, c);
        }
    }
    bool ok = !std::ferror(o);
    std::fclose(o);
    if (!ok) err = "write error";
    return ok;
}

} // namespace lvl
