#include "Texture.h"
#include "Lvl.h"

#include <cstdio>
#include <cstring>

namespace lvl {

enum : uint32_t {
    FMT_R8G8B8 = 20, FMT_A8R8G8B8 = 21, FMT_X8R8G8B8 = 22, FMT_R5G6B5 = 23, FMT_X1R5G5B5 = 24,
    FMT_A1R5G5B5 = 25, FMT_A4R4G4B4 = 26, FMT_A8 = 28, FMT_P8 = 41, FMT_L8 = 50, FMT_A8L8 = 51,
    FMT_A4L4 = 52, FMT_V8U8 = 60, FMT_Q8W8V8U8 = 63,
};
static constexpr uint32_t FMT_DXT1 = FourCC("DXT1"), FMT_DXT2 = FourCC("DXT2"), FMT_DXT3 = FourCC("DXT3"),
                          FMT_DXT4 = FourCC("DXT4"), FMT_DXT5 = FourCC("DXT5");

std::string D3DFormatName(uint32_t f) {
    switch (f) {
    case FMT_R8G8B8: return "R8G8B8";
    case FMT_A8R8G8B8: return "A8R8G8B8";
    case FMT_X8R8G8B8: return "X8R8G8B8";
    case FMT_R5G6B5: return "R5G6B5";
    case FMT_X1R5G5B5: return "X1R5G5B5";
    case FMT_A1R5G5B5: return "A1R5G5B5";
    case FMT_A4R4G4B4: return "A4R4G4B4";
    case FMT_A8: return "A8";
    case FMT_P8: return "P8";
    case FMT_L8: return "L8";
    case FMT_A8L8: return "A8L8";
    case FMT_A4L4: return "A4L4";
    case FMT_V8U8: return "V8U8 (bump)";
    case FMT_Q8W8V8U8: return "Q8W8V8U8";
    default: break;
    }
    if (IsPrintableId(f)) return std::string(reinterpret_cast<const char*>(&f), 4);
    char b[32];
    std::snprintf(b, sizeof b, "D3DFMT %u", f);
    return b;
}

static int Bpp(uint32_t f) {
    switch (f) {
    case FMT_A8R8G8B8: case FMT_X8R8G8B8: case FMT_Q8W8V8U8: return 32;
    case FMT_R8G8B8: return 24;
    case FMT_R5G6B5: case FMT_X1R5G5B5: case FMT_A1R5G5B5: case FMT_A4R4G4B4: case FMT_A8L8: case FMT_V8U8: return 16;
    case FMT_A8: case FMT_P8: case FMT_L8: case FMT_A4L4: return 8;
    default: return 0;
    }
}

int BytesPerPixel(uint32_t f) { return Bpp(f) / 8; }

uint32_t XboxToPcFormat(uint32_t x, bool& swizzled) {
    swizzled = true;
    switch (x) {
    case 0x00: case 0x01: return FMT_L8;          // L8, AL8 (alpha = luminance)
    case 0x02: return FMT_A1R5G5B5;
    case 0x03: return FMT_X1R5G5B5;
    case 0x04: return FMT_A4R4G4B4;
    case 0x05: return FMT_R5G6B5;
    case 0x06: return FMT_A8R8G8B8;
    case 0x07: return FMT_X8R8G8B8;
    case 0x19: return FMT_A8;
    case 0x1A: return FMT_A8L8;
    case 0x28: return FMT_V8U8;
    case 0x3A: return FMT_Q8W8V8U8;
    default: break;
    }
    swizzled = false;
    switch (x) {
    case 0x0C: return FMT_DXT1;
    case 0x0E: return FMT_DXT3;                   // Xbox DXT2/DXT3
    case 0x0F: return FMT_DXT5;                   // Xbox DXT4/DXT5
    case 0x10: return FMT_A1R5G5B5;               // LIN_ (linear) variants
    case 0x11: return FMT_R5G6B5;
    case 0x12: return FMT_A8R8G8B8;
    case 0x13: case 0x1B: return FMT_L8;
    case 0x1C: return FMT_X1R5G5B5;
    case 0x1D: return FMT_A4R4G4B4;
    case 0x1E: return FMT_X8R8G8B8;
    case 0x1F: return FMT_A8;
    case 0x20: return FMT_A8L8;
    default: return 0;
    }
}

std::string XboxFormatName(uint32_t x) {
    bool sw;
    uint32_t pc = XboxToPcFormat(x, sw);
    char b[48];
    if (!pc) { std::snprintf(b, sizeof b, "Xbox format 0x%02X", x); return b; }
    return D3DFormatName(pc) + (sw ? " (Xbox, swizzled)" : " (Xbox)");
}

void Unswizzle(const uint8_t* src, uint8_t* dst, int w, int h, int bpp) {
    // Xbox swizzle: the bits of x and y are interleaved (x first) while both still have bits left
    uint32_t mx = 0, my = 0;
    for (uint32_t i = 1, bit = 1; i < uint32_t(w) || i < uint32_t(h); i <<= 1) {
        if (i < uint32_t(w)) { mx |= bit; bit <<= 1; }
        if (i < uint32_t(h)) { my |= bit; bit <<= 1; }
    }
    auto spread = [](uint32_t v, uint32_t mask) {
        uint32_t r = 0;
        for (uint32_t m = mask; m && v; m &= m - 1, v >>= 1)
            if (v & 1) r |= m & ~(m - 1);
        return r;
    };
    for (int y = 0; y < h; ++y) {
        uint32_t oy = spread(uint32_t(y), my);
        for (int x = 0; x < w; ++x)
            std::memcpy(dst + (size_t(y) * w + x) * bpp, src + size_t(spread(uint32_t(x), mx) | oy) * bpp, size_t(bpp));
    }
}

size_t SurfaceSize(uint32_t f, int w, int h) {
    if (f == FMT_DXT1) return size_t((w + 3) / 4) * ((h + 3) / 4) * 8;
    if (f == FMT_DXT2 || f == FMT_DXT3 || f == FMT_DXT4 || f == FMT_DXT5) return size_t((w + 3) / 4) * ((h + 3) / 4) * 16;
    return size_t(w) * h * Bpp(f) / 8;
}

static inline uint32_t Argb(uint32_t a, uint32_t r, uint32_t g, uint32_t b) { return (a << 24) | (r << 16) | (g << 8) | b; }
static inline uint32_t X5(uint32_t v) { return (v << 3) | (v >> 2); }
static inline uint32_t X6(uint32_t v) { return (v << 2) | (v >> 4); }
static inline uint32_t X4(uint32_t v) { return v * 17; }

static void Rgb565(uint16_t c, uint32_t& r, uint32_t& g, uint32_t& b) {
    r = X5((c >> 11) & 31); g = X6((c >> 5) & 63); b = X5(c & 31);
}

static void DecodeColorBlock(const uint8_t* p, uint32_t out[16], bool dxt1) {
    uint16_t c0, c1;
    std::memcpy(&c0, p, 2);
    std::memcpy(&c1, p + 2, 2);
    uint32_t r[4], g[4], b[4], a[4] = {255, 255, 255, 255};
    Rgb565(c0, r[0], g[0], b[0]);
    Rgb565(c1, r[1], g[1], b[1]);
    if (!dxt1 || c0 > c1) {
        r[2] = (2 * r[0] + r[1]) / 3; g[2] = (2 * g[0] + g[1]) / 3; b[2] = (2 * b[0] + b[1]) / 3;
        r[3] = (r[0] + 2 * r[1]) / 3; g[3] = (g[0] + 2 * g[1]) / 3; b[3] = (b[0] + 2 * b[1]) / 3;
    } else {
        r[2] = (r[0] + r[1]) / 2; g[2] = (g[0] + g[1]) / 2; b[2] = (b[0] + b[1]) / 2;
        r[3] = g[3] = b[3] = 0; a[3] = 0;
    }
    uint32_t bits;
    std::memcpy(&bits, p + 4, 4);
    for (int i = 0; i < 16; ++i) {
        uint32_t k = (bits >> (2 * i)) & 3;
        out[i] = Argb(a[k], r[k], g[k], b[k]);
    }
}

bool DecodeSurface(uint32_t f, int w, int h, const uint8_t* d, size_t n, Image& img, std::string& err) {
    if (w <= 0 || h <= 0 || w > 16384 || h > 16384) { err = "bad size"; return false; }
    size_t need = SurfaceSize(f, w, h);
    if (!need) { err = "format " + D3DFormatName(f) + " is not supported for preview"; return false; }
    if (n < need) { err = "surface data too small (" + std::to_string(n) + " < " + std::to_string(need) + ")"; return false; }
    img.width = w;
    img.height = h;
    img.pixels.assign(size_t(w) * h, 0);
    img.hasAlpha = false;
    auto put = [&](int x, int y, uint32_t c) { if (x < w && y < h) img.pixels[size_t(y) * w + x] = c; };

    if (f == FMT_DXT1 || f == FMT_DXT2 || f == FMT_DXT3 || f == FMT_DXT4 || f == FMT_DXT5) {
        bool dxt1 = f == FMT_DXT1;
        int bw = (w + 3) / 4, bh = (h + 3) / 4;
        const uint8_t* p = d;
        img.hasAlpha = !dxt1;
        for (int by = 0; by < bh; ++by)
            for (int bx = 0; bx < bw; ++bx) {
                uint32_t px[16];
                uint8_t alpha[16];
                if (dxt1) {
                    DecodeColorBlock(p, px, true);
                    for (int i = 0; i < 16; ++i) {
                        alpha[i] = uint8_t(px[i] >> 24);
                        if (alpha[i] == 0) img.hasAlpha = true;
                    }
                    p += 8;
                } else if (f == FMT_DXT2 || f == FMT_DXT3) {
                    for (int i = 0; i < 16; ++i) alpha[i] = uint8_t(X4((p[i / 2] >> ((i & 1) * 4)) & 15));
                    DecodeColorBlock(p + 8, px, false);
                    p += 16;
                } else {
                    uint8_t a0 = p[0], a1 = p[1];
                    uint8_t pal[8] = {a0, a1};
                    if (a0 > a1) for (int i = 1; i < 7; ++i) pal[i + 1] = uint8_t(((7 - i) * a0 + i * a1) / 7);
                    else { for (int i = 1; i < 5; ++i) pal[i + 1] = uint8_t(((5 - i) * a0 + i * a1) / 5); pal[6] = 0; pal[7] = 255; }
                    uint64_t bits = 0;
                    for (int i = 0; i < 6; ++i) bits |= uint64_t(p[2 + i]) << (8 * i);
                    for (int i = 0; i < 16; ++i) alpha[i] = pal[(bits >> (3 * i)) & 7];
                    DecodeColorBlock(p + 8, px, false);
                    p += 16;
                }
                for (int i = 0; i < 16; ++i)
                    put(bx * 4 + (i & 3), by * 4 + (i >> 2), (px[i] & 0x00ffffffu) | (uint32_t(alpha[i]) << 24));
            }
        return true;
    }

    const uint8_t* p = d;
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            uint32_t c = 0;
            switch (f) {
            case FMT_A8R8G8B8: std::memcpy(&c, p, 4); p += 4; img.hasAlpha = true; break;
            case FMT_X8R8G8B8: std::memcpy(&c, p, 4); c |= 0xff000000u; p += 4; break;
            case FMT_Q8W8V8U8: c = Argb(p[3], p[2] ^ 0x80, p[1] ^ 0x80, p[0] ^ 0x80); p += 4; break;
            case FMT_R8G8B8: c = Argb(255, p[2], p[1], p[0]); p += 3; break;
            case FMT_R5G6B5: { uint16_t v; std::memcpy(&v, p, 2); p += 2; uint32_t r, g, b; Rgb565(v, r, g, b); c = Argb(255, r, g, b); break; }
            case FMT_X1R5G5B5:
            case FMT_A1R5G5B5: {
                uint16_t v; std::memcpy(&v, p, 2); p += 2;
                uint32_t a = f == FMT_A1R5G5B5 ? ((v & 0x8000) ? 255 : 0) : 255;
                if (a == 0) img.hasAlpha = true;
                c = Argb(a, X5((v >> 10) & 31), X5((v >> 5) & 31), X5(v & 31));
                break;
            }
            case FMT_A4R4G4B4: {
                uint16_t v; std::memcpy(&v, p, 2); p += 2;
                c = Argb(X4(v >> 12), X4((v >> 8) & 15), X4((v >> 4) & 15), X4(v & 15));
                img.hasAlpha = true;
                break;
            }
            case FMT_A8: c = Argb(p[0], 255, 255, 255); p += 1; img.hasAlpha = true; break;
            case FMT_P8:
            case FMT_L8: c = Argb(255, p[0], p[0], p[0]); p += 1; break;
            case FMT_A4L4: { uint32_t l = X4(p[0] & 15); c = Argb(X4(p[0] >> 4), l, l, l); p += 1; img.hasAlpha = true; break; }
            case FMT_A8L8: c = Argb(p[1], p[0], p[0], p[0]); p += 2; img.hasAlpha = true; break;
            case FMT_V8U8: c = Argb(255, p[0] ^ 0x80, p[1] ^ 0x80, 255); p += 2; break;
            default: break;
            }
            img.pixels[size_t(y) * w + x] = c;
        }
    return true;
}

static FILE* OpenW(const std::wstring& path) {
#ifdef _WIN32
    return _wfopen(path.c_str(), L"wb");
#else
    return std::fopen(std::string(path.begin(), path.end()).c_str(), "wb");
#endif
}

bool WriteTga(const std::wstring& path, const Image& img) {
    FILE* f = OpenW(path);
    if (!f) return false;
    uint8_t hdr[18] = {};
    hdr[2] = 2;   // uncompressed true colour
    hdr[12] = uint8_t(img.width); hdr[13] = uint8_t(img.width >> 8);
    hdr[14] = uint8_t(img.height); hdr[15] = uint8_t(img.height >> 8);
    hdr[16] = 32;
    hdr[17] = 0x28;   // 8 alpha bits, top-left origin
    std::fwrite(hdr, 1, 18, f);
    std::fwrite(img.pixels.data(), 4, img.pixels.size(), f);
    bool ok = !std::ferror(f);
    std::fclose(f);
    return ok;
}

bool WriteDds(const std::wstring& path, uint32_t fmt, int w, int h, int mips, int faces,
              const std::vector<std::pair<const uint8_t*, size_t>>& levels) {
    FILE* f = OpenW(path);
    if (!f) return false;
    uint32_t hdr[32] = {};
    hdr[0] = FourCC("DDS ");
    hdr[1] = 124;
    hdr[2] = 0x1 | 0x2 | 0x4 | 0x1000 | (mips > 1 ? 0x20000 : 0);   // caps|height|width|pixelformat|mipcount
    hdr[3] = uint32_t(h);
    hdr[4] = uint32_t(w);
    hdr[7] = uint32_t(mips);
    uint32_t* pf = &hdr[19];
    pf[0] = 32;
    bool compressed = IsPrintableId(fmt);
    if (compressed) {
        pf[1] = 0x4;   // DDPF_FOURCC
        pf[2] = fmt;
        hdr[2] |= 0x80000;   // linear size
        hdr[5] = uint32_t(SurfaceSize(fmt, w, h));
    } else {
        hdr[2] |= 0x8;   // pitch
        hdr[5] = uint32_t(SurfaceSize(fmt, w, 1));
        uint32_t bits = 0, r = 0, g = 0, b = 0, a = 0, flags = 0x40;   // DDPF_RGB
        switch (fmt) {
        case FMT_A8R8G8B8: bits = 32; r = 0xff0000; g = 0xff00; b = 0xff; a = 0xff000000; flags |= 1; break;
        case FMT_X8R8G8B8: bits = 32; r = 0xff0000; g = 0xff00; b = 0xff; break;
        case FMT_R8G8B8: bits = 24; r = 0xff0000; g = 0xff00; b = 0xff; break;
        case FMT_R5G6B5: bits = 16; r = 0xf800; g = 0x7e0; b = 0x1f; break;
        case FMT_X1R5G5B5: bits = 16; r = 0x7c00; g = 0x3e0; b = 0x1f; break;
        case FMT_A1R5G5B5: bits = 16; r = 0x7c00; g = 0x3e0; b = 0x1f; a = 0x8000; flags |= 1; break;
        case FMT_A4R4G4B4: bits = 16; r = 0xf00; g = 0xf0; b = 0xf; a = 0xf000; flags |= 1; break;
        case FMT_L8: bits = 8; r = 0xff; flags = 0x20000; break;                          // DDPF_LUMINANCE
        case FMT_A8L8: bits = 16; r = 0xff; a = 0xff00; flags = 0x20000 | 1; break;
        case FMT_A4L4: bits = 8; r = 0xf; a = 0xf0; flags = 0x20000 | 1; break;
        case FMT_A8: bits = 8; a = 0xff; flags = 0x2; break;                               // DDPF_ALPHA
        case FMT_V8U8: bits = 16; r = 0xff; g = 0xff00; flags = 0x80000; break;            // DDPF_BUMPDUDV
        case FMT_Q8W8V8U8: bits = 32; r = 0xff; g = 0xff00; b = 0xff0000; a = 0xff000000; flags = 0x80000; break;
        default: std::fclose(f); return false;
        }
        pf[1] = flags; pf[3] = bits; pf[4] = r; pf[5] = g; pf[6] = b; pf[7] = a;
    }
    hdr[27] = 0x1000 | (mips > 1 ? 0x400008 : 0) | (faces > 1 ? 0x8 : 0);   // caps
    if (faces == 6) hdr[28] = 0x200 | 0xfc00;                                // cubemap, all faces
    std::fwrite(hdr, 4, 32, f);
    for (auto& l : levels) std::fwrite(l.first, 1, l.second, f);
    bool ok = !std::ferror(f);
    std::fclose(f);
    return ok;
}

} // namespace lvl
