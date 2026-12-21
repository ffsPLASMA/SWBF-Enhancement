// World.h - builds a renderable description of a SWBF (2004) map from munged .lvl files.
//
// Platform independent (no Windows / D3D types) so it can be tested from the command line.
// The parsers in ../LvlViewer/src do the low-level work (chunks, textures, meshes).
#pragma once
#include "../../LvlViewer/src/Decode.h"
#include "../../LvlViewer/src/Lvl.h"
#include "MathUtil.h"

#include <map>
#include <memory>
#include <string>
#include <vector>

namespace world {

using lvl::Chunk;
using lvl::File;

struct KeyValue {
    std::string key, value;
};

// ---- resources: every chunk that can be looked up by name --------------------------------
struct ChunkRef {
    const File* file = nullptr;
    const Chunk* chunk = nullptr;
    explicit operator bool() const { return chunk != nullptr; }
};

struct OdfClass {
    std::string name, base;          // base = ClassLabel or ClassParent
    std::string kind;                // entc / ordc / wpnc / expc
    std::vector<KeyValue> props;
    const File* file = nullptr;
    std::string Get(const std::string& key) const;   // case-insensitive, "" if missing
};

class Resources {
public:
    // Loads and indexes a .lvl file. Files added later do not override names already known.
    bool Add(const std::wstring& path, std::string& err);
    bool Has(const std::wstring& path) const;
    void Clear();

    const std::vector<std::unique_ptr<File>>& Files() const { return files_; }
    ChunkRef Model(const std::string& name) const;        // modl (or LOD0 of a gmod)
    ChunkRef Texture(const std::string& name) const;      // tex_
    const OdfClass* Class(const std::string& name) const;
    // Follows ClassParent links until the property is found.
    std::string ClassProp(const std::string& cls, const std::string& key, int maxDepth = 12) const;
    std::string RootLabel(const std::string& cls) const;  // ClassLabel at the end of the chain

private:
    void Index(const File* f);
    std::vector<std::unique_ptr<File>> files_;
    std::map<std::string, ChunkRef> models_, textures_;
    std::map<std::string, std::string> gmodLod0_;
    std::map<std::string, OdfClass> classes_;
};

std::string Lower(std::string s);
std::string TexKey(const std::string& name);   // lower case, extension removed

// ---- terrain ---------------------------------------------------------------------------------
struct TerrainVertex {
    Vec3 pos, normal;
    uint32_t color = 0;   // 0xAARRGGBB: rgb = baked light/color, a = weight of the patch's 2nd layer
};
struct TerrainLayerPass {    // one blended texture layer drawn over a patch
    int layer = 0;           // index into Terrain::layers
    std::vector<TerrainVertex> verts;   // alpha = layer weight
    std::vector<uint32_t> tris;         // triangle list
};
struct TerrainPatch {
    int px = 0, pz = 0;
    std::vector<int> layers;            // texture layers used by this patch (first = base)
    std::vector<TerrainVertex> verts;   // world space
    std::vector<uint32_t> tris;         // triangle list
    std::vector<TerrainLayerPass> extra;   // 3rd+ layers with their own geometry
    Vec3 min, max;
};
struct TerrainLayer {
    std::string texture;
    float scale = 16.f;    // world units per texture repeat
    int axis = 0;          // projection: 0 XZ, 1 XY, 2 YZ, 3 ZX, 4 YX, 5 ZY
    float rotation = 0.f;
};
struct WaterPatch {
    std::vector<Vec3> pos;
    std::vector<float> uv;      // 2 per vertex
    std::vector<uint32_t> tris;
};
struct Terrain {
    bool present = false;
    std::string name;
    float gridUnit = 8.f, heightScale = 0.06f, heightFloor = 0, heightCeiling = 0;
    int gridSize = 0, patchCells = 8;
    std::vector<TerrainLayer> layers;
    std::vector<std::string> detailTextures;
    std::vector<TerrainPatch> patches;
    std::vector<int> grid;          // patch index per (pz * patchesPerSide + px), -1 = none
    int patchesPerSide = 0;
    Vec3 min, max;
    // water
    std::string waterTexture;
    float waterHeight = 0;
    uint32_t waterColor = 0x804080c0;
    std::vector<WaterPatch> water;

    // Height under (x, z) from the patch triangles, false outside the terrain.
    bool HeightAt(float x, float z, float& y) const;
};

// ---- world objects ------------------------------------------------------------------------
enum class ObjKind { Instance, Region, Barrier, Hint, PathNode, Hub, Count };
const char* KindName(ObjKind k);

struct Instance {
    std::string name, cls, worldName;
    std::string geometry;     // resolved GeometryName ("" = none)
    std::string label;        // ClassLabel at the root of the class chain (prop, commandpost ...)
    bool classFound = false;
    Mat4 xf;                  // object -> world
    std::vector<KeyValue> props;
    int model = -1;           // index into Scene::models, -1 = draw a marker
};
struct Region {
    std::string name, shape, worldName;   // shape: box / sphere / cylinder
    Mat4 xf;
    Vec3 size;
    std::vector<KeyValue> props;
};
struct Barrier {
    std::string name, worldName;
    Mat4 xf;
    Vec3 size;
    uint32_t flags = 0;
    bool snapped = false;     // drawn on a model surface (see SnapAiMarkers) instead of the terrain
    float storedY = 0;
};
struct Hint {
    std::string name, type, worldName;
    Mat4 xf;
    std::vector<KeyValue> props;
    bool snapped = false;
    float storedY = 0;
};
struct Path {
    std::string name;
    std::vector<Vec3> points;
    std::vector<Quat> rotations;
    std::vector<std::string> props;
};
struct Hub {
    std::string name;
    Vec3 pos;
    float radius = 0;
    bool snapped = false;
    float storedY = 0;
};
struct Arc {
    std::string name;
    int from = 0, to = 0;
    uint32_t flags = 0;
};

// ---- models --------------------------------------------------------------------------------
// Material flags of a model segment (MTRL), names as in the modding tools.
enum : uint32_t {
    kMatNormal = 1, kMatHardEdged = 2, kMatTransparent = 4, kMatGlossMap = 8, kMatGlow = 16,
    kMatBump = 32, kMatAdditive = 64, kMatSpecular = 128, kMatEnvMap = 256, kMatVertexLit = 512,
    kMatDoubleSided = 0x10000, kMatScrolling = 0x1000000, kMatEnergy = 0x2000000, kMatAnimated = 0x4000000,
};
struct ModelPart {
    std::string texture;
    uint32_t flags = 0;
    std::string renderType;
    uint32_t firstIndex = 0, indexCount = 0;
};
struct Model {
    std::string name;
    std::vector<Vec3> pos, normal;
    std::vector<float> uv;
    std::vector<uint32_t> indices;
    std::vector<ModelPart> parts;
    Vec3 min, max;
    std::vector<std::pair<std::string, Mat4>> hardpoints;   // hp_* bones (dummies), model space
};

// ---- sky / lighting --------------------------------------------------------------------------
struct Sky {
    std::string name;
    uint32_t fogColor = 0xff8090a0, ambient = 0xff606060, sunColor = 0xffffffff;
    float fogNear = 100, fogFar = 1000, nearScene = 0, farScene = 1000;
    Vec3 sunDir = Vec3(-0.4f, -0.8f, -0.3f);
    std::vector<std::string> domeModels;   // index into Scene::models via skyModels
    std::vector<int> skyModels;
    std::string domeTexture;
    std::vector<KeyValue> config;          // flattened for the property list
};

struct WorldInfo {
    std::string name, terrainName, skyName;
    int instances = 0, regions = 0, barriers = 0, hints = 0;
};

struct Scene {
    std::wstring mapPath;
    std::vector<WorldInfo> worlds;
    Terrain terrain;
    Sky sky;
    std::vector<Instance> instances;
    std::vector<Region> regions;
    std::vector<Barrier> barriers;
    std::vector<Hint> hints;
    std::vector<Path> paths;
    std::vector<Hub> hubs;
    std::vector<Arc> arcs;
    std::vector<Model> models;
    std::map<std::string, int> modelIndex;
    std::vector<std::string> log;     // load notes / warnings shown to the user
    Vec3 min, max;                    // bounds of everything

    int ModelFor(const Resources& res, const std::string& name);   // loads on demand, -1 if missing
    // Highest model surface (not terrain) under (x, z) below maxY. False if there is none.
    bool ModelSurfaceAt(float x, float z, float maxY, float& y) const;
};

// Loads the map at `path` (and resources that help, see options) into `scene`.
struct LoadOptions {
    bool autoCommon = true;    // also load ..\Common\ENG\common.lvl (com_* classes) and core.lvl
    bool autoSides = true;     // load SIDE\<prefix>.lvl for classes named rep_ / cis_ / imp_ / all_ ...
    std::vector<std::wstring> extraFiles;   // more resource .lvl files picked by the user
};
bool LoadMap(const std::wstring& path, Resources& res, Scene& scene, const LoadOptions& opt, std::string& err);

// Object helpers for the UI.
std::string Describe(const Scene& s, ObjKind k, int index, std::vector<KeyValue>& props);
Vec3 ObjectPosition(const Scene& s, ObjKind k, int index);
// Object-space bounds used for picking and the selection box.
void ObjectBounds(const Scene& s, ObjKind k, int index, Mat4& xf, Vec3& mn, Vec3& mx);

} // namespace world
