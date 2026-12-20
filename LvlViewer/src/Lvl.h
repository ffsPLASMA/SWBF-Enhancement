// Lvl.h - reader for Star Wars Battlefront (2004) munged .lvl files ("ucfb" chunk containers).
//
// Every .lvl file is a tree of chunks:  [4-byte id][uint32 size][body ...][pad to 4 bytes]
// Most ids are 4 ASCII characters ("tex_", "modl", "NAME" ...). Sound banks use FNV-1a hashes
// as ids instead. A "lvl_" chunk (sub level, loaded with ReadDataFile("file.lvl;name")) has an
// 8-byte prefix (name hash + inner size) before its children.
#pragma once
#include <cstdint>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

namespace lvl {

constexpr uint32_t FourCC(const char (&s)[5]) {
    return uint32_t(uint8_t(s[0])) | (uint32_t(uint8_t(s[1])) << 8) |
           (uint32_t(uint8_t(s[2])) << 16) | (uint32_t(uint8_t(s[3])) << 24);
}

struct Chunk {
    uint32_t id = 0;
    uint32_t size = 0;        // size field from the header
    size_t offset = 0;        // file offset of the 8-byte header
    size_t dataOffset = 0;    // file offset of the body (after lvl_ prefix for lvl_ chunks)
    size_t dataSize = 0;      // bytes of body starting at dataOffset
    bool textId = true;       // id is 4 printable characters (false = hashed id)
    Chunk* parent = nullptr;
    std::vector<std::unique_ptr<Chunk>> children;

    bool Is(uint32_t fourcc) const { return id == fourcc; }
    // Part of a sound bank / stream list (hashed ids instead of 4-char ids).
    bool IsSound() const { return !textId || (parent && !parent->textId); }
    std::string IdString() const;               // "tex_" or "#5bb97f21"
    std::string Path() const;                   // "ucfb/lvl_/tex_/NAME"
    const Chunk* Child(uint32_t fourcc, int nth = 0) const;
    int CountChildren(uint32_t fourcc) const;
    int Depth() const { int d = 0; for (auto* p = parent; p; p = p->parent) ++d; return d; }
};

// Simple bounds-checked reader over a byte range.
class Reader {
public:
    Reader(const uint8_t* p, size_t n) : b_(p), n_(n) {}
    size_t Pos() const { return pos_; }
    size_t Size() const { return n_; }
    size_t Left() const { return pos_ <= n_ ? n_ - pos_ : 0; }
    bool Ok() const { return ok_; }
    void Seek(size_t p) { if (p > n_) { ok_ = false; pos_ = n_; } else pos_ = p; }
    void Skip(size_t k) { Seek(pos_ + k); }
    const uint8_t* Ptr() const { return b_ + pos_; }

    template <class T> T Get() {
        T v{};
        if (Left() < sizeof(T)) { ok_ = false; pos_ = n_; return v; }
        std::memcpy(&v, b_ + pos_, sizeof(T));
        pos_ += sizeof(T);
        return v;
    }
    uint8_t U8() { return Get<uint8_t>(); }
    uint16_t U16() { return Get<uint16_t>(); }
    int16_t I16() { return Get<int16_t>(); }
    uint32_t U32() { return Get<uint32_t>(); }
    int32_t I32() { return Get<int32_t>(); }
    float F32() { return Get<float>(); }
    std::string CStr();                        // zero-terminated string (stops at end of range)
    std::string FixedStr(size_t len);          // exactly len bytes, cut at first zero

private:
    const uint8_t* b_;
    size_t n_;
    size_t pos_ = 0;
    bool ok_ = true;
};

class File {
public:
    bool Load(const std::wstring& path, std::string& error);
    bool LoadMemory(std::vector<uint8_t> bytes, std::string& error);

    const std::wstring& FilePath() const { return path_; }
    const std::vector<uint8_t>& Bytes() const { return data_; }
    const Chunk* Root() const { return root_.get(); }
    size_t ChunkCount() const { return count_; }
    const std::vector<std::string>& Warnings() const { return warnings_; }

    Reader Body(const Chunk* c) const { return Reader(data_.data() + c->dataOffset, c->dataSize); }
    const uint8_t* BodyPtr(const Chunk* c) const { return data_.data() + c->dataOffset; }

    // Name of a chunk's NAME child (or other well-known name field), "" if none.
    std::string NameOf(const Chunk* c) const;
    std::string StringOf(const Chunk* c) const;      // body as zero-terminated string

    // Visit every chunk depth-first.
    template <class F> void ForEach(F&& f) const { if (root_) Visit(root_.get(), f); }

private:
    template <class F> static void Visit(const Chunk* c, F& f) {
        f(c);
        for (auto& ch : c->children) Visit(ch.get(), f);
    }
    void ParseChildren(Chunk* parent, size_t start, size_t end, int depth);
    bool LooksLikeChunkList(size_t start, size_t end, bool allowHashIds) const;
    bool ShouldDescend(const Chunk* c) const;

    std::wstring path_;
    std::vector<uint8_t> data_;
    std::unique_ptr<Chunk> root_;
    size_t count_ = 0;
    std::vector<std::string> warnings_;
};

bool IsPrintableId(uint32_t id);
std::string FormatSize(uint64_t bytes);

} // namespace lvl
