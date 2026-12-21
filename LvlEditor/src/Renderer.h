// Renderer.h - Direct3D 9 (fixed function) renderer for a world::Scene.
#pragma once
#include "World.h"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <d3d9.h>

#include <map>
#include <string>
#include <vector>

struct Camera {
    Vec3 pos{0, 50, 0};
    float yaw = 0, pitch = -0.3f;      // radians; yaw 0 looks along +z
    float fovY = 1.0f;
    float speed = 30.f;                // units per second
    Vec3 Forward() const { return {std::sin(yaw) * std::cos(pitch), std::sin(pitch), std::cos(yaw) * std::cos(pitch)}; }
    Vec3 Right() const { return Normalize(Cross(Forward(), Vec3(0, 1, 0))); }   // right-handed world
    void LookAt(const Vec3& target) {
        Vec3 d = Normalize(target - pos);
        yaw = std::atan2(d.x, d.z);
        pitch = std::asin(std::max(-1.f, std::min(1.f, d.y)));
    }
};

struct ViewOptions {
    bool terrain = true, terrainLight = true, objects = true, water = true, sky = true, fog = false;
    bool regions = true, barriers = false, hints = false, paths = true, planning = false;
    bool dummies = true, hardpoints = false, labels = true, wireframe = false, bounds = false, hud = true, grid = false;
    float labelDistance = 250.f;
    float drawDistance = 3000.f;
};

struct Selection {
    world::ObjKind kind = world::ObjKind::Count;
    int index = -1;
    bool Valid() const { return index >= 0 && kind != world::ObjKind::Count; }
};

struct PickResult {
    Selection sel;
    float distance = -1;
};

class Renderer {
public:
    bool Init(HWND wnd, std::string& err);
    void Shutdown();
    void Resize(int w, int h);
    // Builds GPU resources for a scene (keeps pointers to scene and resources).
    void SetScene(const world::Scene* scene, const world::Resources* res);
    void Render(const Camera& cam, const ViewOptions& opt, const Selection& sel, const std::vector<std::string>& hud);

    // Ray through a pixel of the view.
    void ScreenRay(const Camera& cam, int x, int y, Vec3& origin, Vec3& dir) const;
    PickResult Pick(const Camera& cam, const ViewOptions& opt, int x, int y) const;
    bool TerrainHit(const Vec3& origin, const Vec3& dir, Vec3& hit) const;

    int Width() const { return width_; }
    int Height() const { return height_; }
    size_t TextureCount() const { return textures_.size(); }
    const std::string& DeviceName() const { return deviceName_; }

private:
    struct GpuTexture {
        IDirect3DTexture9* tex = nullptr;
        bool alpha = false;
    };
    struct Buffer {   // one draw call worth of indexed triangles (16-bit indices)
        IDirect3DVertexBuffer9* vb = nullptr;
        IDirect3DIndexBuffer9* ib = nullptr;
        UINT verts = 0, tris = 0, stride = 0;
        DWORD fvf = 0;
    };
    struct TerrainBatch {
        int pass = 0;               // 0 base layer, 1 second layer, 2+ extra layers, -1 light
        IDirect3DTexture9* tex = nullptr;
        std::vector<Buffer> buffers;
    };
    struct GpuPart {
        IDirect3DTexture9* tex = nullptr;
        bool texAlpha = false;
        uint32_t flags = 0;
        UINT firstIndex = 0, tris = 0;
    };
    struct GpuModel {
        IDirect3DVertexBuffer9* vb = nullptr;
        IDirect3DIndexBuffer9* ib = nullptr;
        UINT verts = 0;
        bool hasNormals = false;
        std::vector<GpuPart> parts;
        float radius = 1;
        Vec3 center;
    };
    struct LineVertex { float x, y, z; DWORD color; };
    struct TextVertex { float x, y, z, rhw; DWORD color; float u, v; };

    bool CreateDevice(std::string& err);
    void ReleaseScene();
    IDirect3DTexture9* Texture(const std::string& name, bool* hasAlpha = nullptr);
    IDirect3DTexture9* UploadTexture(const world::File& f, const world::Chunk* tex, bool& alpha);
    void BuildTerrain();
    void BuildModels();
    template <class V> void AppendBuffers(std::vector<Buffer>& out, const std::vector<V>& verts, const std::vector<uint32_t>& tris, DWORD fvf);
    void CreateFontTexture();

    void SetupFrame(const Camera& cam, const ViewOptions& opt);
    void DrawSky(const Camera& cam, const ViewOptions& opt);
    void DrawTerrain(const ViewOptions& opt);
    void DrawWater(const ViewOptions& opt);
    void DrawModels(const Camera& cam, const ViewOptions& opt, bool transparentPass);
    void DrawModel(const GpuModel& m, const Mat4& world, bool transparentPass, bool lighting);
    void BuildOverlay(const Camera& cam, const ViewOptions& opt, const Selection& sel);
    void FlushLines(bool depthTest);

    // overlay helpers
    void Line(const Vec3& a, const Vec3& b, DWORD c) { (depthLines_ ? lines_ : linesTop_).push_back({a.x, a.y, a.z, c}), (depthLines_ ? lines_ : linesTop_).push_back({b.x, b.y, b.z, c}); }
    void Box(const Mat4& xf, const Vec3& mn, const Vec3& mx, DWORD c);
    void Circle(const Mat4& xf, float r, float y, DWORD c, int seg = 24);
    void Axes(const Mat4& xf, float len);
    void Label(const Camera& cam, const ViewOptions& opt, const Vec3& p, const std::string& text, DWORD color, bool force = false);
    void Text2D(float x, float y, const std::string& text, DWORD color);
    float TextWidth(const std::string& text) const;
    bool Project(const Vec3& p, float& sx, float& sy) const;

    HWND wnd_ = nullptr;
    IDirect3D9* d3d_ = nullptr;
    IDirect3DDevice9* dev_ = nullptr;
    D3DPRESENT_PARAMETERS pp_{};
    int width_ = 1, height_ = 1;
    bool lost_ = false;
    std::string deviceName_;
    bool index32_ = false;

    const world::Scene* scene_ = nullptr;
    const world::Resources* res_ = nullptr;
    std::map<std::string, GpuTexture> textures_;
    std::vector<TerrainBatch> terrain_;
    std::vector<Buffer> water_;
    IDirect3DTexture9* waterTex_ = nullptr;
    std::vector<GpuModel> models_;

    IDirect3DTexture9* font_ = nullptr;
    float glyphU_[96] = {}, glyphV_[96] = {}, glyphW_[96] = {};
    float fontCell_ = 16, fontTexSize_ = 256, fontHeight_ = 14;

    Mat4 view_, proj_, viewProj_;
    Vec3 camPos_;
    std::vector<LineVertex> lines_, linesTop_;
    bool depthLines_ = true;
    std::vector<TextVertex> text_;
};
