// scenetest - command-line check of the LvlEditor scene builder (no window, no D3D).
//   scenetest map.lvl            summary, load log and placement checks
#include "../src/World.h"
#include <cstdio>
#include <map>
using namespace world;
int main(int argc, char** argv) {
    if (argc < 2) { std::printf("usage: scenetest map.lvl\n"); return 1; }
    Resources res; Scene s; std::string err; LoadOptions opt;
    std::string p = argv[1];
    if (!LoadMap(std::wstring(p.begin(), p.end()), res, s, opt, err)) { std::printf("error: %s\n", err.c_str()); return 1; }
    std::printf("worlds %zu instances %zu regions %zu barriers %zu hints %zu paths %zu hubs %zu arcs %zu models %zu files %zu\n",
        s.worlds.size(), s.instances.size(), s.regions.size(), s.barriers.size(), s.hints.size(), s.paths.size(), s.hubs.size(), s.arcs.size(), s.models.size(), res.Files().size());
    const Terrain& t = s.terrain;
    std::printf("terrain %s patches %zu grid %d unit %.1f bounds (%.0f %.0f %.0f)-(%.0f %.0f %.0f) water %zu tex '%s' h %.2f\n", t.name.c_str(), t.patches.size(), t.gridSize, t.gridUnit,
        t.min.x, t.min.y, t.min.z, t.max.x, t.max.y, t.max.z, t.water.size(), t.waterTexture.c_str(), t.waterHeight);
    for (size_t i = 0; i < t.layers.size(); ++i) std::printf("  layer %zu %s scale %.1f axis %d tex %s\n", i, t.layers[i].texture.c_str(), t.layers[i].scale, t.layers[i].axis, res.Texture(t.layers[i].texture) ? "ok" : "MISSING");
    // alpha / colour stats
    double sumc = 0; long nv = 0; long nonzeroA1 = 0, n1 = 0;
    for (auto& pt : t.patches) for (auto& v : pt.verts) { sumc += ((v.color >> 16) & 255) + ((v.color >> 8) & 255) + (v.color & 255); ++nv; if (pt.layers.size() == 1) { ++n1; if (v.color >> 24) ++nonzeroA1; } }
    std::printf("avg base rgb %.1f, 1-layer verts with alpha %ld / %ld\n", sumc / nv / 3, nonzeroA1, n1);
    // placement: instance y - terrain height
    int above = 0, near = 0, below = 0, off = 0;
    for (auto& in : s.instances) { Vec3 q = in.xf.TranslationPart(); float y; if (!t.HeightAt(q.x, q.z, y)) { ++off; continue; } float d = q.y - y; if (std::fabs(d) < 1.5f) ++near; else if (d > 0) ++above; else ++below; }
    std::printf("instances vs terrain: near %d above %d below %d off %d\n", near, above, below, off);
    int near2 = 0;
    for (auto& in : s.instances) { Vec3 q = in.xf.TranslationPart(); float y; if (t.HeightAt(q.x, -q.z, y) && std::fabs(q.y - y) < 1.5f) ++near2; }
    std::printf("  with z mirrored: near %d\n", near2);
    int near3 = 0; for (auto& in : s.instances) { Vec3 q = in.xf.TranslationPart(); float y; if (t.HeightAt(-q.x, q.z, y) && std::fabs(q.y - y) < 1.5f) ++near3; }
    std::printf("  with x mirrored: near %d\n", near3);
    std::map<uint32_t,int> flags; for (auto& m : s.models) for (auto& pp : m.parts) flags[pp.flags]++;
    for (auto& [k,v] : flags) std::printf("  mtrl flags 0x%x x%d\n", k, v);
    if (!t.water.empty()) std::printf("water p0 (%.1f %.1f %.1f) uv %.2f %.2f\n", t.water[0].pos[0].x, t.water[0].pos[0].y, t.water[0].pos[0].z, t.water[0].uv[0], t.water[0].uv[1]);
    std::printf("sky %s domes %zu fog %08x %.0f-%.0f ambient %08x sun %08x dir %.2f %.2f %.2f dome tex %s\n", s.sky.name.c_str(), s.sky.skyModels.size(), s.sky.fogColor, s.sky.fogNear, s.sky.fogFar, s.sky.ambient, s.sky.sunColor, s.sky.sunDir.x, s.sky.sunDir.y, s.sky.sunDir.z, s.sky.domeTexture.c_str());
    for (auto& l : s.log) std::printf("log: %s\n", l.c_str());
    int noModel = 0; for (auto& in : s.instances) if (in.model < 0) ++noModel; std::printf("instances without model %d\n", noModel);
}
