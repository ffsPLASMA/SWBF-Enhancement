// Hash.h - FNV-1a (lower-cased) hashes used all over munged SWBF data, plus a reverse dictionary.
#pragma once
#include <cstdint>
#include <string>
#include <unordered_map>

namespace lvl {

class File;

// The engine hashes names case-insensitively: every byte is OR'ed with 0x20 before FNV-1a.
inline uint32_t Fnv(const char* s, size_t n) {
    uint32_t h = 0x811c9dc5u;
    for (size_t i = 0; i < n; ++i) {
        h ^= uint8_t(s[i]) | 0x20u;
        h *= 0x01000193u;
    }
    return h;
}
inline uint32_t Fnv(const std::string& s) { return Fnv(s.data(), s.size()); }

class HashDict {
public:
    HashDict();                                    // loads the built-in names
    void Add(const std::string& name);
    void AddIfPlausible(const char* s, size_t n);  // used when harvesting strings from files
    const std::string* Find(uint32_t h) const;
    size_t Size() const { return map_.size(); }

    // Text file with one name per line ('#' starts a comment). Returns names added, -1 on error.
    int LoadTextFile(const std::wstring& path);
    // Adds every zero-terminated identifier-like string found in the file (class names, model
    // names, Lua string constants ...) so that hashes referring to them resolve.
    void Harvest(const File& f);

private:
    std::unordered_map<uint32_t, std::string> map_;
};

HashDict& Dict();

// "GeometryName" if known, else "0x1234abcd".
std::string HashName(uint32_t h);
// "GeometryName (0x1234abcd)" if known, else "0x1234abcd".
std::string HashNameAndValue(uint32_t h);

} // namespace lvl
