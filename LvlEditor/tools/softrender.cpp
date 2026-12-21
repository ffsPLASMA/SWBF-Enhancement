// softrender - CPU rasterizer that draws a LvlEditor scene to a .tga, to check the scene builder
// without a GPU (development tool, not part of the Visual Studio build).
//   softrender map.lvl out.tga top|persp [eyeX eyeY eyeZ lookX lookY lookZ]
#include "../src/World.h"
#include "../../LvlViewer/src/Texture.h"
#include <cstdio>
#include <map>
using namespace world;

struct Img { int w, h; std::vector<uint32_t> px; std::vector<float> z; };
struct Tex { lvl::Image img; bool ok = false; };
static std::map<std::string, Tex> gTex;
static const Resources* gRes;
static const Tex* GetTex(const std::string& name) {
    auto it = gTex.find(name);
    if (it != gTex.end()) return it->second.ok ? &it->second : nullptr;
    Tex& t = gTex[name];
    ChunkRef r = gRes->Texture(name);
    std::string d, e;
    if (r) t.ok = lvl::DecodeTextureFor(*r.file, r.chunk, t.img, d, e);
    return t.ok ? &t : nullptr;
}
static uint32_t Sample(const Tex* t, float u, float v) {
    if (!t) return 0xffc0c0c0;
    int w = t->img.width, h = t->img.height;
    int x = int(std::floor(u * w)) % w, y = int(std::floor(v * h)) % h;
    if (x < 0) x += w; if (y < 0) y += h;
    return t->img.pixels[size_t(y) * w + x];
}
struct V { Vec3 p; float u, v; float r, g, b, a; };
enum Blend { Opaque, Alpha, Mul2x };
static Mat4 gVP; static bool gOrtho;
static void Tri(Img& im, const V* in, const Tex* tex, Blend bl, bool alphaTest) {
    float sx[3], sy[3], sz[3], iw[3];
    for (int i = 0; i < 3; ++i) {
        const Vec3& p = in[i].p; const float* m = gVP.m;
        float x = p.x*m[0]+p.y*m[4]+p.z*m[8]+m[12], y = p.x*m[1]+p.y*m[5]+p.z*m[9]+m[13], z = p.x*m[2]+p.y*m[6]+p.z*m[10]+m[14], w = p.x*m[3]+p.y*m[7]+p.z*m[11]+m[15];
        if (w < 0.1f) return;
        iw[i] = 1.f / w; sx[i] = (x * iw[i] * 0.5f + 0.5f) * im.w; sy[i] = (0.5f - y * iw[i] * 0.5f) * im.h; sz[i] = z * iw[i];
    }
    float area = (sx[1]-sx[0])*(sy[2]-sy[0]) - (sx[2]-sx[0])*(sy[1]-sy[0]);
    if (std::fabs(area) < 1e-6f) return;
    int x0 = std::max(0, int(std::floor(std::min({sx[0],sx[1],sx[2]})))), x1 = std::min(im.w-1, int(std::ceil(std::max({sx[0],sx[1],sx[2]}))));
    int y0 = std::max(0, int(std::floor(std::min({sy[0],sy[1],sy[2]})))), y1 = std::min(im.h-1, int(std::ceil(std::max({sy[0],sy[1],sy[2]}))));
    if ((x1-x0) > 4000 || (y1 - y0) > 4000) return;
    for (int y = y0; y <= y1; ++y) for (int x = x0; x <= x1; ++x) {
        float px = x + 0.5f, py = y + 0.5f;
        float w0 = ((sx[1]-px)*(sy[2]-py) - (sx[2]-px)*(sy[1]-py)) / area;
        float w1 = ((sx[2]-px)*(sy[0]-py) - (sx[0]-px)*(sy[2]-py)) / area;
        float w2 = 1 - w0 - w1;
        if (w0 < 0 || w1 < 0 || w2 < 0) continue;
        float z = w0*sz[0] + w1*sz[1] + w2*sz[2];
        size_t idx = size_t(y) * im.w + x;
        if (z < 0 || z > 1) continue;
        if (bl == Opaque ? z >= im.z[idx] : z > im.z[idx] + 1e-5f) continue;
        float q0 = w0*iw[0], q1 = w1*iw[1], q2 = w2*iw[2], qs = q0+q1+q2; q0/=qs; q1/=qs; q2/=qs;
        auto L = [&](float V::*f) { return q0*(in[0].*f) + q1*(in[1].*f) + q2*(in[2].*f); };
        uint32_t t = tex || bl != Mul2x ? Sample(tex, L(&V::u), L(&V::v)) : 0xffffffff;
        float ta = (t >> 24) / 255.f;
        if (alphaTest && ta < 0.5f) continue;
        float r = ((t >> 16) & 255) * L(&V::r), g = ((t >> 8) & 255) * L(&V::g), b = (t & 255) * L(&V::b), a = L(&V::a);
        uint32_t& d = im.px[idx];
        float dr = (d >> 16) & 255, dg = (d >> 8) & 255, db = d & 255;
        if (bl == Alpha) { r = r*a + dr*(1-a); g = g*a + dg*(1-a); b = b*a + db*(1-a); }
        else if (bl == Mul2x) { r = dr * L(&V::r) * 2; g = dg * L(&V::g) * 2; b = db * L(&V::b) * 2; }
        auto c = [](float v) { return uint32_t(std::max(0.f, std::min(255.f, v))); };
        d = 0xff000000 | (c(r) << 16) | (c(g) << 8) | c(b);
        if (bl == Opaque) im.z[idx] = z;
    }
}
static void UV(const TerrainLayer& L, const Vec3& p, float& u, float& v) {
    float a, b;
    switch (L.axis) { case 1: a = p.x; b = p.y; break; case 2: a = p.y; b = p.z; break; case 3: a = p.z; b = p.x; break; case 4: a = p.y; b = p.x; break; case 5: a = p.z; b = p.y; break; default: a = p.x; b = p.z; }
    u = a / L.scale; v = b / L.scale;
}
int main(int argc, char** argv) {
    Resources res; Scene s; std::string err; LoadOptions opt; gRes = &res;
    std::string p = argv[1];
    if (!LoadMap(std::wstring(p.begin(), p.end()), res, s, opt, err)) { std::printf("error: %s\n", err.c_str()); return 1; }
    Img im; im.w = 1024; im.h = 768; std::string mode = argv[3];
    if (mode == "top") im.h = 1024;
    im.px.assign(size_t(im.w) * im.h, 0xff304050); im.z.assign(im.px.size(), 1.f);
    if (mode == "top") {
        float half = s.terrain.gridSize * s.terrain.gridUnit * 0.5f; if (half <= 0) half = 1024;
        // looking down -y, +x right, +z up on the image
        Mat4 view = Mat4::LookAt(Vec3(0, 2000, 0), Vec3(0, -1, 0), Vec3(0, 0, 1));
        Mat4 proj; std::memset(proj.m, 0, sizeof proj.m); proj.m[0] = 1 / half; proj.m[5] = 1 / half; proj.m[10] = 1 / 4000.f; proj.m[15] = 1;
        gVP = view * proj;
    } else {
        Vec3 eye(std::atof(argv[4]), std::atof(argv[5]), std::atof(argv[6])), at(std::atof(argv[7]), std::atof(argv[8]), std::atof(argv[9]));
        gVP = Mat4::LookAtRH(eye, at - eye, Vec3(0, 1, 0)) * Mat4::PerspectiveRH(1.0f, float(im.w) / im.h, 1.f, 5000.f);
    }
    const Terrain& t = s.terrain;
    auto tv = [&](const TerrainVertex& v, const TerrainLayer& L, bool white) { V o; o.p = v.pos; UV(L, v.pos, o.u, o.v); o.r = o.g = o.b = 1; o.a = (v.color >> 24) / 255.f; if (!white) { o.r = ((v.color >> 16) & 255) / 255.f; o.g = ((v.color >> 8) & 255) / 255.f; o.b = (v.color & 255) / 255.f; } return o; };
    for (int pass = 0; pass < 4; ++pass)
        for (auto& pt : t.patches) {
            if (pass == 0 || pass == 1) {
                if (pass == 1 && pt.layers.size() < 2) continue;
                const TerrainLayer& L = t.layers[size_t(pt.layers[size_t(pass)])];
                const Tex* tx = GetTex(L.texture);
                for (size_t i = 0; i + 2 < pt.tris.size(); i += 3) { V v[3]; for (int k = 0; k < 3; ++k) { v[k] = tv(pt.verts[pt.tris[i + k]], L, true); if (pass == 0) v[k].a = 1; } Tri(im, v, tx, pass == 0 ? Opaque : Alpha, false); }
            } else if (pass == 2) {
                for (auto& lp : pt.extra) { const TerrainLayer& L = t.layers[size_t(lp.layer)]; const Tex* tx = GetTex(L.texture);
                    for (size_t i = 0; i + 2 < lp.tris.size(); i += 3) { V v[3]; for (int k = 0; k < 3; ++k) v[k] = tv(lp.verts[lp.tris[i + k]], L, true); Tri(im, v, tx, Alpha, false); } }
            } else {
                for (size_t i = 0; i + 2 < pt.tris.size(); i += 3) { V v[3]; for (int k = 0; k < 3; ++k) v[k] = tv(pt.verts[pt.tris[i + k]], t.layers[0], false); Tri(im, v, nullptr, Mul2x, false); }
            }
        }
    for (auto& wp : t.water) for (size_t i = 0; i + 2 < wp.tris.size(); i += 3) { V v[3]; for (int k = 0; k < 3; ++k) { uint32_t idx = wp.tris[i+k]; v[k].p = wp.pos[idx]; v[k].u = wp.uv[idx*2]; v[k].v = wp.uv[idx*2+1]; v[k].r = 0.4f; v[k].g = 0.6f; v[k].b = 0.8f; v[k].a = 0.6f; } Tri(im, v, nullptr, Alpha, false); }
    Vec3 sun = -s.sky.sunDir;
    for (auto& in : s.instances) {
        if (in.model < 0) continue;
        const Model& m = s.models[size_t(in.model)];
        for (auto& part : m.parts) {
            const Tex* tx = GetTex(part.texture);
            bool alpha = (part.flags & (kMatHardEdged | kMatTransparent)) != 0;
            for (uint32_t i = part.firstIndex; i + 2 < part.firstIndex + part.indexCount; i += 3) {
                V v[3];
                for (int k = 0; k < 3; ++k) { uint32_t idx = m.indices[i + k]; v[k].p = in.xf.Point(m.pos[idx]); v[k].u = m.uv.empty() ? 0 : m.uv[idx*2]; v[k].v = m.uv.empty() ? 0 : m.uv[idx*2+1];
                    float l = 0.8f; if (!m.normal.empty()) { Vec3 n = Normalize(in.xf.Dir(m.normal[idx])); l = 0.45f + 0.75f * std::max(0.f, Dot(n, sun)); } v[k].r = v[k].g = v[k].b = l; v[k].a = 1; }
                Tri(im, v, tx, Opaque, alpha);
            }
        }
    }
    FILE* f = std::fopen(argv[2], "wb");
    uint8_t hdr[18] = {0, 0, 2}; hdr[12] = im.w & 255; hdr[13] = im.w >> 8; hdr[14] = im.h & 255; hdr[15] = im.h >> 8; hdr[16] = 32; hdr[17] = 0x28;
    std::fwrite(hdr, 1, 18, f); std::fwrite(im.px.data(), 4, im.px.size(), f); std::fclose(f);
    std::printf("wrote %s\n", argv[2]);
}
