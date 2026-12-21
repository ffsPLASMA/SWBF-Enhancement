// Decode.h - turns chunks into human readable metadata (labels, property lists, text dumps)
// and extracts textures, meshes and sounds for previewing / exporting.
#pragma once
#include "Lvl.h"
#include "Texture.h"

#include <string>
#include <vector>

namespace lvl {

struct Prop {
    std::string key, value;
};

enum class PreviewKind { None, Texture, Model, Sound };

struct Details {
    std::string title;            // "Texture: rep_inf_trooper"
    std::vector<Prop> props;      // shown in the Properties list
    std::string text;             // shown in the Details tab (ODF text, disassembly, tables ...)
    PreviewKind preview = PreviewKind::None;
};

// Friendly name of a chunk type ("Texture", "Model", "Entity class" ...), "" if unknown.
std::string TypeName(const Chunk* c);
// Tree label: "tex_  rep_inf_trooper  [DXT1 256x256]".
std::string ChunkLabel(const File& f, const Chunk* c);
// Full metadata for the selected chunk.
Details Describe(const File& f, const Chunk* c);

// ---- textures ---------------------------------------------------------------------------
struct TexLevel {
    const Chunk* fmt = nullptr;   // FMT_ chunk (PC); null for Xbox textures
    uint32_t format = 0;          // PC D3DFORMAT (Xbox formats are translated; 0 = unknown)
    int width = 0, height = 0, depth = 0, mips = 0, type = 0;   // type: 1 = 2D, 2 = cube, 3 = volume
    // Xbox: tex_ holds INFO (w:u16 h:u16 depth:u16 mips:u16 type:u32 format:u32 size:u32) and one BODY
    // with every face's mip chain; uncompressed formats are swizzled.
    const Chunk* xboxBody = nullptr;
    uint32_t xboxFormat = 0;
    bool swizzled = false;
    int faces = 1;
};
const Chunk* EnclosingOf(const Chunk* c, uint32_t fourcc);   // nearest ancestor (or self) with that id
std::vector<TexLevel> TextureFormats(const File& f, const Chunk* tex);
// One mip of one face in linear (PC) layout, format L.format. Works for PC and Xbox textures.
bool TextureMip(const File& f, const TexLevel& L, int face, int mip, std::vector<uint8_t>& out);
std::string TexFormatName(const TexLevel& L);
// Decodes the surface that best matches the selection: a LVL_ (mip) selection shows that mip,
// anything else inside a tex_ shows mip 0 of the first format.
bool DecodeTextureFor(const File& f, const Chunk* sel, Image& out, std::string& desc, std::string& err);
bool ExportTextureDds(const File& f, const Chunk* tex, const std::wstring& path, std::string& err);

// ---- models -----------------------------------------------------------------------------
struct Mesh {
    struct Part { std::string texture, bone, renderType; uint32_t flags = 0, firstIndex = 0, indexCount = 0; };   // flags = MTRL material flags
    std::vector<float> positions;    // xyz
    std::vector<float> normals;      // xyz (may be empty)
    std::vector<float> uvs;          // uv (may be empty)
    std::vector<uint32_t> indices;   // triangle list
    std::vector<Part> parts;
    float min[3] = {0, 0, 0}, max[3] = {0, 0, 0};
};
bool ExtractMesh(const File& f, const Chunk* modl, Mesh& out, std::string& err);
bool ExportObj(const File& f, const Chunk* modl, const std::wstring& path, std::string& err);

// ---- sound banks (hashed chunks) ----------------------------------------------------------
struct SoundSample {
    uint32_t id = 0;
    uint32_t frequency = 0, size = 0, frames = 0, padding = 0;
    size_t fileOffset = 0;   // start of the encoded sample data in the file
};
struct SoundBank {
    uint32_t name = 0;
    uint32_t format = 0, channels = 1;
    std::vector<SoundSample> samples;
    std::vector<Prop> header;
};
const Chunk* SoundBankOf(const Chunk* c);
bool ParseSoundBank(const File& f, const Chunk* bank, SoundBank& out, std::string& err);
// Builds a playable PCM16 .wav (decodes Xbox ADPCM where needed).
bool MakeWav(const File& f, const SoundBank& bank, const SoundSample& s, std::vector<uint8_t>& wav, std::string& err);
std::string SoundFormatName(uint32_t fmt);

// ---- misc ------------------------------------------------------------------------------
std::string HexDump(const uint8_t* p, size_t n, size_t baseOffset, size_t maxBytes);
std::string Utf16ToUtf8(const uint16_t* s, size_t n);

} // namespace lvl
