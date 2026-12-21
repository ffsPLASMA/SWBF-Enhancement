#include "Lvl.h"

#include <algorithm>
#include <cstdio>
#include <fstream>
#include <iterator>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

namespace lvl {

static constexpr uint32_t kHashData = 0xd872e2a5;   // FNV("Data"): raw sample data in sound banks
static constexpr uint32_t kHashInfo = 0x0fb40705;   // FNV("Info"): sound bank header

bool IsPrintableId(uint32_t id) {
    // FNV hashes whose four bytes happen to be printable
    if (id == 0x5e262256) return false;   // SoundBankList ("V\"&^", Xbox map files)
    for (int i = 0; i < 4; ++i) {
        uint8_t c = uint8_t(id >> (i * 8));
        if (c < 0x20 || c > 0x7e) return false;
    }
    return true;
}

static bool IsStrictId(uint32_t id) {
    for (int i = 0; i < 4; ++i) {
        uint8_t c = uint8_t(id >> (i * 8));
        bool ok = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_';
        if (!ok) return false;
    }
    return true;
}

std::string FormatSize(uint64_t b) {
    char buf[64];
    if (b < 1024) std::snprintf(buf, sizeof buf, "%llu B", (unsigned long long)b);
    else if (b < 1024 * 1024) std::snprintf(buf, sizeof buf, "%.1f KB", b / 1024.0);
    else std::snprintf(buf, sizeof buf, "%.2f MB", b / (1024.0 * 1024.0));
    return buf;
}

std::string Chunk::IdString() const {
    if (textId) return std::string(reinterpret_cast<const char*>(&id), 4);
    char buf[16];
    std::snprintf(buf, sizeof buf, "#%08x", id);
    return buf;
}

std::string Chunk::Path() const {
    std::string p = IdString();
    for (auto* c = parent; c; c = c->parent) p = c->IdString() + "/" + p;
    return p;
}

const Chunk* Chunk::Child(uint32_t fourcc, int nth) const {
    for (auto& c : children)
        if (c->id == fourcc && nth-- == 0) return c.get();
    return nullptr;
}

int Chunk::CountChildren(uint32_t fourcc) const {
    int n = 0;
    for (auto& c : children) n += c->id == fourcc;
    return n;
}

std::string Reader::CStr() {
    std::string s;
    while (pos_ < n_) {
        char c = char(b_[pos_++]);
        if (!c) return s;
        s.push_back(c);
    }
    return s;
}

std::string Reader::FixedStr(size_t len) {
    if (Left() < len) { ok_ = false; len = Left(); }
    std::string s(reinterpret_cast<const char*>(b_ + pos_), len);
    pos_ += len;
    size_t z = s.find('\0');
    if (z != std::string::npos) s.resize(z);
    return s;
}

bool File::Load(const std::wstring& path, std::string& error) {
    std::vector<uint8_t> bytes;
#ifdef _WIN32
    HANDLE h = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                           OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
    if (h == INVALID_HANDLE_VALUE) { error = "Cannot open file (error " + std::to_string(GetLastError()) + ")"; return false; }
    LARGE_INTEGER sz{};
    GetFileSizeEx(h, &sz);
    if (sz.QuadPart > 0x7fffffff) { CloseHandle(h); error = "File is larger than 2 GB"; return false; }
    bytes.resize(size_t(sz.QuadPart));
    size_t done = 0;
    while (done < bytes.size()) {
        DWORD got = 0;
        DWORD want = DWORD(std::min<size_t>(bytes.size() - done, 64u << 20));
        if (!ReadFile(h, bytes.data() + done, want, &got, nullptr) || got == 0) break;
        done += got;
    }
    CloseHandle(h);
    if (done != bytes.size()) { error = "Read error"; return false; }
#else
    std::ifstream f(std::string(path.begin(), path.end()), std::ios::binary);
    if (!f) { error = "Cannot open file"; return false; }
    bytes.assign(std::istreambuf_iterator<char>(f), {});
#endif
    path_ = path;
    return LoadMemory(std::move(bytes), error);
}

bool File::LoadMemory(std::vector<uint8_t> bytes, std::string& error) {
    data_ = std::move(bytes);
    root_.reset();
    count_ = 0;
    warnings_.clear();
    if (data_.size() < 8) { error = "File too small to be a .lvl (" + std::to_string(data_.size()) + " bytes)"; return false; }

    root_ = std::make_unique<Chunk>();
    Chunk& r = *root_;
    std::memcpy(&r.id, data_.data(), 4);
    std::memcpy(&r.size, data_.data() + 4, 4);
    r.offset = 0;
    r.dataOffset = 8;
    r.textId = IsPrintableId(r.id);
    if (r.id != FourCC("ucfb")) warnings_.push_back("File does not start with 'ucfb'; trying to read it as a chunk list anyway.");
    size_t end = 8 + size_t(r.size);
    if (end > data_.size()) {
        warnings_.push_back("Root chunk size (" + std::to_string(r.size) + ") is larger than the file; truncated.");
        end = data_.size();
    }
    r.dataSize = end - 8;
    count_ = 1;
    ParseChildren(&r, 8, end, 1);
    if (end < data_.size() && data_.size() - end > 3)
        warnings_.push_back(std::to_string(data_.size() - end) + " bytes after the root chunk.");
    return true;
}

// True when [start,end) is exactly a sequence of chunks.
bool File::LooksLikeChunkList(size_t start, size_t end, bool allowHashIds) const {
    if (end - start < 8) return false;
    size_t off = start;
    int n = 0;
    while (off + 8 <= end) {
        uint32_t id, sz;
        std::memcpy(&id, &data_[off], 4);
        std::memcpy(&sz, &data_[off + 4], 4);
        if (!allowHashIds && !IsStrictId(id)) return false;
        if (allowHashIds && n == 0 && !IsStrictId(id) && sz == 0) return false;
        if (size_t(sz) > end - off - 8) return false;
        off += 8 + size_t(sz);
        off = (off + 3) & ~size_t(3);
        ++n;
    }
    return n > 0 && off >= end && off - end <= 3;
}

bool File::ShouldDescend(const Chunk* c) const {
    if (c->dataSize < 8) return false;
    if (!c->textId || (c->parent && !c->parent->textId)) {
        // Sound banks / stream lists: hashed ids ("Stream" hashes to the printable "emo_").
        // "Info" and "Data" are leaves.
        if (c->id == kHashData || c->id == kHashInfo) return false;
        return LooksLikeChunkList(c->dataOffset, c->dataOffset + c->dataSize, true);
    }
    static const uint32_t leaves[] = {
        FourCC("NAME"), FourCC("BODY"), FourCC("DATA"), FourCC("VBUF"), FourCC("IBUF"), FourCC("XFRM"),
        FourCC("PROP"), FourCC("TYPE"), FourCC("BASE"), FourCC("PNTS"), FourCC("HGT8"), FourCC("PS__"),
        FourCC("VS__"), FourCC("PVS_"), FourCC("PPS_"), FourCC("SKIN"), FourCC("BMAP"), FourCC("VDAT"),
        FourCC("TNAM"), FourCC("BNAM"), FourCC("LEAF"), FourCC("POSI"), FourCC("SPHR"), FourCC("PRNT"),
        FourCC("ARCS"), FourCC("FBOD"), FourCC("LTEX"), FourCC("DTEX"), FourCC("LUMI"), FourCC("FOLG"),
    };
    for (uint32_t l : leaves)
        if (c->id == l) return false;
    // plan/NODE and coll/TREE/NODE are raw data, modl/NODE is a string.
    if (c->id == FourCC("NODE")) return false;
    bool parentIsRoot = c->parent && (c->parent->id == FourCC("ucfb") || c->parent->id == FourCC("lvl_"));
    return LooksLikeChunkList(c->dataOffset, c->dataOffset + c->dataSize, parentIsRoot);
}

void File::ParseChildren(Chunk* parent, size_t start, size_t end, int depth) {
    if (depth > 64) return;
    bool parentIsContainer = parent->id == FourCC("ucfb") || parent->id == FourCC("lvl_");
    size_t off = start;
    while (off + 8 <= end) {
        auto c = std::make_unique<Chunk>();
        std::memcpy(&c->id, &data_[off], 4);
        std::memcpy(&c->size, &data_[off + 4], 4);
        c->offset = off;
        c->parent = parent;
        c->textId = IsPrintableId(c->id);
        size_t bodyEnd = off + 8 + size_t(c->size);
        if (bodyEnd > end) {
            warnings_.push_back("Chunk '" + c->IdString() + "' at 0x" + [&] { char b[16]; std::snprintf(b, 16, "%zx", off); return std::string(b); }() +
                                " overruns its parent (" + parent->Path() + "); truncated.");
            bodyEnd = end;
        }
        c->dataOffset = off + 8;
        if (c->id == FourCC("lvl_") && c->size >= 8) c->dataOffset += 8;   // name hash + inner size
        c->dataSize = bodyEnd > c->dataOffset ? bodyEnd - c->dataOffset : 0;
        ++count_;
        Chunk* raw = c.get();
        parent->children.push_back(std::move(c));
        if (raw->id == FourCC("lvl_") || (parentIsContainer && raw->id == FourCC("ucfb")) || ShouldDescend(raw))
            ParseChildren(raw, raw->dataOffset, raw->dataOffset + raw->dataSize, depth + 1);
        off = (bodyEnd + 3) & ~size_t(3);
    }
}

std::string File::StringOf(const Chunk* c) const {
    if (!c) return {};
    Reader r = Body(c);
    return r.CStr();
}

std::string File::NameOf(const Chunk* c) const {
    if (!c) return {};
    switch (c->id) {
    case FourCC("entc"): case FourCC("ordc"): case FourCC("wpnc"): case FourCC("expc"):
        return StringOf(c->Child(FourCC("TYPE")));
    case FourCC("skel"): case FourCC("prim"): {
        // INFO starts with the name
        return StringOf(c->Child(FourCC("INFO")));
    }
    case FourCC("inst"): case FourCC("regn"): case FourCC("Hint"): case FourCC("BARR"): {
        const Chunk* info = c->Child(FourCC("INFO"));
        if (info) {
            std::string n = StringOf(info->Child(FourCC("NAME")));
            std::string t = StringOf(info->Child(FourCC("TYPE")));
            if (c->id == FourCC("Hint")) t.clear();   // Hint TYPE is a binary int
            if (!n.empty() && !t.empty()) return n + " : " + t;
            return !n.empty() ? n : t;
        }
        return {};
    }
    default:
        break;
    }
    const Chunk* n = c->Child(FourCC("NAME"));
    if (n && n->dataSize > 0) {
        Reader r = Body(n);
        std::string s = r.CStr();
        bool printable = !s.empty();
        for (unsigned char ch : s)
            if (ch < 0x20 || ch > 0x7e) { printable = false; break; }
        if (printable) return s;
        if (n->dataSize == 4) {   // hashed name (fx__, sky_ ...)
            uint32_t h;
            std::memcpy(&h, BodyPtr(n), 4);
            char b[16];
            std::snprintf(b, sizeof b, "#%08x", h);
            return b;
        }
    }
    return {};
}

} // namespace lvl
