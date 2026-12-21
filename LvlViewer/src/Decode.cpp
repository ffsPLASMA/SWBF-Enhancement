#include "Decode.h"
#include "Hash.h"
#include "Lua4.h"

#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstring>
#include <cstdio>
#include <cstdlib>
#include <map>

namespace lvl {

namespace {

std::string Fmt(const char* f, ...) {
    char b[1024];
    va_list ap;
    va_start(ap, f);
    std::vsnprintf(b, sizeof b, f, ap);
    va_end(ap);
    return b;
}

std::string Hex32(uint32_t v) { return Fmt("0x%08x", v); }

std::string Float(float v) {
    if (std::isnan(v) || std::isinf(v)) return Fmt("%g", v);
    std::string s = Fmt("%.6g", v);
    return s;
}

std::string Vec3(const float* v) { return Float(v[0]) + ", " + Float(v[1]) + ", " + Float(v[2]); }

bool IsTextual(const std::string& s) {
    if (s.empty()) return false;
    for (unsigned char c : s)
        if ((c < 0x20 && c != '\t' && c != '\n' && c != '\r') || c >= 0x7f) return false;
    return true;
}

std::string Str(const File& f, const Chunk* c) { return c ? f.StringOf(c) : std::string(); }

// Reads all zero-terminated strings packed into a chunk body.
std::vector<std::string> StringList(const File& f, const Chunk* c) {
    std::vector<std::string> v;
    if (!c) return v;
    Reader r = f.Body(c);
    while (r.Left()) {
        std::string s = r.CStr();
        if (!s.empty() || r.Left()) v.push_back(s);
    }
    while (!v.empty() && v.back().empty()) v.pop_back();
    return v;
}

void ReadXfrm(const File& f, const Chunk* x, float m[12]) {
    std::fill(m, m + 12, 0.f);
    if (!x) return;
    Reader r = f.Body(x);
    for (int i = 0; i < 12 && r.Left() >= 4; ++i) m[i] = r.F32();
}

// Rotation part of an XFRM as yaw/pitch/roll in degrees (approximate, for display only).
std::string XfrmText(const float m[12]) {
    const float kDeg = 57.2957795f;
    float yaw = std::atan2(m[6], m[8]) * kDeg;   // forward vector = third row
    float pitch = std::asin(std::max(-1.f, std::min(1.f, -m[7]))) * kDeg;
    return "pos (" + Vec3(m + 9) + ")  yaw " + Fmt("%.1f", yaw) + "  pitch " + Fmt("%.1f", pitch);
}

const char* PrimitiveType(uint32_t t) {
    switch (t) {
    case 0: return "sphere";
    case 1: return "ellipsoid?";
    case 2: return "cylinder";
    case 3: return "mesh?";
    case 4: return "box";
    default: return "?";
    }
}

const char* D3DPrimitive(uint32_t t) {
    switch (t) {
    case 1: return "point list";
    case 2: return "line list";
    case 3: return "line strip";
    case 4: return "triangle list";
    case 5: return "triangle strip";
    case 6: return "triangle fan";
    default: return "?";
    }
}

std::string VertexFlags(uint32_t fl) {
    static const struct { uint32_t bit; const char* name; } kBits[] = {
        {0x2, "position"}, {0x4, "blend indices"}, {0x8, "blend weights"}, {0x20, "normal"}, {0x40, "tangents"},
        {0x80, "color"}, {0x100, "static lighting"}, {0x200, "uv"}, {0x1000, "compressed position"},
        {0x2000, "compressed blend"}, {0x4000, "compressed normal"}, {0x8000, "compressed uv"},
    };
    std::string s;
    uint32_t known = 0;
    for (auto& b : kBits)
        if (fl & b.bit) { s += s.empty() ? "" : ", "; s += b.name; known |= b.bit; }
    if (fl & ~known) s += (s.empty() ? "" : ", ") + Hex32(fl & ~known);
    return s;
}

// ---- config chunks (fx__, sky_, snd_, mcfg, bnd_, load, prp_, lght ...) ----------------
bool IsConfigChunk(uint32_t id) {
    return id == FourCC("fx__") || id == FourCC("sky_") || id == FourCC("snd_") || id == FourCC("mcfg") ||
           id == FourCC("bnd_") || id == FourCC("load") || id == FourCC("prp_") || id == FourCC("lght") ||
           id == FourCC("port") || id == FourCC("comb") || id == FourCC("sanm");
}

std::string ConfigValue(const uint8_t* vals, size_t tail, uint32_t i, uint32_t count) {
    uint32_t u;
    std::memcpy(&u, vals + i * 4, 4);
    // string: offset from the start of the value array to [u32 length][chars\0]
    if (u >= count * 4 && u + 4 <= tail && (u & 3) == 0) {
        uint32_t len;
        std::memcpy(&len, vals + u, 4);
        if (len > 0 && u + 4 + len <= tail && vals[u + 4 + len - 1] == 0) {
            std::string s(reinterpret_cast<const char*>(vals + u + 4), len - 1);
            if (IsTextual(s) || s.empty()) return "\"" + s + "\"";
        }
    }
    float fv;
    std::memcpy(&fv, &u, 4);
    float a = std::fabs(fv);
    if (u == 0) return "0";
    if (!std::isnan(fv) && a >= 1e-6f && a < 1e9f) return Float(fv);
    // probably a hash or an integer
    if (const std::string* n = Dict().Find(u)) return "\"" + *n + "\"";
    return Hex32(u);
}

void ConfigText(const File& f, const Chunk* c, int indent, std::string& out, int& entries) {
    std::string pad(size_t(indent) * 4, ' ');
    for (size_t ci = 0; ci < c->children.size(); ++ci) {
        const Chunk* ch = c->children[ci].get();
        bool scopeFollows = ci + 1 < c->children.size() && c->children[ci + 1]->id == FourCC("SCOP");
        if (ch->id == FourCC("DATA")) {
            ++entries;
            Reader r = f.Body(ch);
            uint32_t h = r.U32();
            uint32_t n = r.U8();
            const uint8_t* vals = r.Ptr();
            size_t tail = r.Left();
            std::string line = pad + HashName(h) + "(";
            for (uint32_t i = 0; i < n && (i + 1) * 4 <= tail; ++i) {
                if (i) line += ", ";
                line += ConfigValue(vals, tail, i, n);
            }
            out += line + (scopeFollows ? ")\n" : ");\n");
        } else if (ch->id == FourCC("SCOP")) {
            out += pad + "{\n";
            ConfigText(f, ch, indent + 1, out, entries);
            out += pad + "}\n";
        } else if (ch->id == FourCC("NAME")) {
            // handled by caller
        } else {
            out += pad + "// chunk " + ch->IdString() + " (" + std::to_string(ch->dataSize) + " bytes)\n";
        }
    }
}

const Chunk* ConfigRoot(const Chunk* c) {
    for (; c; c = c->parent)
        if (IsConfigChunk(c->id)) return c;
    return nullptr;
}

std::string ConfigName(const File& f, const Chunk* c) {
    const Chunk* n = c->Child(FourCC("NAME"));
    if (!n) return {};
    if (n->dataSize == 4) {
        uint32_t h;
        std::memcpy(&h, f.BodyPtr(n), 4);
        return HashName(h);
    }
    return f.StringOf(n);
}

// ---- summaries --------------------------------------------------------------------------
void Summary(const File& f, const Chunk* c, Details& d) {
    std::map<std::string, std::pair<int, size_t>> byType;
    std::map<std::string, std::vector<std::string>> names;
    for (auto& ch : c->children) {
        auto add = [&](const Chunk* x) {
            std::string t = TypeName(x);
            if (t.empty()) t = "'" + x->IdString() + "'";
            auto& e = byType[t];
            e.first++;
            e.second += x->size + 8;
            std::string n = x->IsSound() ? HashName(x->id) : f.NameOf(x);
            if (!n.empty() && n[0] == '#') {
                uint32_t h = uint32_t(std::strtoul(n.c_str() + 1, nullptr, 16));
                n = HashName(h);
            }
            if (!n.empty()) names[t].push_back(n);
        };
        add(ch.get());
    }
    for (auto& [t, e] : byType) d.props.push_back({t, std::to_string(e.first) + "  (" + FormatSize(e.second) + ")"});
    std::string& o = d.text;
    for (auto& [t, list] : names) {
        o += t + " (" + std::to_string(list.size()) + ")\n";
        for (auto& n : list) o += "    " + n + "\n";
        o += "\n";
    }
}

// ---- per type ---------------------------------------------------------------------------
void DescribeTexture(const File& f, const Chunk* c, Details& d) {
    d.props.push_back({"Name", Str(f, c->Child(FourCC("NAME")))});
    auto levels = TextureFormats(f, c);
    size_t total = 0;
    for (size_t i = 0; i < levels.size(); ++i) {
        auto& l = levels[i];
        const char* type = l.type == 2 ? "cube map" : l.type == 3 ? "volume" : "2D";
        d.props.push_back({"Format " + std::to_string(i + 1),
                           TexFormatName(l) + "  " + std::to_string(l.width) + " x " + std::to_string(l.height) +
                               (l.depth > 1 ? " x " + std::to_string(l.depth) : "") + ", " + std::to_string(l.mips) +
                               " mip" + (l.mips == 1 ? "" : "s") + ", " + type});
        if (l.xboxBody) {
            total += l.xboxBody->dataSize;
            d.text += "Format " + std::to_string(i + 1) + ": " + TexFormatName(l) + ", all " + std::to_string(l.faces) +
                      " face(s) and mips in one BODY (" + std::to_string(l.xboxBody->dataSize) + " bytes)\n";
            continue;
        }
        size_t bytes = 0;
        for (auto& face : l.fmt->children)
            if (face->id == FourCC("FACE"))
                for (auto& lv : face->children)
                    if (lv->id == FourCC("LVL_"))
                        if (auto* body = lv->Child(FourCC("BODY"))) bytes += body->dataSize;
        total += bytes;
        d.text += "Format " + std::to_string(i + 1) + ": " + D3DFormatName(l.format) + "\n";
        int face = 0;
        for (auto& fc : l.fmt->children) {
            if (fc->id != FourCC("FACE")) continue;
            for (auto& lv : fc->children) {
                if (lv->id != FourCC("LVL_")) continue;
                const Chunk* info = lv->Child(FourCC("INFO"));
                const Chunk* body = lv->Child(FourCC("BODY"));
                uint32_t mip = 0, sz = 0;
                if (info) { Reader r = f.Body(info); mip = r.U32(); sz = r.U32(); }
                int w = std::max(1, l.width >> mip), h = std::max(1, l.height >> mip);
                d.text += Fmt("    face %d  mip %u  %4d x %-4d  %8u bytes%s\n", face, mip, w, h, body ? unsigned(body->dataSize) : 0u,
                              sz && body && sz != body->dataSize ? "  (INFO size differs)" : "");
            }
            ++face;
        }
    }
    d.props.push_back({"Pixel data", FormatSize(total)});
    d.preview = PreviewKind::Texture;
}

void DescribeModel(const File& f, const Chunk* c, Details& d) {
    d.props.push_back({"Name", Str(f, c->Child(FourCC("NAME")))});
    d.props.push_back({"Root node", Str(f, c->Child(FourCC("NODE")))});
    if (const Chunk* info = c->Child(FourCC("INFO")); info && info->dataSize >= 68) {
        Reader r = f.Body(info);
        uint32_t u0 = r.U32(), segs = r.U32(), u2 = r.U32();
        float b[12];
        for (float& v : b) v = r.F32();
        uint32_t u3 = r.U32(), verts = r.U32();
        d.props.push_back({"Segments (INFO)", std::to_string(segs)});
        d.props.push_back({"Vertex bounds min", Vec3(b)});
        d.props.push_back({"Vertex bounds max", Vec3(b + 3)});
        d.props.push_back({"Visibility bounds min", Vec3(b + 6)});
        d.props.push_back({"Visibility bounds max", Vec3(b + 9)});
        d.props.push_back({"Total vertices?", std::to_string(verts)});
        d.props.push_back({"INFO unknowns", std::to_string(u0) + ", " + std::to_string(u2) + ", " + std::to_string(u3)});
    }
    if (const Chunk* s = c->Child(FourCC("SPHR")); s && s->dataSize >= 16) {
        Reader r = f.Body(s);
        float v[4] = {r.F32(), r.F32(), r.F32(), r.F32()};
        d.props.push_back({"Bounding sphere", "center (" + Vec3(v) + ")  radius " + Float(v[3])});
    }
    int segIndex = 0, shadow = 0;
    uint32_t totalVerts = 0, totalPrims = 0;
    std::vector<std::string> textures;
    for (auto& sp : c->children) {
        const Chunk* s = sp.get();
        if (s->id == FourCC("shdw")) { ++shadow; continue; }
        if (s->id != FourCC("segm")) continue;
        d.text += "Segment " + std::to_string(segIndex++) + "\n";
        if (const Chunk* info = s->Child(FourCC("INFO"))) {
            Reader r = f.Body(info);
            uint32_t prim = r.U32(), nv = r.U32(), np = r.U32();
            totalVerts += nv;
            totalPrims += np;
            d.text += Fmt("    %s, %u vertices, %u primitives\n", D3DPrimitive(prim), nv, np);
        }
        if (const Chunk* m = s->Child(FourCC("MTRL")); m && m->dataSize >= 4) {
            Reader r = f.Body(m);
            d.text += "    material flags " + Hex32(r.U32()) + "\n";
        }
        if (const Chunk* rt = s->Child(FourCC("RTYP"))) d.text += "    render type " + Str(f, rt) + "\n";
        for (auto& tp : s->children)
            if (tp->id == FourCC("TNAM")) {
                Reader r = f.Body(tp.get());
                uint32_t slot = r.U32();
                std::string t = r.CStr();
                d.text += "    texture[" + std::to_string(slot) + "] " + t + "\n";
                if (!t.empty() && std::find(textures.begin(), textures.end(), t) == textures.end()) textures.push_back(t);
            }
        if (const Chunk* bn = s->Child(FourCC("BNAM"))) d.text += "    bone " + Str(f, bn) + "\n";
        if (const Chunk* mn = s->Child(FourCC("MNAM"))) d.text += "    mesh name " + Str(f, mn) + "\n";
        for (auto& vp : s->children)
            if (vp->id == FourCC("VBUF")) {
                Reader r = f.Body(vp.get());
                uint32_t n = r.U32(), stride = r.U32(), fl = r.U32();
                d.text += Fmt("    VBUF %u x %u bytes: ", n, stride) + VertexFlags(fl) + "\n";
            }
        if (const Chunk* ib = s->Child(FourCC("IBUF"))) {
            Reader r = f.Body(ib);
            d.text += "    IBUF " + std::to_string(r.U32()) + " indices\n";
        }
        if (s->Child(FourCC("SKIN"))) d.text += "    skinned (SKIN/BMAP)\n";
    }
    d.props.push_back({"Segments", std::to_string(segIndex)});
    d.props.push_back({"Shadow volumes", std::to_string(shadow)});
    d.props.push_back({"Vertices / primitives", std::to_string(totalVerts) + " / " + std::to_string(totalPrims)});
    std::string tl;
    for (auto& t : textures) tl += (tl.empty() ? "" : ", ") + t;
    d.props.push_back({"Textures", tl});
    d.preview = PreviewKind::Model;
}

void DescribeSkeleton(const File& f, const Chunk* c, Details& d) {
    std::string name;
    uint32_t count = 0;
    if (const Chunk* info = c->Child(FourCC("INFO"))) {
        Reader r = f.Body(info);
        name = r.CStr();
        count = r.U32();
    }
    auto names = StringList(f, c->Child(FourCC("NAME")));
    auto parents = StringList(f, c->Child(FourCC("PRNT")));
    const Chunk* x = c->Child(FourCC("XFRM"));
    d.props.push_back({"Name", name});
    d.props.push_back({"Bones", std::to_string(count)});
    d.text += Fmt("%-4s %-28s %-28s %s\n", "#", "bone", "parent", "local position");
    for (size_t i = 0; i < names.size(); ++i) {
        float m[12] = {};
        if (x && (i + 1) * 48 <= x->dataSize) std::memcpy(m, f.BodyPtr(x) + i * 48, 48);
        d.text += Fmt("%-4zu %-28s %-28s ", i, names[i].c_str(), i < parents.size() ? parents[i].c_str() : "") + Vec3(m + 9) + "\n";
    }
}

void DescribeOdf(const File& f, const Chunk* c, Details& d) {
    std::string type = Str(f, c->Child(FourCC("TYPE")));
    std::string base = Str(f, c->Child(FourCC("BASE")));
    const char* section = c->id == FourCC("entc") ? "GameObjectClass" : c->id == FourCC("ordc") ? "OrdnanceClass"
                        : c->id == FourCC("wpnc") ? "WeaponClass" : "ExplosionClass";
    d.props.push_back({"Class name", type});
    d.props.push_back({"Base (ClassLabel / ClassParent)", base});
    int n = c->CountChildren(FourCC("PROP")), unknown = 0;
    d.props.push_back({"Properties", std::to_string(n)});
    d.text += "// " + type + ".odf (reconstructed from munged data; property names are hashed in the .lvl)\n\n";
    d.text += "[" + std::string(section) + "]\n";
    d.text += "ClassLabel/ClassParent = \"" + base + "\"\n\n[Properties]\n";
    for (auto& p : c->children) {
        if (p->id != FourCC("PROP")) continue;
        Reader r = f.Body(p.get());
        uint32_t h = r.U32();
        std::string v = r.CStr();
        const std::string* key = Dict().Find(h);
        if (!key) ++unknown;
        d.text += (key ? *key : Hex32(h)) + " = \"" + v + "\"\n";
    }
    d.props.push_back({"Unresolved property names", std::to_string(unknown)});
}

void DescribeWorldObject(const File& f, const Chunk* c, Details& d) {
    const Chunk* info = c->Child(FourCC("INFO"));
    if (info) {
        for (auto& ch : info->children) {
            std::string k = ch->IdString();
            if (ch->id == FourCC("XFRM")) {
                float m[12];
                ReadXfrm(f, ch.get(), m);
                d.props.push_back({"Position", Vec3(m + 9)});
                d.props.push_back({"Rotation row 1", Vec3(m)});
                d.props.push_back({"Rotation row 2", Vec3(m + 3)});
                d.props.push_back({"Rotation row 3", Vec3(m + 6)});
            } else if (ch->id == FourCC("SIZE") && ch->dataSize >= 12) {
                Reader r = f.Body(ch.get());
                float v[3] = {r.F32(), r.F32(), r.F32()};
                d.props.push_back({"Size", Vec3(v)});
            } else if (ch->id == FourCC("FLAG") && ch->dataSize >= 4) {
                Reader r = f.Body(ch.get());
                d.props.push_back({"Flags", Hex32(r.U32())});
            } else if (c->id == FourCC("Hint") && ch->id == FourCC("TYPE") && ch->dataSize >= 2) {
                d.props.push_back({"Hint type", Str(f, ch.get())});
            } else {
                std::string s = Str(f, ch.get());
                d.props.push_back({k == "TYPE" ? "Class" : k == "NAME" ? "Name" : k, IsTextual(s) ? s : "(" + std::to_string(ch->dataSize) + " bytes)"});
            }
        }
    }
    for (auto& p : c->children) {
        if (p->id != FourCC("PROP")) continue;
        Reader r = f.Body(p.get());
        uint32_t h = r.U32();
        std::string v = r.CStr();
        d.props.push_back({HashName(h), v});
    }
}

void DescribeWorld(const File& f, const Chunk* c, Details& d) {
    d.props.push_back({"Name", Str(f, c->Child(FourCC("NAME")))});
    d.props.push_back({"Terrain", Str(f, c->Child(FourCC("TNAM")))});
    d.props.push_back({"Sky", Str(f, c->Child(FourCC("SNAM")))});
    if (const Chunk* info = c->Child(FourCC("INFO")); info && info->dataSize >= 8) {
        Reader r = f.Body(info);
        uint32_t a = r.U32(), b = r.U32();
        d.props.push_back({"INFO (regions, instances)", std::to_string(a) + ", " + std::to_string(b)});
    }
    d.props.push_back({"Object instances", std::to_string(c->CountChildren(FourCC("inst")))});
    d.props.push_back({"Regions", std::to_string(c->CountChildren(FourCC("regn")))});
    d.props.push_back({"Barriers", std::to_string(c->CountChildren(FourCC("BARR")))});
    d.props.push_back({"AI hints", std::to_string(c->CountChildren(FourCC("Hint")))});
    std::map<std::string, int> classes;
    d.text += Fmt("%-32s %-36s %s\n", "instance", "class", "position");
    for (auto& ch : c->children) {
        if (ch->id != FourCC("inst")) continue;
        const Chunk* info = ch->Child(FourCC("INFO"));
        if (!info) continue;
        std::string name = Str(f, info->Child(FourCC("NAME"))), cls = Str(f, info->Child(FourCC("TYPE")));
        float m[12];
        ReadXfrm(f, info->Child(FourCC("XFRM")), m);
        classes[cls]++;
        d.text += Fmt("%-32s %-36s ", name.c_str(), cls.c_str()) + Vec3(m + 9) + "\n";
    }
    d.text += "\nClasses used (" + std::to_string(classes.size()) + "):\n";
    for (auto& [k, v] : classes) d.text += Fmt("    %-40s x%d\n", k.c_str(), v);
    d.text += "\nRegions:\n";
    for (auto& ch : c->children) {
        if (ch->id != FourCC("regn")) continue;
        d.text += "    " + f.NameOf(ch.get()) + "\n";
    }
}

void DescribeScript(const File& f, const Chunk* c, Details& d) {
    d.props.push_back({"Name", Str(f, c->Child(FourCC("NAME")))});
    if (const Chunk* info = c->Child(FourCC("INFO")); info && info->dataSize >= 1) d.props.push_back({"INFO", std::to_string(f.BodyPtr(info)[0])});
    const Chunk* body = c->Child(FourCC("BODY"));
    if (!body) return;
    d.props.push_back({"Bytecode size", FormatSize(body->dataSize)});
    LuaChunkInfo li = ParseLua4(f.BodyPtr(body), body->dataSize);
    if (li.ok) {
        d.props.push_back({"Source", li.main->source});
        d.props.push_back({"Functions", std::to_string(li.totalFunctions)});
        d.props.push_back({"Instructions", std::to_string(li.totalInstructions)});
        std::string defs;
        for (auto& s : li.functionsDefined) defs += (defs.empty() ? "" : ", ") + s;
        d.props.push_back({"Defines", defs});
        std::string calls;
        for (auto& s : li.globalsCalled) calls += (calls.empty() ? "" : ", ") + s;
        d.props.push_back({"Calls", calls});
    } else {
        d.props.push_back({"Bytecode", "parse error: " + li.error});
    }
    d.text = DisassembleLua4(li);
}

void DescribeLocalization(const File& f, const Chunk* c, Details& d) {
    d.props.push_back({"Language", Str(f, c->Child(FourCC("NAME")))});
    const Chunk* body = c->Child(FourCC("BODY"));
    if (!body) return;
    Reader r = f.Body(body);
    int count = 0, resolved = 0;
    while (r.Left() >= 6) {
        size_t start = r.Pos();
        uint32_t h = r.U32();
        uint16_t sz = r.U16();
        if (h == 0 && sz == 0) break;
        if (sz < 6 || start + sz > r.Size()) break;
        size_t chars = (sz - 6) / 2;
        std::vector<uint16_t> w(chars);
        if (chars) std::memcpy(w.data(), r.Ptr(), chars * 2);
        size_t len = 0;
        while (len < chars && w[len]) ++len;
        std::string text = Utf16ToUtf8(w.data(), len);
        for (auto& ch : text)
            if (ch == '\n') ch = ' ';
        const std::string* key = Dict().Find(h);
        resolved += key != nullptr;
        d.text += (key ? *key : Hex32(h)) + " = " + text + "\n";
        r.Seek(start + sz);
        ++count;
    }
    d.props.push_back({"Strings", std::to_string(count)});
    d.props.push_back({"Keys resolved", std::to_string(resolved)});
}

void DescribeCollision(const File& f, const Chunk* c, Details& d) {
    d.props.push_back({"Name", Str(f, c->Child(FourCC("NAME")))});
    d.props.push_back({"Node", Str(f, c->Child(FourCC("NODE")))});
    if (const Chunk* info = c->Child(FourCC("INFO")); info && info->dataSize >= 40) {
        Reader r = f.Body(info);
        uint32_t a = r.U32(), b = r.U32(), cc = r.U32(), dd = r.U32();
        float bb[6];
        for (float& v : bb) v = r.F32();
        d.props.push_back({"Vertices", std::to_string(a)});
        d.props.push_back({"INFO counts", std::to_string(b) + ", " + std::to_string(cc) + ", " + std::to_string(dd)});
        d.props.push_back({"Bounds min", Vec3(bb)});
        d.props.push_back({"Bounds max", Vec3(bb + 3)});
    }
    if (const Chunk* p = c->Child(FourCC("POSI"))) d.props.push_back({"POSI vertices", std::to_string(p->dataSize / 12)});
    if (const Chunk* t = c->Child(FourCC("TREE"))) {
        d.props.push_back({"Tree nodes", std::to_string(t->CountChildren(FourCC("NODE")))});
        d.props.push_back({"Tree leaves", std::to_string(t->CountChildren(FourCC("LEAF")))});
    }
}

void DescribePrimitives(const File& f, const Chunk* c, Details& d) {
    std::string model;
    uint32_t count = 0;
    if (const Chunk* info = c->Child(FourCC("INFO"))) {
        Reader r = f.Body(info);
        model = r.CStr();
        count = r.U32();
    }
    d.props.push_back({"Model", model});
    d.props.push_back({"Primitives", std::to_string(count)});
    d.text += Fmt("%-28s %-24s %-11s %-30s %s\n", "name", "parent bone", "type", "dimensions", "position");
    std::string name, parent;
    float m[12] = {};
    for (auto& ch : c->children) {
        if (ch->id == FourCC("NAME")) name = Str(f, ch.get());
        else if (ch->id == FourCC("PRNT")) parent = Str(f, ch.get());
        else if (ch->id == FourCC("XFRM")) ReadXfrm(f, ch.get(), m);
        else if (ch->id == FourCC("DATA")) {
            Reader r = f.Body(ch.get());
            uint32_t t = r.U32();
            float v[3] = {r.F32(), r.F32(), r.F32()};
            std::string dims = t == 0 ? "r " + Float(v[0]) : t == 2 ? "r " + Float(v[0]) + " h " + Float(v[1]) : Vec3(v);
            d.text += Fmt("%-28s %-24s %-11s %-30s ", name.c_str(), parent.c_str(), PrimitiveType(t), dims.c_str()) + Vec3(m + 9) + "\n";
        }
    }
}

void DescribeGmod(const File& f, const Chunk* c, Details& d) {
    d.props.push_back({"Name", Str(f, c->Child(FourCC("NAME")))});
    if (const Chunk* info = c->Child(FourCC("INFO")); info && info->dataSize >= 8) {
        Reader r = f.Body(info);
        uint32_t a = r.U32();
        float b = r.F32();
        d.props.push_back({"INFO", std::to_string(a) + ", " + Float(b)});
    }
    for (auto& ch : c->children) {
        if (ch->id == FourCC("NAME") || ch->id == FourCC("INFO")) continue;
        Reader r = f.Body(ch.get());
        std::string model = r.CStr();
        uint32_t v = r.Left() >= 4 ? r.U32() : 0;
        d.props.push_back({ch->IdString(), model + "  (" + std::to_string(v) + ")"});
    }
}

void DescribePath(const File& f, const Chunk* c, Details& d) {
    d.props.push_back({"Name", Str(f, c->Child(FourCC("NAME")))});
    uint32_t points = 0;
    if (const Chunk* info = c->Child(FourCC("INFO"))) {
        Reader r = f.Body(info);
        points = r.U32();
        d.props.push_back({"Points", std::to_string(points)});
        if (r.Left() >= 2) d.props.push_back({"INFO value", std::to_string(r.U16())});
    }
    if (const Chunk* p = c->Child(FourCC("PROP"))) {
        std::string list;
        for (auto& s : StringList(f, p))
            if (IsTextual(s)) list += (list.empty() ? "" : ", ") + s;
        d.props.push_back({"Properties", list});
    }
    if (const Chunk* pts = c->Child(FourCC("PNTS"))) {
        size_t stride = points ? pts->dataSize / points : 28;
        d.text += "point  position                              rotation (quaternion)\n";
        for (uint32_t i = 0; i < points && stride >= 28; ++i) {
            Reader r(f.BodyPtr(pts) + i * stride, stride);
            float v[7];
            for (float& x : v) x = r.F32();
            d.text += Fmt("%5u  %-36s  ", i, Vec3(v).c_str()) + Float(v[3]) + ", " + Vec3(v + 4) + "\n";
        }
    }
}

void DescribePlan(const File& f, const Chunk* c, Details& d) {
    uint32_t hubs = 0, arcs = 0;
    if (const Chunk* info = c->Child(FourCC("INFO")); info && info->dataSize >= 4) {
        Reader r = f.Body(info);
        hubs = r.U16();
        arcs = r.U16();
        d.props.push_back({"Hubs", std::to_string(hubs)});
        d.props.push_back({"Connections", std::to_string(arcs)});
    }
    if (const Chunk* n = c->Child(FourCC("NODE")); n && hubs) {
        size_t stride = n->dataSize / hubs;
        d.props.push_back({"Hub record size", std::to_string(stride) + " bytes"});
        d.text += "Hubs:\n";
        for (uint32_t i = 0; i < hubs; ++i) {
            Reader r(f.BodyPtr(n) + i * stride, stride);
            std::string name = r.FixedStr(16);
            float v[4] = {r.F32(), r.F32(), r.F32(), r.F32()};
            d.text += Fmt("    %-16s pos (", name.c_str()) + Vec3(v) + ")  radius " + Float(v[3]) + "\n";
        }
    }
    if (const Chunk* a = c->Child(FourCC("ARCS")); a && arcs) {
        size_t stride = a->dataSize / arcs;
        d.text += "\nConnections:\n";
        for (uint32_t i = 0; i < arcs && stride >= 22; ++i) {
            Reader r(f.BodyPtr(a) + i * stride, stride);
            std::string name = r.FixedStr(16);
            uint8_t s = r.U8(), e = r.U8();
            uint32_t fl = r.U32();
            d.text += Fmt("    %-16s hub %3u -> hub %3u  flags 0x%x\n", name.c_str(), s, e, fl);
        }
    }
}

void DescribeTerrain(const File& f, const Chunk* c, Details& d) {
    d.props.push_back({"Name", Str(f, c->Child(FourCC("NAME")))});
    if (const Chunk* info = c->Child(FourCC("INFO")); info && info->dataSize >= 24) {
        Reader r = f.Body(info);
        float gs = r.F32(), hs = r.F32(), h0 = r.F32(), h1 = r.F32();
        uint16_t size = r.U16(), a = r.U16(), b = r.U16(), texCount = r.U16();
        d.props.push_back({"Grid unit size", Float(gs)});
        d.props.push_back({"Height scale", Float(hs)});
        d.props.push_back({"Height floor / ceiling", Float(h0) + " / " + Float(h1)});
        d.props.push_back({"Grid size", std::to_string(size) + " x " + std::to_string(size) + "  (" + Float(size * gs) + " m)"});
        d.props.push_back({"INFO values", std::to_string(a) + ", " + std::to_string(b) + ", texture layers? " + std::to_string(texCount)});
    }
    std::string tex;
    for (auto& s : StringList(f, c->Child(FourCC("LTEX"))))
        if (!s.empty()) tex += (tex.empty() ? "" : ", ") + s;
    d.props.push_back({"Layer textures", tex});
    std::string det;
    for (auto& s : StringList(f, c->Child(FourCC("DTEX"))))
        if (!s.empty()) det += (det.empty() ? "" : ", ") + s;
    d.props.push_back({"Detail textures", det});
    if (const Chunk* p = c->Child(FourCC("PCHS"))) d.props.push_back({"Patches", std::to_string(p->CountChildren(FourCC("PTCH")))});
    for (auto& ch : c->children) d.text += Fmt("%-6s %10zu bytes\n", ch->IdString().c_str(), ch->dataSize);
}

void DescribeFont(const File& f, const Chunk* c, Details& d) {
    d.props.push_back({"Name", Str(f, c->Child(FourCC("NAME")))});
    if (const Chunk* h = c->Child(FourCC("HEAD")); h && h->dataSize >= 4) {
        Reader r = f.Body(h);
        uint16_t glyphs = r.U16();
        uint8_t a = r.U8(), height = r.U8();
        d.props.push_back({"Glyphs", std::to_string(glyphs)});
        d.props.push_back({"Height?", std::to_string(height) + " (value " + std::to_string(a) + ")"});
        if (const Chunk* b = c->Child(FourCC("FBOD")); b && glyphs) {
            size_t stride = b->dataSize / glyphs;
            std::string chars;
            for (uint16_t i = 0; i < glyphs && stride >= 2; ++i) {
                uint16_t ch;
                std::memcpy(&ch, f.BodyPtr(b) + i * stride, 2);
                chars += Utf16ToUtf8(&ch, 1);
            }
            d.text += "Characters:\n" + chars + "\n";
        }
    }
    if (const Chunk* t = c->Child(FourCC("FTEX"))) d.props.push_back({"Textures", std::to_string(t->CountChildren(FourCC("tex_")))});
}

void DescribeShader(const File& f, const Chunk* c, Details& d) {
    d.props.push_back({"Name", Str(f, c->Child(FourCC("NAME")))});
    d.props.push_back({"Render type", Str(f, c->Child(FourCC("RTYP")))});
    if (const Chunk* p = c->Child(FourCC("PIPE"))) {
        int vs = 0, ps = 0, states = p->CountChildren(FourCC("STAT"));
        if (auto* v = p->Child(FourCC("VSP_"))) vs = v->CountChildren(FourCC("VS__"));
        if (auto* q = p->Child(FourCC("PSP_"))) ps = q->CountChildren(FourCC("PS__"));
        d.props.push_back({"Vertex shaders", std::to_string(vs)});
        d.props.push_back({"Pixel shaders", std::to_string(ps)});
        d.props.push_back({"States", std::to_string(states)});
    }
}

void DescribeAnim(const File& f, const Chunk* c, Details& d) {
    d.props.push_back({"Name", Str(f, c->Child(FourCC("NAME")))});
    std::map<std::string, int> counts;
    std::vector<const Chunk*> stack{c};
    while (!stack.empty()) {
        const Chunk* x = stack.back();
        stack.pop_back();
        for (auto& ch : x->children) {
            counts[ch->IdString()]++;
            stack.push_back(ch.get());
        }
    }
    if (c->id == FourCC("zaf_")) d.props.push_back({"Bones (TNOJ)", std::to_string(counts["TNOJ"])});
    for (auto& [k, v] : counts) d.text += Fmt("%-6s x%d\n", k.c_str(), v);
}

void DescribeSoundBank(const File& f, const Chunk* c, Details& d) {
    SoundBank bank;
    std::string err;
    if (!ParseSoundBank(f, c, bank, err)) {
        d.props.push_back({"Sound bank", "could not parse: " + err});
        return;
    }
    d.props.push_back({"Bank", HashNameAndValue(bank.name)});
    d.props.push_back({"Format", SoundFormatName(bank.format)});
    d.props.push_back({"Channels", std::to_string(bank.channels)});
    d.props.push_back({"Samples", std::to_string(bank.samples.size())});
    for (auto& p : bank.header) d.props.push_back(p);
    double totalSec = 0;
    d.text += Fmt("%-4s %-36s %8s %10s %10s %8s\n", "#", "sample", "rate", "bytes", "frames", "seconds");
    for (size_t i = 0; i < bank.samples.size(); ++i) {
        auto& s = bank.samples[i];
        double sec = s.frequency ? double(s.frames) / s.frequency : 0;
        totalSec += sec;
        d.text += Fmt("%-4zu %-36s %8u %10u %10u %8.2f\n", i, HashName(s.id).c_str(), s.frequency, s.size, s.frames, sec);
    }
    d.props.push_back({"Total length", Fmt("%.1f s", totalSec)});
    d.preview = PreviewKind::Sound;
}

} // namespace

std::string HexDump(const uint8_t* p, size_t n, size_t base, size_t maxBytes) {
    std::string o;
    size_t shown = std::min(n, maxBytes);
    o.reserve(shown / 16 * 80 + 100);
    char line[128];
    for (size_t i = 0; i < shown; i += 16) {
        int k = std::snprintf(line, sizeof line, "%08zx  ", base + i);
        for (size_t j = 0; j < 16; ++j) {
            if (i + j < shown) k += std::snprintf(line + k, sizeof line - k, "%02x ", p[i + j]);
            else k += std::snprintf(line + k, sizeof line - k, "   ");
            if (j == 7) line[k++] = ' ';
        }
        line[k++] = ' ';
        for (size_t j = 0; j < 16 && i + j < shown; ++j) {
            uint8_t c = p[i + j];
            line[k++] = (c >= 0x20 && c < 0x7f) ? char(c) : '.';
        }
        line[k] = 0;
        o += line;
        o += "\r\n";
    }
    if (shown < n) o += "... (" + std::to_string(n - shown) + " more bytes; use Export raw chunk to get everything)\r\n";
    return o;
}

std::string Utf16ToUtf8(const uint16_t* s, size_t n) {
    std::string o;
    for (size_t i = 0; i < n; ++i) {
        uint32_t c = s[i];
        if (c >= 0xd800 && c < 0xdc00 && i + 1 < n && s[i + 1] >= 0xdc00 && s[i + 1] < 0xe000) {
            c = 0x10000 + ((c - 0xd800) << 10) + (s[i + 1] - 0xdc00);
            ++i;
        }
        if (c < 0x80) o += char(c);
        else if (c < 0x800) { o += char(0xc0 | (c >> 6)); o += char(0x80 | (c & 63)); }
        else if (c < 0x10000) { o += char(0xe0 | (c >> 12)); o += char(0x80 | ((c >> 6) & 63)); o += char(0x80 | (c & 63)); }
        else { o += char(0xf0 | (c >> 18)); o += char(0x80 | ((c >> 12) & 63)); o += char(0x80 | ((c >> 6) & 63)); o += char(0x80 | (c & 63)); }
    }
    return o;
}

const Chunk* EnclosingOf(const Chunk* c, uint32_t id) {
    for (; c; c = c->parent)
        if (c->id == id) return c;
    return nullptr;
}

std::string TypeName(const Chunk* c) {
    if (c->IsSound()) {
        if (c->id == 0x0fb40705) return "Sound bank header";
        if (c->id == 0xd872e2a5) return "Sound sample data";
        return SoundBankOf(c) == c ? "Sound bank / stream" : "Sound bank list";
    }
    const Chunk* p = c->parent;
    switch (c->id) {
    case FourCC("ucfb"): return "Level file";
    case FourCC("lvl_"): return "Sub-level";
    case FourCC("tex_"): return "Texture";
    case FourCC("FMT_"): return "Texture format";
    case FourCC("FACE"): return "Texture face";
    case FourCC("modl"): return "Model";
    case FourCC("segm"): return "Model segment";
    case FourCC("shdw"): return "Shadow volume";
    case FourCC("skel"): return "Skeleton";
    case FourCC("gmod"): return "Model LOD group";
    case FourCC("coll"): return "Collision mesh";
    case FourCC("prim"): return "Collision primitives";
    case FourCC("entc"): return "Entity class (ODF)";
    case FourCC("ordc"): return "Ordnance class (ODF)";
    case FourCC("wpnc"): return "Weapon class (ODF)";
    case FourCC("expc"): return "Explosion class (ODF)";
    case FourCC("scr_"): return "Lua script";
    case FourCC("Locl"): return "Localization";
    case FourCC("font"): return "Font";
    case FourCC("wrld"): return "World";
    case FourCC("inst"): return "Object instance";
    case FourCC("regn"): return "Region";
    case FourCC("BARR"): return "Barrier";
    case FourCC("Hint"): return "AI hint node";
    case FourCC("PATH"): return "Paths";
    case FourCC("path"): return "Path";
    case FourCC("plan"): return "AI planning graph";
    case FourCC("tern"): return "Terrain";
    case FourCC("fx__"): return "Effect";
    case FourCC("sky_"): return "Sky";
    case FourCC("snd_"): return "Sound config";
    case FourCC("mcfg"): return "Music config";
    case FourCC("bnd_"): return "Boundary";
    case FourCC("load"): return "Load screen config";
    case FourCC("prp_"): return "Prop config";
    case FourCC("lght"): return "Lights";
    case FourCC("zaf_"): return "Animation skeleton";
    case FourCC("zaa_"): return "Animation bank";
    case FourCC("SHDR"): return "Shader";
    case FourCC("TNLF"): return "Fixed-function shader set (Xbox)";
    case FourCC("STAT"): return p && p->id == FourCC("SHDR") ? "Shader state" : "";
    case FourCC("PASS"): return "Shader pass";
    case FourCC("VS__"): return "Vertex shader";
    case FourCC("PS__"): return "Pixel shader";
    case FourCC("_pad"): return "Padding";
    case FourCC("mus_"): return "Music config";
    case FourCC("PCHS"): return "Terrain patches";
    case FourCC("PTCH"): return "Terrain patch";
    case FourCC("COMN"): return "Shared patch strip";
    case FourCC("LOWR"): return "Low-detail terrain";
    case FourCC("LPTC"): return "Low-detail / water patch";
    case FourCC("WATR"): return "Water";
    case FourCC("LAYR"): return p && p->id == FourCC("WATR") ? "Water layer" : "";
    case FourCC("WMAP"): return "Water map";
    case FourCC("LTEX"): return "Terrain textures";
    case FourCC("DTEX"): return "Terrain detail textures";
    case FourCC("DTLX"): return "Terrain detail texture";
    case FourCC("SCAL"): return p && p->id == FourCC("tern") ? "Texture scales" : "";
    case FourCC("AXIS"): return p && p->id == FourCC("tern") ? "Texture axes" : "";
    case FourCC("ROTN"): return p && p->id == FourCC("tern") ? "Texture rotations" : "";
    case FourCC("HGT8"): return "Height map (compressed)";
    case FourCC("HEXP"): return "Height map rows";
    case FourCC("FOLG"): return "Foliage map";
    case FourCC("LUMI"): return "Light map";
    case FourCC("CUTS"): return "Terrain cutters";
    case FourCC("DCAL"): return "Decals";
    case FourCC("BMAP"): return p && p->id == FourCC("segm") ? "Bone map" : "";
    case FourCC("SKIN"): return p && p->id == FourCC("segm") ? "Skin table" : "";
    case FourCC("SCOP"): return "Scope";
    case FourCC("DATA"): return ConfigRoot(c) ? "Config entry" : "";
    case FourCC("LVL_"): return p && p->id == FourCC("FACE") ? "Mip level" : "";
    case FourCC("VBUF"): return "Vertex buffer";
    case FourCC("IBUF"): return "Index buffer";
    case FourCC("XFRM"): return "Transform";
    case FourCC("PROP"): return "Property";
    default: return {};
    }
}

std::string ChunkLabel(const File& f, const Chunk* c) {
    std::string id = c->IdString();
    std::string extra;
    if (c->IsSound()) {
        if (c->id == 0x0fb40705) extra = "Info";
        else if (c->id == 0xd872e2a5) extra = "Data  " + FormatSize(c->dataSize);
        else extra = HashName(c->id) + "  " + FormatSize(c->dataSize);
        return id + "  " + extra;
    }
    switch (c->id) {
    case FourCC("lvl_"): {
        uint32_t h = 0;
        std::memcpy(&h, f.Bytes().data() + c->offset + 8, 4);
        extra = HashName(h);
        break;
    }
    case FourCC("tex_"): {
        extra = f.NameOf(c);
        auto lv = TextureFormats(f, c);
        if (!lv.empty()) extra += "  [" + (lv[0].xboxBody ? XboxFormatName(lv[0].xboxFormat) : D3DFormatName(lv[0].format)) + " " + std::to_string(lv[0].width) + "x" + std::to_string(lv[0].height) + (lv[0].type == 2 ? " cube" : "") + "]";
        break;
    }
    case FourCC("FMT_"): {
        if (const Chunk* i = c->Child(FourCC("INFO")); i && i->dataSize >= 12) {
            Reader r = f.Body(i);
            uint32_t fmt = r.U32();
            int w = r.U16(), h = r.U16();
            extra = D3DFormatName(fmt) + " " + std::to_string(w) + "x" + std::to_string(h);
        }
        break;
    }
    case FourCC("LVL_"):
        if (const Chunk* i = c->Child(FourCC("INFO")); i && i->dataSize >= 4) {
            Reader r = f.Body(i);
            extra = "mip " + std::to_string(r.U32());
        }
        break;
    case FourCC("DATA"):
        if (const Chunk* root = ConfigRoot(c); root && c->dataSize >= 5) {
            Reader r = f.Body(c);
            extra = HashName(r.U32());
        }
        break;
    case FourCC("PROP"):
        if (c->dataSize >= 4 && c->parent && c->parent->id != FourCC("path")) {
            Reader r = f.Body(c);
            uint32_t h = r.U32();
            std::string v = r.CStr();
            extra = HashName(h) + " = " + v;
        }
        break;
    case FourCC("segm"): {
        std::string t;
        if (const Chunk* tn = c->Child(FourCC("TNAM"))) { Reader r = f.Body(tn); r.U32(); t = r.CStr(); }
        if (const Chunk* i = c->Child(FourCC("INFO")); i && i->dataSize >= 12) {
            Reader r = f.Body(i);
            r.U32();
            uint32_t nv = r.U32(), np = r.U32();
            extra = std::to_string(nv) + " verts, " + std::to_string(np) + " prims";
        }
        if (!t.empty()) extra += "  " + t;
        break;
    }
    case FourCC("VBUF"):
        if (c->dataSize >= 12) {
            Reader r = f.Body(c);
            uint32_t n = r.U32(), s = r.U32(), fl = r.U32();
            extra = std::to_string(n) + " x " + std::to_string(s) + "B  flags " + Hex32(fl);
        }
        break;
    case FourCC("IBUF"):
        if (c->dataSize >= 4) { Reader r = f.Body(c); extra = std::to_string(r.U32()) + " indices"; }
        break;
    case FourCC("TNAM"):
        if (c->dataSize >= 5) { Reader r = f.Body(c); uint32_t s = r.U32(); extra = "[" + std::to_string(s) + "] " + r.CStr(); }
        break;
    case FourCC("fx__"): case FourCC("sky_"): case FourCC("snd_"): case FourCC("mcfg"): case FourCC("bnd_"):
    case FourCC("load"): case FourCC("prp_"): case FourCC("lght"):
        extra = ConfigName(f, c);
        break;
    default:
        if (c->children.empty()) {
            // leaf: show short strings inline
            if (c->dataSize > 0 && c->dataSize < 96) {
                std::string s = f.StringOf(c);
                if (IsTextual(s) && s.size() + 2 >= c->dataSize) extra = "\"" + s + "\"";
            }
        } else {
            extra = f.NameOf(c);
            if (!extra.empty() && extra[0] == '#') extra = HashName(uint32_t(std::strtoul(extra.c_str() + 1, nullptr, 16)));
        }
        break;
    }
    std::string label = id;
    if (!extra.empty()) label += "  " + extra;
    if (c->children.empty() && extra.empty()) label += "  (" + FormatSize(c->dataSize) + ")";
    return label;
}

Details Describe(const File& f, const Chunk* c) {
    Details d;
    std::string tn = TypeName(c);
    d.title = (tn.empty() ? "Chunk '" + c->IdString() + "'" : tn);
    d.props.push_back({"Chunk id", c->IdString() + (c->IsSound() ? "  (hash: " + HashName(c->id) + ")" : "")});
    if (!tn.empty()) d.props.push_back({"Type", tn});
    d.props.push_back({"Path", c->Path()});
    d.props.push_back({"File offset", Fmt("0x%zx (%zu)", c->offset, c->offset)});
    d.props.push_back({"Size", Fmt("%u bytes (%s)", c->size, FormatSize(c->size).c_str())});
    if (!c->children.empty()) d.props.push_back({"Child chunks", std::to_string(c->children.size())});

    switch (c->id) {
    case FourCC("ucfb"):
        if (!c->parent) {
            d.props.push_back({"File size", FormatSize(f.Bytes().size())});
            d.props.push_back({"Total chunks", std::to_string(f.ChunkCount())});
            for (auto& w : f.Warnings()) d.props.push_back({"Warning", w});
            d.text += "Contents by type:\n\n";
        }
        Summary(f, c, d);
        break;
    case FourCC("lvl_"): {
        uint32_t h = 0, inner = 0;
        std::memcpy(&h, f.Bytes().data() + c->offset + 8, 4);
        std::memcpy(&inner, f.Bytes().data() + c->offset + 12, 4);
        d.props.push_back({"Sub-level name", HashNameAndValue(h)});
        d.props.push_back({"Inner size", std::to_string(inner)});
        d.props.push_back({"Usage", "ReadDataFile(\"<file>.lvl;" + HashName(h) + "\")"});
        Summary(f, c, d);
        break;
    }
    case FourCC("tex_"): DescribeTexture(f, c, d); break;
    case FourCC("FMT_"): case FourCC("FACE"): case FourCC("LVL_"):
        if (EnclosingOf(c, FourCC("tex_"))) {
            if (const Chunk* i = c->id == FourCC("FMT_") ? c->Child(FourCC("INFO")) : nullptr; i && i->dataSize >= 16) {
                Reader r = f.Body(i);
                uint32_t fmt = r.U32();
                int w = r.U16(), h = r.U16(), dep = r.U16(), mips = r.U16();
                uint32_t t = r.U32();
                d.props.push_back({"Format", D3DFormatName(fmt)});
                d.props.push_back({"Size", std::to_string(w) + " x " + std::to_string(h) + " x " + std::to_string(dep)});
                d.props.push_back({"Mip levels", std::to_string(mips)});
                d.props.push_back({"Type / detail bias", Hex32(t)});
            }
            if (c->id == FourCC("LVL_"))
                if (const Chunk* i = c->Child(FourCC("INFO")); i && i->dataSize >= 8) {
                    Reader r = f.Body(i);
                    d.props.push_back({"Mip", std::to_string(r.U32())});
                    d.props.push_back({"Body size", std::to_string(r.U32())});
                }
            d.preview = PreviewKind::Texture;
        }
        break;
    case FourCC("modl"): DescribeModel(f, c, d); break;
    case FourCC("skel"): DescribeSkeleton(f, c, d); break;
    case FourCC("entc"): case FourCC("ordc"): case FourCC("wpnc"): case FourCC("expc"): DescribeOdf(f, c, d); break;
    case FourCC("inst"): case FourCC("regn"): case FourCC("BARR"): case FourCC("Hint"):
        if (c->parent && c->parent->id == FourCC("wrld")) DescribeWorldObject(f, c, d);
        break;
    case FourCC("wrld"): DescribeWorld(f, c, d); break;
    case FourCC("scr_"): DescribeScript(f, c, d); break;
    case FourCC("Locl"): DescribeLocalization(f, c, d); break;
    case FourCC("coll"): DescribeCollision(f, c, d); break;
    case FourCC("prim"): DescribePrimitives(f, c, d); break;
    case FourCC("gmod"): DescribeGmod(f, c, d); break;
    case FourCC("path"): DescribePath(f, c, d); break;
    case FourCC("plan"): DescribePlan(f, c, d); break;
    case FourCC("tern"): DescribeTerrain(f, c, d); break;
    case FourCC("font"): DescribeFont(f, c, d); break;
    case FourCC("SHDR"): DescribeShader(f, c, d); break;
    case FourCC("zaf_"): case FourCC("zaa_"): DescribeAnim(f, c, d); break;
    default:
        if (const Chunk* bank = SoundBankOf(c)) DescribeSoundBank(f, bank, d);
        else if (c->IsSound()) Summary(f, c, d);
        break;
    }
    if (IsConfigChunk(c->id)) {
        std::string name = ConfigName(f, c);
        d.props.push_back({"Name", name});
        int entries = 0;
        std::string body;
        ConfigText(f, c, 0, body, entries);
        d.props.push_back({"Entries", std::to_string(entries)});
        d.text = "// " + TypeName(c) + " \"" + name + "\" (reconstructed; parameter names are hashed in the .lvl)\n\n" + body;
    } else if ((c->id == FourCC("SCOP") || c->id == FourCC("DATA")) && ConfigRoot(c)) {
        int entries = 0;
        std::string body;
        if (c->id == FourCC("DATA")) {
            Reader r = f.Body(c);
            uint32_t h = r.U32();
            uint32_t n = r.U8();
            d.props.push_back({"Parameter", HashNameAndValue(h)});
            const uint8_t* vals = r.Ptr();
            size_t tail = r.Left();
            for (uint32_t i = 0; i < n && (i + 1) * 4 <= tail; ++i)
                d.props.push_back({"Value " + std::to_string(i + 1), ConfigValue(vals, tail, i, n)});
        } else {
            ConfigText(f, c, 0, body, entries);
            d.text = body;
        }
    } else if (c->id == FourCC("PROP") && c->dataSize >= 4 && c->parent && c->parent->id != FourCC("path")) {
        Reader r = f.Body(c);
        uint32_t h = r.U32();
        d.props.push_back({"Property", HashNameAndValue(h)});
        d.props.push_back({"Value", r.CStr()});
    } else if (c->id == FourCC("XFRM") && c->dataSize >= 48) {
        float m[12];
        ReadXfrm(f, c, m);
        d.props.push_back({"Transform", XfrmText(m)});
        for (int i = 0; i < 3; ++i) d.props.push_back({"Row " + std::to_string(i + 1), Vec3(m + 3 * i)});
        d.props.push_back({"Translation", Vec3(m + 9)});
    } else if (c->id == FourCC("VBUF") && c->dataSize >= 12) {
        Reader r = f.Body(c);
        uint32_t n = r.U32(), stride = r.U32(), fl = r.U32();
        d.props.push_back({"Vertices", std::to_string(n)});
        d.props.push_back({"Stride", std::to_string(stride)});
        d.props.push_back({"Flags", Hex32(fl) + "  " + VertexFlags(fl)});
        if (!(fl & 0x1000) && (fl & 0x2) && stride >= 12) {
            d.text += "first vertices (position):\n";
            for (uint32_t i = 0; i < n && i < 64 && 12 + (i + 1) * stride <= c->dataSize; ++i) {
                float v[3];
                std::memcpy(v, f.BodyPtr(c) + 12 + i * stride, 12);
                d.text += Fmt("%4u  ", i) + Vec3(v) + "\n";
            }
        }
    } else if (c->id == FourCC("IBUF") && c->dataSize >= 4) {
        Reader r = f.Body(c);
        uint32_t n = r.U32();
        d.props.push_back({"Indices", std::to_string(n)});
        for (uint32_t i = 0; i < n && i < 512 && r.Left() >= 2; ++i) d.text += std::to_string(r.U16()) + ((i % 16) == 15 ? "\n" : " ");
    } else if (c->children.empty() && c->dataSize) {
        std::string s = f.StringOf(c);
        if (IsTextual(s) && s.size() + 4 >= c->dataSize) d.props.push_back({"String", s});
        auto list = StringList(f, c);
        if (list.size() > 1) {
            bool allText = true;
            int longOnes = 0;
            for (auto& x : list) { allText &= x.empty() || IsTextual(x); longOnes += x.size() >= 2; }
            allText &= longOnes * 2 >= int(list.size());
            if (allText)
                for (size_t i = 0; i < list.size(); ++i) d.text += std::to_string(i) + ": " + list[i] + "\n";
        }
    }
    if (d.preview == PreviewKind::None && EnclosingOf(c, FourCC("modl")) && c->id != FourCC("modl")) d.preview = PreviewKind::Model;
    if (d.preview == PreviewKind::None && SoundBankOf(c)) d.preview = PreviewKind::Sound;
    if (d.preview == PreviewKind::None && EnclosingOf(c, FourCC("tex_"))) d.preview = PreviewKind::Texture;
    return d;
}

// ---- texture extraction ------------------------------------------------------------------
std::vector<TexLevel> TextureFormats(const File& f, const Chunk* tex) {
    std::vector<TexLevel> v;
    if (!tex) return v;
    for (auto& ch : tex->children) {
        if (ch->id != FourCC("FMT_")) continue;
        const Chunk* info = ch->Child(FourCC("INFO"));
        if (!info || info->dataSize < 16) continue;
        Reader r = f.Body(info);
        TexLevel l;
        l.fmt = ch.get();
        l.format = r.U32();
        l.width = r.U16();
        l.height = r.U16();
        l.depth = r.U16();
        l.mips = r.U16();
        l.type = int(r.U32() & 0xff);
        v.push_back(l);
    }
    if (v.empty()) {   // Xbox layout
        const Chunk* info = tex->Child(FourCC("INFO"));
        const Chunk* body = tex->Child(FourCC("BODY"));
        if (info && body && info->dataSize >= 20) {
            Reader r = f.Body(info);
            TexLevel l;
            l.width = r.U16();
            l.height = r.U16();
            l.depth = r.U16();
            l.mips = r.U16();
            l.type = int(r.U32() & 0xff);
            l.xboxFormat = r.U32();
            l.format = XboxToPcFormat(l.xboxFormat, l.swizzled);
            l.xboxBody = body;
            l.faces = l.type == 2 ? 6 : 1;
            v.push_back(l);
        }
    }
    return v;
}

std::string TexFormatName(const TexLevel& L) {
    return L.xboxBody ? XboxFormatName(L.xboxFormat) : D3DFormatName(L.format);
}

static size_t XboxMipSize(const TexLevel& L, int mip) {
    int w = std::max(1, L.width >> mip), h = std::max(1, L.height >> mip), d = std::max(1, L.depth >> mip);
    return SurfaceSize(L.format, w, h) * size_t(L.type == 3 ? d : 1);
}

bool TextureMip(const File& f, const TexLevel& L, int face, int mip, std::vector<uint8_t>& out) {
    out.clear();
    int w = std::max(1, L.width >> mip), h = std::max(1, L.height >> mip);
    size_t need = SurfaceSize(L.format, w, h);
    if (!need) return false;
    if (L.xboxBody) {
        if (face >= L.faces || mip >= std::max(1, L.mips)) return false;
        size_t faceSize = 0;
        for (int m = 0; m < std::max(1, L.mips); ++m) faceSize += XboxMipSize(L, m);
        if (L.faces > 1) faceSize = (faceSize + 127) & ~size_t(127);   // cube faces start 128-aligned
        size_t off = faceSize * size_t(face);
        for (int m = 0; m < mip; ++m) off += XboxMipSize(L, m);
        if (off + need > L.xboxBody->dataSize) return false;
        const uint8_t* src = f.BodyPtr(L.xboxBody) + off;
        if (L.swizzled) {
            out.resize(need);
            Unswizzle(src, out.data(), w, h, BytesPerPixel(L.format));
        } else {
            out.assign(src, src + need);
        }
        return true;
    }
    if (!L.fmt) return false;
    int fi = 0;
    for (auto& fc : L.fmt->children) {
        if (fc->id != FourCC("FACE")) continue;
        if (fi++ != face) continue;
        int li = 0;
        for (auto& lv : fc->children) {
            if (lv->id != FourCC("LVL_")) continue;
            uint32_t m = uint32_t(li++);
            if (const Chunk* i = lv->Child(FourCC("INFO")); i && i->dataSize >= 4) m = f.Body(i).U32();
            if (m != uint32_t(mip)) continue;
            const Chunk* body = lv->Child(FourCC("BODY"));
            if (!body || body->dataSize < need) return false;
            const uint8_t* src = f.BodyPtr(body);
            out.assign(src, src + need);
            return true;
        }
    }
    return false;
}

bool DecodeTextureFor(const File& f, const Chunk* sel, Image& out, std::string& desc, std::string& err) {
    const Chunk* tex = EnclosingOf(sel, FourCC("tex_"));
    if (!tex) { err = "not inside a texture"; return false; }
    auto formats = TextureFormats(f, tex);
    if (formats.empty()) { err = "texture has no formats"; return false; }
    if (formats[0].xboxBody) {
        const TexLevel& X = formats[0];
        if (!X.format) { err = "unsupported " + XboxFormatName(X.xboxFormat); return false; }
        std::vector<uint8_t> data;
        if (!TextureMip(f, X, 0, 0, data)) { err = "Xbox texture data too small"; return false; }
        desc = f.NameOf(tex) + "  " + XboxFormatName(X.xboxFormat) + "  " + std::to_string(X.width) + " x " + std::to_string(X.height);
        return DecodeSurface(X.format, X.width, X.height, data.data(), data.size(), out, err);
    }
    const Chunk* fmtSel = EnclosingOf(sel, FourCC("FMT_"));
    const TexLevel* L = &formats[0];
    for (auto& l : formats)
        if (l.fmt == fmtSel) L = &l;
    const Chunk* lvlSel = EnclosingOf(sel, FourCC("LVL_"));
    const Chunk* faceSel = EnclosingOf(sel, FourCC("FACE"));
    if (lvlSel && EnclosingOf(lvlSel, FourCC("FMT_")) != L->fmt) lvlSel = nullptr;
    if (!lvlSel) {
        const Chunk* face = faceSel && faceSel->parent == L->fmt ? faceSel : L->fmt->Child(FourCC("FACE"));
        if (face) lvlSel = face->Child(FourCC("LVL_"));
    }
    if (!lvlSel) { err = "no mip data"; return false; }
    uint32_t mip = 0;
    if (const Chunk* i = lvlSel->Child(FourCC("INFO")); i && i->dataSize >= 4) mip = f.Body(i).U32();
    const Chunk* body = lvlSel->Child(FourCC("BODY"));
    if (!body) { err = "mip has no BODY"; return false; }
    int w = std::max(1, L->width >> mip), h = std::max(1, L->height >> mip);
    desc = f.NameOf(tex) + "  " + D3DFormatName(L->format) + "  " + std::to_string(w) + " x " + std::to_string(h) + "  mip " + std::to_string(mip);
    return DecodeSurface(L->format, w, h, f.BodyPtr(body), body->dataSize, out, err);
}

bool ExportTextureDds(const File& f, const Chunk* tex, const std::wstring& path, std::string& err) {
    auto formats = TextureFormats(f, tex);
    if (formats.empty()) { err = "texture has no formats"; return false; }
    const TexLevel& L = formats[0];
    std::vector<std::pair<const uint8_t*, size_t>> levels;
    int faces = 0;
    if (L.xboxBody) {
        if (!L.format) { err = "unsupported " + XboxFormatName(L.xboxFormat); return false; }
        std::vector<std::vector<uint8_t>> store;
        for (int fc = 0; fc < L.faces; ++fc)
            for (int m = 0; m < std::max(1, L.mips); ++m) {
                store.emplace_back();
                if (!TextureMip(f, L, fc, m, store.back())) { err = "Xbox texture data too small"; return false; }
            }
        for (auto& b : store) levels.push_back({b.data(), b.size()});
        if (!WriteDds(path, L.format, L.width, L.height, std::max(1, L.mips), L.faces, levels)) { err = "could not write DDS"; return false; }
        return true;
    }
    for (auto& face : L.fmt->children) {
        if (face->id != FourCC("FACE")) continue;
        ++faces;
        for (auto& lv : face->children)
            if (lv->id == FourCC("LVL_"))
                if (const Chunk* b = lv->Child(FourCC("BODY"))) levels.push_back({f.BodyPtr(b), b->dataSize});
    }
    if (!WriteDds(path, L.format, L.width, L.height, std::max(1, L.mips), faces, levels)) {
        err = "could not write DDS (format " + D3DFormatName(L.format) + ")";
        return false;
    }
    return true;
}

} // namespace lvl
