// Sound.cpp - sound banks / stream lists. These chunks use FNV hashes instead of 4-char ids:
//   SoundBankList / StreamList  -> SampleBank / Stream -> Info (key/value header) + Data (samples)
#include "Decode.h"
#include "Hash.h"

#include <algorithm>
#include <cstring>

namespace lvl {

namespace {
constexpr uint32_t kInfo = 0x0fb40705, kData = 0xd872e2a5;
constexpr uint32_t kName = 0x8d39bde6, kFormat = 0xb99d8552, kNumChannels = 0x7816084b, kSize = 0x23a0d95c;
constexpr uint32_t kSample = 0x96e382a7, kSampleEnd = 0x2e789fb4, kSegmentInfo = 0xb969be96;
constexpr uint32_t kId = 0x37386ae0, kFrequency = 0x2fb31c01, kSizeSamples = 0x1d48feef, kPadding = 0x809608b6;
constexpr uint32_t kNumSegments = 0x40fbdebd, kSampleInfo = 0x8ebf7143;   // SampleInfo: list marker without a value (Xbox banks)

const int kImaIndex[16] = {-1, -1, -1, -1, 2, 4, 6, 8, -1, -1, -1, -1, 2, 4, 6, 8};
const int kImaStep[89] = {
    7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97, 107, 118,
    130, 143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796, 876, 963, 1060,
    1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358, 5894, 6484,
    7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767};

struct ImaState {
    int pred = 0, index = 0;
    int16_t Step(int nib) {
        int step = kImaStep[index];
        int diff = step >> 3;
        if (nib & 1) diff += step >> 2;
        if (nib & 2) diff += step >> 1;
        if (nib & 4) diff += step;
        if (nib & 8) diff = -diff;
        pred = std::max(-32768, std::min(32767, pred + diff));
        index = std::max(0, std::min(88, index + kImaIndex[nib & 15]));
        return int16_t(pred);
    }
};

// Xbox ADPCM: per channel 36-byte blocks of 64 samples; stereo blocks are interleaved in
// 4-byte groups after both 4-byte headers (same layout as IMA ADPCM in WAV files).
void DecodeXboxAdpcm(const uint8_t* p, size_t n, int ch, std::vector<int16_t>& out) {
    size_t block = 36 * size_t(ch);
    for (size_t b = 0; b + block <= n; b += block) {
        const uint8_t* q = p + b;
        ImaState st[2];
        for (int c = 0; c < ch; ++c) {
            st[c].pred = int16_t(q[c * 4] | (q[c * 4 + 1] << 8));
            st[c].index = std::min(88, int(q[c * 4 + 2]));
        }
        const uint8_t* data = q + 4 * ch;
        std::vector<int16_t> s[2];
        for (int g = 0; g < 8; ++g)
            for (int c = 0; c < ch; ++c) {
                const uint8_t* grp = data + (size_t(g) * ch + c) * 4;
                for (int k = 0; k < 4; ++k) {
                    s[c].push_back(st[c].Step(grp[k] & 15));
                    s[c].push_back(st[c].Step(grp[k] >> 4));
                }
            }
        for (size_t i = 0; i < s[0].size(); ++i)
            for (int c = 0; c < ch; ++c) out.push_back(s[c][i]);
    }
}

void Put32(std::vector<uint8_t>& v, uint32_t x) { for (int i = 0; i < 4; ++i) v.push_back(uint8_t(x >> (8 * i))); }
void Put16(std::vector<uint8_t>& v, uint16_t x) { v.push_back(uint8_t(x)); v.push_back(uint8_t(x >> 8)); }

} // namespace

std::string SoundFormatName(uint32_t fmt) {
    switch (fmt) {
    case 1: return "1 (PCM 8-bit?)";
    case 2: return "2 (PCM 16-bit)";
    case 4: return "4 (Xbox ADPCM)";
    case 5: return "5 (Xbox ADPCM)";
    default: return std::to_string(fmt);
    }
}

const Chunk* SoundBankOf(const Chunk* c) {
    for (; c && c->IsSound(); c = c->parent)
        for (auto& ch : c->children)
            if (ch->id == kInfo) return c;
    return nullptr;
}

bool ParseSoundBank(const File& f, const Chunk* bankIn, SoundBank& out, std::string& err) {
    const Chunk* bank = SoundBankOf(bankIn);
    if (!bank) { err = "no Info chunk"; return false; }
    const Chunk* info = nullptr;
    const Chunk* data = nullptr;
    for (auto& ch : bank->children) {
        if (ch->id == kInfo) info = ch.get();
        if (ch->id == kData) data = ch.get();
    }
    out = SoundBank{};
    Reader r = f.Body(info);
    SoundSample* cur = nullptr;
    while (r.Left() >= 4) {
        uint32_t key = r.U32();
        if (key == kSample) { out.samples.emplace_back(); cur = &out.samples.back(); continue; }
        if (key == kSampleEnd) { cur = nullptr; continue; }
        if (key == kSegmentInfo || key == kSampleInfo) continue;
        if (key == 0) break;   // zero padding after the last entry
        if (r.Left() < 4) break;
        uint32_t v = r.U32();
        if (cur) {
            switch (key) {
            case kId: cur->id = v; break;
            case kFrequency: cur->frequency = v; break;
            case kSize: cur->size = v; break;
            case kSizeSamples: cur->frames = v; break;
            case kPadding: cur->padding = v; break;
            default: break;
            }
        } else {
            switch (key) {
            case kName: out.name = v; break;
            case kFormat: out.format = v; break;
            case kNumChannels: out.channels = std::max<uint32_t>(1, std::min<uint32_t>(v, 2)); break;
            case kSize: out.header.push_back({"Data size", FormatSize(v)}); break;
            case kNumSegments: out.header.push_back({"NumSegments", std::to_string(v)}); break;
            default: out.header.push_back({HashName(key), std::to_string(v)}); break;
            }
        }
    }
    size_t pos = data ? data->dataOffset : 0, end = data ? data->dataOffset + data->dataSize : 0;
    for (auto& s : out.samples) {
        s.fileOffset = pos;
        pos += size_t(s.size) + s.padding;
        if (pos > end) s.fileOffset = 0;   // out of range: not playable
    }
    return true;
}

bool MakeWav(const File& f, const SoundBank& bank, const SoundSample& s, std::vector<uint8_t>& wav, std::string& err) {
    if (!s.fileOffset || s.fileOffset + s.size > f.Bytes().size()) { err = "sample data is outside the bank"; return false; }
    const uint8_t* p = f.Bytes().data() + s.fileOffset;
    int ch = int(bank.channels);
    std::vector<int16_t> pcm;
    bool adpcm = bank.format == 4 || bank.format == 5 || (s.frames && size_t(s.size) * 2 < size_t(s.frames) * ch);
    if (adpcm) {
        DecodeXboxAdpcm(p, s.size, ch, pcm);
        if (s.frames && pcm.size() > size_t(s.frames) * ch) pcm.resize(size_t(s.frames) * ch);
    } else {
        pcm.resize(s.size / 2);
        std::memcpy(pcm.data(), p, pcm.size() * 2);
    }
    uint32_t rate = s.frequency ? s.frequency : 22050;
    uint32_t bytes = uint32_t(pcm.size() * 2);
    wav.clear();
    wav.reserve(44 + bytes);
    Put32(wav, FourCC("RIFF"));
    Put32(wav, 36 + bytes);
    Put32(wav, FourCC("WAVE"));
    Put32(wav, FourCC("fmt "));
    Put32(wav, 16);
    Put16(wav, 1);
    Put16(wav, uint16_t(ch));
    Put32(wav, rate);
    Put32(wav, rate * 2 * ch);
    Put16(wav, uint16_t(2 * ch));
    Put16(wav, 16);
    Put32(wav, FourCC("data"));
    Put32(wav, bytes);
    const uint8_t* pb = reinterpret_cast<const uint8_t*>(pcm.data());
    wav.insert(wav.end(), pb, pb + bytes);
    return true;
}

} // namespace lvl
