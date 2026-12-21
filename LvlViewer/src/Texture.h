// Texture.h - decoding of the D3D9 texture formats stored in tex_ chunks.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace lvl {

struct Image {
    int width = 0, height = 0;
    std::vector<uint32_t> pixels;   // 0xAARRGGBB (BGRA in memory), top row first
    bool hasAlpha = false;
};

std::string D3DFormatName(uint32_t fmt);
// Bytes needed for one w x h surface (0 if the format is unknown).
size_t SurfaceSize(uint32_t fmt, int w, int h);
bool DecodeSurface(uint32_t fmt, int w, int h, const uint8_t* data, size_t size, Image& out, std::string& err);

// Xbox textures (tex_ with INFO + one BODY, no FMT_): Xbox D3DFORMAT codes. Maps one to the PC
// format with the same memory layout (0 if unknown); swizzled = stored in Morton order.
uint32_t XboxToPcFormat(uint32_t xboxFmt, bool& swizzled);
std::string XboxFormatName(uint32_t xboxFmt);
// Reorders a swizzled (Morton order) w x h surface of bytesPerPixel into linear rows.
void Unswizzle(const uint8_t* src, uint8_t* dst, int w, int h, int bytesPerPixel);
int BytesPerPixel(uint32_t fmt);   // 0 for block-compressed / unknown formats

bool WriteTga(const std::wstring& path, const Image& img);
// levels: mip data in order (for cube maps: face0 mips, face1 mips ...)
bool WriteDds(const std::wstring& path, uint32_t fmt, int w, int h, int mips, int faces,
              const std::vector<std::pair<const uint8_t*, size_t>>& levels);

} // namespace lvl
