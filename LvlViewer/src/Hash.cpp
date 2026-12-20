#include "Hash.h"
#include "Lvl.h"

#include <cstdio>
#include <fstream>

namespace lvl {

// Generated list of names whose hashes appear in the stock game data (ODF property names,
// effect/sky/sound parameters, sound bank keys, level names ...). See tools/README in docs.
static const char* const kBuiltinNames[] = {
#include "HashNames.inc"
};

HashDict::HashDict() {
    map_.reserve(8192);
    for (const char* n : kBuiltinNames) Add(n);
}

void HashDict::Add(const std::string& name) {
    if (name.empty()) return;
    map_.emplace(Fnv(name), name);   // first name wins (built-ins have the nicest spelling)
}

static bool IdentChar(uint8_t c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' ||
           c == '.' || c == '-';
}

void HashDict::AddIfPlausible(const char* s, size_t n) {
    if (n < 2 || n > 80) return;
    bool alpha = false;
    for (size_t i = 0; i < n; ++i) {
        uint8_t c = uint8_t(s[i]);
        if (!IdentChar(c) && c != ' ') return;
        alpha |= (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
    }
    if (!alpha) return;
    map_.emplace(Fnv(s, n), std::string(s, n));
}

const std::string* HashDict::Find(uint32_t h) const {
    auto it = map_.find(h);
    return it == map_.end() ? nullptr : &it->second;
}

int HashDict::LoadTextFile(const std::wstring& path) {
#ifdef _WIN32
    FILE* f = _wfopen(path.c_str(), L"rb");
#else
    FILE* f = std::fopen(std::string(path.begin(), path.end()).c_str(), "rb");
#endif
    if (!f) return -1;
    int added = 0;
    char line[512];
    while (std::fgets(line, sizeof line, f)) {
        std::string s(line);
        size_t c = s.find('#');
        if (c != std::string::npos) s.resize(c);
        while (!s.empty() && (s.back() == '\n' || s.back() == '\r' || s.back() == ' ' || s.back() == '\t')) s.pop_back();
        size_t b = 0;
        while (b < s.size() && (s[b] == ' ' || s[b] == '\t')) ++b;
        s = s.substr(b);
        if (s.empty()) continue;
        map_[Fnv(s)] = s;   // user names override built-ins
        ++added;
    }
    std::fclose(f);
    return added;
}

void HashDict::Harvest(const File& file) {
    const auto& d = file.Bytes();
    size_t n = d.size();
    size_t i = 0;
    while (i < n) {
        if (!IdentChar(d[i])) { ++i; continue; }
        size_t s = i;
        while (i < n && (IdentChar(d[i]) || d[i] == ' ')) ++i;
        // only zero-terminated strings that start after a non-identifier byte
        if (i < n && d[i] == 0 && (s == 0 || !IdentChar(d[s - 1]))) {
            const char* p = reinterpret_cast<const char*>(&d[s]);
            AddIfPlausible(p, i - s);
            // Lua/ODF strings like "rep_inf_trooper.odf" or "ifs.main.title": also add the stem
            for (size_t k = i; k > s; --k)
                if (d[k - 1] == '.') { AddIfPlausible(p, k - 1 - s); break; }
        }
        ++i;
    }
}

HashDict& Dict() {
    static HashDict d;
    return d;
}

std::string HashName(uint32_t h) {
    if (const std::string* s = Dict().Find(h)) return *s;
    char b[16];
    std::snprintf(b, sizeof b, "0x%08x", h);
    return b;
}

std::string HashNameAndValue(uint32_t h) {
    char b[16];
    std::snprintf(b, sizeof b, "0x%08x", h);
    if (const std::string* s = Dict().Find(h)) return *s + " (" + b + ")";
    return b;
}

} // namespace lvl
