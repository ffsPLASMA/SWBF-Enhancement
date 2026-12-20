// lvldump - command-line companion of LvlViewer (also used to test the parser).
//   lvldump file.lvl              chunk tree with labels
//   lvldump -d file.lvl           tree + full metadata of every chunk
//   lvldump -u file.lvl ...       list hashes that are not in the dictionary (-U: ignore strings in the files)
//   lvldump -x file.lvl           decode every texture / model / sound / script (self test)
#include "../src/Decode.h"
#include "../src/Hash.h"
#include "../src/Lua4.h"

#include <cstdio>
#include <cstring>
#include <map>
#include <set>

using namespace lvl;

static void Tree(const File& f, const Chunk* c, int depth, bool full) {
    std::printf("%*s%s\n", depth * 2, "", ChunkLabel(f, c).c_str());
    if (full) {
        Details d = Describe(f, c);
        for (auto& p : d.props) std::printf("%*s  | %s: %s\n", depth * 2, "", p.key.c_str(), p.value.c_str());
        if (!d.text.empty()) {
            size_t n = 0, pos = 0;
            while (pos < d.text.size() && n < 12) {
                size_t e = d.text.find('\n', pos);
                if (e == std::string::npos) e = d.text.size();
                std::printf("%*s  > %s\n", depth * 2, "", d.text.substr(pos, e - pos).c_str());
                pos = e + 1;
                ++n;
            }
        }
    }
    for (auto& ch : c->children) Tree(f, ch.get(), depth + 1, full);
}

int main(int argc, char** argv) {
    char mode = 't';
    int first = 1;
    if (argc > 1 && argv[1][0] == '-') { mode = argv[1][1]; first = 2; }
    bool noHarvest = mode == 'U';   // -U: like -u but without names harvested from the files
    if (mode == 'U') mode = 'u';
    std::map<std::string, std::map<uint32_t, int>> unknown;
    int failures = 0;
    for (int a = first; a < argc; ++a) {
        File f;
        std::string err;
        std::string p = argv[a];
        if (!f.Load(std::wstring(p.begin(), p.end()), err)) { std::fprintf(stderr, "%s: %s\n", argv[a], err.c_str()); ++failures; continue; }
        if (!noHarvest) Dict().Harvest(f);
        for (auto& w : f.Warnings()) std::fprintf(stderr, "%s: warning: %s\n", argv[a], w.c_str());
        if (mode == 'w') {   // write the first samples of every bank as .wav (test)
            int n = 0;
            f.ForEach([&](const Chunk* c) {
                if (!c->IsSound() || SoundBankOf(c) != c) return;
                SoundBank b; std::string e;
                if (!ParseSoundBank(f, c, b, e)) return;
                for (size_t i = 0; i < b.samples.size() && i < 3; ++i) {
                    std::vector<uint8_t> wav;
                    if (!MakeWav(f, b, b.samples[i], wav, e)) continue;
                    std::string out = "/tmp/snd_" + std::to_string(n++) + ".wav";
                    FILE* o = std::fopen(out.c_str(), "wb");
                    std::fwrite(wav.data(), 1, wav.size(), o);
                    std::fclose(o);
                }
            });
            continue;
        }
        if (mode == 't' || mode == 'd') { Tree(f, f.Root(), 0, mode == 'd'); continue; }
        int tex = 0, texFail = 0, mdl = 0, mdlFail = 0, snd = 0, sndFail = 0, scr = 0, scrFail = 0, desc = 0;
        f.ForEach([&](const Chunk* c) {
            if (mode == 'x') {
                Details d = Describe(f, c);
                ++desc;
                (void)d;
                if (c->id == FourCC("tex_")) {
                    Image img; std::string ds, e;
                    ++tex;
                    if (!DecodeTextureFor(f, c, img, ds, e)) { ++texFail; std::fprintf(stderr, "  tex %s: %s\n", f.NameOf(c).c_str(), e.c_str()); }
                }
                if (c->id == FourCC("modl")) {
                    Mesh m; std::string e;
                    ++mdl;
                    if (!ExtractMesh(f, c, m, e)) { ++mdlFail; std::fprintf(stderr, "  modl %s: %s\n", f.NameOf(c).c_str(), e.c_str()); }
                }
                if (c->id == FourCC("scr_")) {
                    ++scr;
                    if (auto* b = c->Child(FourCC("BODY"))) {
                        auto li = ParseLua4(f.BodyPtr(b), b->dataSize);
                        if (!li.ok) { ++scrFail; std::fprintf(stderr, "  scr %s: %s\n", f.NameOf(c).c_str(), li.error.c_str()); }
                    }
                }
                if (c->IsSound() && SoundBankOf(c) == c) {
                    SoundBank b; std::string e;
                    ++snd;
                    if (!ParseSoundBank(f, c, b, e)) { ++sndFail; std::fprintf(stderr, "  snd: %s\n", e.c_str()); }
                    else if (!b.samples.empty()) {
                        std::vector<uint8_t> wav;
                        if (!MakeWav(f, b, b.samples[0], wav, e)) { ++sndFail; std::fprintf(stderr, "  snd: %s\n", e.c_str()); }
                    }
                }
            }
            if (mode == 'u') {
                auto note = [&](const char* k, uint32_t h) { if (!Dict().Find(h)) unknown[k][h]++; };
                const Chunk* p = c->parent;
                if (c->id == FourCC("PROP") && p && p->id != FourCC("path") && c->dataSize >= 4) note((p->IdString() + "PROP").c_str(), f.Body(c).U32());
                if (c->id == FourCC("DATA") && c->dataSize >= 5 && p && (p->id == FourCC("SCOP") || p->id == FourCC("fx__") || p->id == FourCC("sky_") || p->id == FourCC("snd_") || p->id == FourCC("mcfg") || p->id == FourCC("bnd_") || p->id == FourCC("load") || p->id == FourCC("prp_") || p->id == FourCC("lght")))
                    note("DATA", f.Body(c).U32());
                if (c->id == FourCC("lvl_")) note("lvl_", f.Body(c).U32() /*dummy*/ * 0 + *(const uint32_t*)(f.Bytes().data() + c->offset + 8));
                if (!c->textId) note("chunkid", c->id);
                if (c->id == FourCC("NAME") && c->dataSize == 4) note("NAME", f.Body(c).U32());
            }
        });
        if (mode == 'x')
            std::printf("%s: %zu chunks, %d described; textures %d (%d failed), models %d (%d failed), scripts %d (%d failed), sound banks %d (%d failed)\n",
                        argv[a], f.ChunkCount(), desc, tex, texFail, mdl, mdlFail, scr, scrFail, snd, sndFail);
    }
    if (mode == 'u')
        for (auto& [k, m] : unknown) {
            std::printf("== %s: %zu unknown\n", k.c_str(), m.size());
            for (auto& [h, n] : m) std::printf("%08x %d\n", h, n);
        }
    std::printf("dictionary size %zu\n", Dict().Size());
    return failures ? 1 : 0;
}
