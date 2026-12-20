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
    const Chunk* fmt = nullptr;   // FMT_ chunk
    uint32_t format = 0;
    int width = 0, height = 0, depth = 0, mips = 0, type = 0;   // type: 1 = 2D, 2 = cube, 3 = volume
};
const Chunk* EnclosingOf(const Chunk* c, uint32_t fourcc);   // nearest ancestor (or self) with that id
std::vector<TexLevel> TextureFormats(const File& f, const Chunk* tex);
// Decodes the surface that best matches the selection: a LVL_ (mip) selection shows that mip,
// anything else inside a tex_ shows mip 0 of the first format.
bool DecodeTextureFor(const File& f, const Chunk* sel, Image& out, std::string& desc, std::string& err);
bool ExportTextureDds(const File& f, const Chunk* tex, const std::wstring& path, std::string& err);

// ---- models -----------------------------------------------------------------------------
struct Mesh {
    struct Part { std::string texture, bone; uint32_t firstIndex = 0, indexCount = 0; };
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
