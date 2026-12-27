// The game's own file formats: stages, pictures, characters, moves, the opening film's models. Worked out from the game's
// program and its memory while it runs. Part of maker.cpp.
#pragma once
#include "disc.h"

#include <array>
#include <cfenv>
#include <cmath>

using Mat3 = std::array<std::array<double, 3>, 3>;
using Mat4 = std::array<std::array<double, 4>, 4>;
constexpr double kFlip[3] = {1.0, -1.0, -1.0};

inline Mat3 operator*(const Mat3& a, const Mat3& b)
{
    Mat3 m{};
    for (int i = 0; i < 3; ++i) for (int j = 0; j < 3; ++j) m[i][j] = a[i][0] * b[0][j] + a[i][1] * b[1][j] + a[i][2] * b[2][j];
    return m;
}
inline Mat4 operator*(const Mat4& a, const Mat4& b)
{
    Mat4 m{};
    for (int i = 0; i < 4; ++i) for (int j = 0; j < 4; ++j) m[i][j] = a[i][0] * b[0][j] + a[i][1] * b[1][j] + a[i][2] * b[2][j] + a[i][3] * b[3][j];
    return m;
}
constexpr Mat4 kSame{{{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {0, 0, 0, 1}}};

// ---------------------------------------------------------------- draw packets (.obj .ob2 .ob3 .van)
struct Strip {
    int tex = -1; // -1: no picture
    uint64_t clamp = 0;
    uint32_t prim = 0;
    std::vector<float> pos, nrm, col, uv;
    size_t corners() const { return pos.size() / 3; }
    std::vector<uint32_t> triangles() const
    {
        std::vector<uint32_t> t;
        const uint32_t n = uint32_t(corners());
        if ((prim & 7) == 3) { for (uint32_t i = 0; i + 2 < n; i += 3) t.insert(t.end(), {i, i + 1, i + 2}); return t; }
        for (uint32_t i = 0; i + 2 < n; ++i) if (i & 1) t.insert(t.end(), {i + 1, i, i + 2}); else t.insert(t.end(), {i, i + 1, i + 2});
        return t;
    }
};
inline size_t packets(Data b, size_t off, uint32_t count, std::vector<Strip>& out)
{
    for (uint32_t k = 0; k < count; ++k) {
        size_t p = off + 24;
        const size_t end = off + 16 + size_t(b.u32(off)) * 16;
        Strip s;
        uint32_t n = 0;
        bool plain = false;
        std::vector<float> places;
        const auto take = [&](size_t which) { return std::vector<float>(places.begin() + std::ptrdiff_t(which * n * 3), places.begin() + std::ptrdiff_t((which + 1) * n * 3)); };
        while (p + 4 <= end) {
            const uint32_t code = b.u32(p), command = code >> 24 & 0x7F, num = code >> 16 & 0xFF;
            p += 4;
            if (command == 0x00 || command == 0x01 || command == 0x17 || command == 0x14 || command == 0x10 || command == 0x11) continue;
            if (command == 0x6C) {
                const auto q = [&](uint32_t i, uint32_t w) { return b.u32(p + size_t(i) * 16 + w * 4); };
                for (uint32_t i = 0; i < num;) {
                    if (q(i, 2) == 0xE && q(i, 1) == 0x10000000) {
                        const uint32_t many = q(i, 0) & 0x7FFF;
                        for (uint32_t a = i + 1; a <= i + many; ++a) {
                            if (q(a, 2) == 9) s.clamp = uint64_t(q(a, 0)) | uint64_t(q(a, 1)) << 32;
                            else if (q(a, 2) == 7) s.tex = int(q(a, 0));
                        }
                        i += 1 + many;
                    } else {
                        if ((q(i, 2) == 0x412 || q(i, 2) == 0x41) && (q(i, 1) >> 28 == 2 || q(i, 1) >> 28 == 3)) { n = q(i, 0) & 0x7FFF; s.prim = q(i, 1) >> 15 & 0x7FF; plain = q(i, 2) == 0x41; }
                        ++i;
                    }
                }
                p += size_t(num) * 16;
            } else if (command == 0x68) {
                if (num != 3 * n) throw Fault("an unknown model format");
                places = b.floats(p, size_t(num) * 3); p += size_t(num) * 12;
                if (plain) { Strip r; r.prim = s.prim; r.pos = take(0); r.nrm = take(1); r.col = take(2); r.uv.assign(size_t(n) * 2, 0.0f); out.push_back(std::move(r)); places.clear(); }
            } else if (command == 0x64) {
                if (num != n || places.size() != size_t(n) * 9) throw Fault("an unknown model format");
                Strip r = s; r.pos = take(0); r.nrm = take(1); r.col = take(2); r.uv = b.floats(p, size_t(n) * 2); p += size_t(n) * 8;
                out.push_back(std::move(r)); places.clear();
            } else throw Fault("an unknown model format");
        }
        off = end;
    }
    return off;
}
struct Axis { int mode, low, high; };
inline std::array<Axis, 2> clampOf(uint64_t c) { return {Axis{int(c & 3), int(c >> 4 & 1023), int(c >> 14 & 1023)}, Axis{int(c >> 2 & 3), int(c >> 24 & 1023), int(c >> 34 & 1023)}}; }

// ---------------------------------------------------------------- pictures
struct Picture {
    int width = 0, height = 0;
    bool halves = false; // TIM2: 128 = opaque
    Bytes dots;          // RGBA
    void doubleAlpha() { if (halves) for (size_t i = 3; i < dots.size(); i += 4) dots[i] = uint8_t(std::min(dots[i] * 2, 255)); }
};
inline uint8_t five(uint16_t w, int shift) { return uint8_t((w >> shift & 31) * 255 / 31); }
inline void put(uint8_t* to, uint16_t w, uint8_t alpha) { to[0] = five(w, 0); to[1] = five(w, 5); to[2] = five(w, 10); to[3] = alpha; }

inline Picture tim2(Data b, size_t o)
{
    const size_t p = o + (b.u8(o + 5) ? 0x80 : 0x10);
    const uint32_t bytes = b.u32(p + 8), head = b.u16(p + 12), colours = b.u16(p + 14);
    const int palette = b.u8(p + 18), type = b.u8(p + 19);
    Picture out{b.u16(p + 20), b.u16(p + 22), true, {}};
    const size_t image = p + head, colourAt = image + bytes, dots = size_t(out.width) * size_t(out.height);
    out.dots.resize(dots * 4);
    if (type == 1) { const auto w = b.words(image, dots); for (size_t i = 0; i < dots; ++i) put(&out.dots[i * 4], w[i], w[i] >> 15 ? 0 : 255); return out; }
    if (type == 3) { std::memcpy(out.dots.data(), b.span(image, dots * 4), dots * 4); return out; }
    std::vector<std::array<uint8_t, 4>> pal(std::max<size_t>(colours, 256));
    if ((palette & 0x1F) == 3) std::memcpy(pal.data(), b.span(colourAt, size_t(colours) * 4), size_t(colours) * 4);
    else { const auto w = b.words(colourAt, colours); for (size_t i = 0; i < w.size(); ++i) put(pal[i].data(), w[i], w[i] >> 15 ? 0 : 255); }
    if (type == 5 && !(palette & 0x80)) { auto q = pal; for (size_t i = 0; i < pal.size(); ++i) q[i] = pal[(i & ~size_t(0x18)) | (i & 8) << 1 | (i & 0x10) >> 1]; pal = q; }
    const uint8_t* in = b.span(image, type == 5 ? dots : dots / 2);
    for (size_t i = 0; i < dots; ++i) std::memcpy(&out.dots[i * 4], pal[type == 5 ? in[i] : in[i / 2] >> (i & 1 ? 4 : 0) & 15].data(), 4);
    return out;
}
inline Picture tim(Data b, size_t o)
{
    if (b.u32(o) != 0x10) throw Fault("an unknown picture format");
    const uint32_t flags = b.u32(o + 4), mode = flags & 7;
    size_t p = o + 8;
    std::vector<uint16_t> colours;
    if (flags & 8) { colours = b.words(p + 12, size_t(b.u16(p + 8)) * b.u16(p + 10)); p += b.u32(p) & ~3u; }
    const int w = b.u16(p + 8), h = b.u16(p + 10);
    Picture out{mode == 2 ? w : mode == 1 ? w * 2 : w * 4, h, false, {}};
    const size_t dots = size_t(out.width) * size_t(h);
    out.dots.resize(dots * 4);
    const uint8_t* in = b.span(p + 12, size_t(w) * size_t(h) * 2);
    for (size_t i = 0; i < dots; ++i) {
        uint16_t c = 0;
        if (mode == 2) std::memcpy(&c, in + i * 2, 2);
        else { const size_t k = mode == 1 ? in[i] : size_t(in[i / 2] >> (i & 1 ? 4 : 0) & 15); if (k >= colours.size()) throw Fault("an unknown picture format"); c = colours[k]; }
        put(&out.dots[i * 4], c, c >> 15 ? 0 : 255);
    }
    return out;
}
inline std::map<int, Picture> tis(Data b)
{
    std::map<int, Picture> out;
    for (uint32_t i = 0; i < b.u32(0); ++i) {
        const size_t r = 4 + size_t(i) * 16;
        const uint32_t at = b.u32(r + 4);
        const int number = b.u16(r + 8), kind = b.u16(r + 12);
        if (kind != 5) out[number] = kind == 6 ? tim2(b, at) : tim(b, at); // (5: a smaller copy of the one before)
    }
    return out;
}
// Any TIM: palette indexes or 15-bit colours, with every palette. found = false: no TIM here.
struct Plain { bool found = false, colours = false; int width = 0, height = 0; std::vector<uint16_t> dots; std::vector<std::vector<uint16_t>> palettes; size_t end = 0; };
inline Plain timAt(Data b, size_t o)
{
    Plain t;
    if (o + 20 > b.n) return t;
    const uint32_t flags = b.u32(o + 4), mode = flags & 7;
    if (b.u32(o) != 0x10 || flags & ~0xFu || mode > 2 || (mode < 2) != bool(flags & 8)) return t;
    size_t p = o + 8;
    if (flags & 8) {
        const uint32_t length = b.u32(p), k = mode == 0 ? 16 : 256;
        if (length > 300000 || p + length > b.n || length < 12 + 2 * k) return t;
        for (uint32_t i = 0; i < (length - 12) / 2 / k; ++i) t.palettes.push_back(b.words(p + 12 + size_t(i) * k * 2, k));
        p += length & ~3u;
    }
    if (p + 12 > b.n) return t;
    const int64_t length = b.u32(p), w = b.u16(p + 8), h = b.u16(p + 10), rest = length - 12 - w * h * 2;
    if (!w || !h || w > 1024 || h > 1024 || p + 12 + size_t(w * h * 2) > b.n || rest < 0 || rest >= 64) return t;
    t.found = true; t.colours = mode == 2; t.height = int(h); t.width = int(mode == 2 ? w : mode == 1 ? w * 2 : w * 4); t.end = p + 12 + size_t(w * h * 2);
    if (mode == 2) { t.dots = b.words(p + 12, size_t(w * h)); return t; }
    const uint8_t* in = b.span(p + 12, size_t(w * h * 2));
    t.dots.resize(size_t(t.width) * size_t(h));
    for (size_t i = 0; i < t.dots.size(); ++i) t.dots[i] = mode == 1 ? in[i] : uint16_t(in[i / 2] >> (i & 1 ? 4 : 0) & 15);
    return t;
}

// ---------------------------------------------------------------- stages
inline std::string stageFile(int st, const std::string& kind) { return "stage" + std::to_string(st + 1) + "/" + kind; }
struct Placed { int model; uint32_t flags; std::array<double, 3> at; Mat4 matrix; bool pole; };
// sceVu0RotMatrix for rows: Z, then Y, then X.
inline Mat3 turned(const float* r)
{
    const double sx = std::sin(double(r[0])), sy = std::sin(double(r[1])), sz = std::sin(double(r[2])), cx = std::cos(double(r[0])), cy = std::cos(double(r[1])), cz = std::cos(double(r[2]));
    const Mat3 X{{{1, 0, 0}, {0, cx, sx}, {0, -sx, cx}}}, Y{{{cy, 0, -sy}, {0, 1, 0}, {sy, 0, cy}}}, Z{{{cz, sz, 0}, {-sz, cz, 0}, {0, 0, 1}}};
    return Z * Y * X;
}
// .gob: every object the game may draw, in its order, with the flags the game gives it (the same for all 10,921 in the memory of eight running
// battles, but for one that had been broken there).
inline std::vector<Placed> placed(Data b)
{
    std::vector<Placed> out;
    for (uint32_t i = 0; i < b.u32(12); ++i) {
        const Data r = b.part(16 + size_t(i) * 96, 96);
        const uint32_t f = r.u16(12), light = r.u8(20), type = r.u8(18), sub = r.u8(19);
        if (r.i16(2) != -1 || r.i16(8) != -1 || f & 1) continue;
        Placed o{r.u16(0), 0, {}, kSame, (f & 0x10) != 0};
        o.flags = (f & 2 ? 0 : 0x1000) | (f & 8 ? 0 : 0x2000) | (f & 4 ? 0x4000 : 0) | (f & 512 ? 0x8000 : 0) | (f & 16 ? 0x10000 : 0) | (light & 1) << 4 | (light & ~1u) << 6
            | (type == 3 || type == 4 || type == 6 || (type == 1 && sub == 5) ? 0x20000 : 0) | (type == 2 ? 0x400000 : 0);
        const std::vector<float> v = r.floats(24, 6);
        const Mat3 m = turned(&v[3]);
        for (int a = 0; a < 3; ++a) { o.at[size_t(a)] = v[size_t(a)]; o.matrix[3][size_t(a)] = v[size_t(a)]; for (int c = 0; c < 3; ++c) o.matrix[size_t(a)][size_t(c)] = m[size_t(a)][size_t(c)]; }
        out.push_back(o);
    }
    return out;
}
inline std::vector<std::vector<Strip>> ob2(Data b)
{
    std::vector<std::vector<Strip>> out(b.u32(0));
    for (size_t m = 0; m < out.size(); ++m) {
        const size_t o = b.u32(4 + m * 4);
        for (int k = 0; k < b.i32(o); ++k) {
            const uint32_t at = b.u32(o + 4 + size_t(k) * 8), flags = b.u32(o + 8 + size_t(k) * 8);
            if (!(flags & 0x30000000)) packets(b, o + at, flags & 255, out[m]);
        }
    }
    return out;
}
// .van: the cloth of flags as the game first draws it, in the space of its pole.
inline std::vector<std::vector<Strip>> van(Data b)
{
    std::vector<std::vector<Strip>> out(b.u32(0));
    for (size_t i = 0; i < out.size(); ++i) {
        const size_t o = b.u32(4 + i * 4);
        const uint32_t flags = b.u16(o), rows = b.u16(o + 0x10);
        const std::vector<float> v = b.floats(o + 0x14, 11);
        packets(b, o + b.u32(o + 4), b.u16(o + 2), out[i]);
        if (!rows) continue;
        const bool side = (flags & 0x200) != 0; // flies sideways; else it hangs
        const double step = double(side ? v[0] : v[1]) / rows, high = side ? 12.0 : 20.0, more = side ? 4.78 : 5.77, turn = side ? 0.0 : -0.19;
        std::vector<std::array<double, 2>> wave{{0, 0}};
        for (uint32_t r = 0; r < rows; ++r) { const double s = std::sin(r * more) * high; wave.push_back({wave.back()[0] + step - std::fabs(s) * 0.2, s}); }
        for (Strip& q : out[i]) for (size_t c = 0; c < q.corners(); ++c) {
            float *P = &q.pos[c * 3], *N = &q.nrm[c * 3];
            float& along = P[side ? 0 : 1];
            const auto& w = wave[size_t(std::clamp(int(std::nearbyint(along / float(step))), 0, int(rows)))];
            along = float(w[0]); P[2] = float(double(P[2]) + w[1]);
            if (turn != 0) {
                const double cs = std::cos(turn), sn = std::sin(turn);
                for (float* a : {P, N}) { const double y = a[1], z = a[2]; a[1] = float(y * cs - z * sn); a[2] = float(y * sn + z * cs); }
            }
            for (int a = 0; a < 3; ++a) P[a] += v[size_t(8 + a)];
        }
    }
    return out;
}
struct WaterLayer { int layer; std::vector<Strip> strips; };
inline std::vector<WaterLayer> ob3(Data b)
{
    std::vector<WaterLayer> out;
    for (uint32_t i = 0; i < b.u32(0); ++i) for (int k = 0; k < 3; ++k) {
        const size_t o = 0x64 + size_t(i) * 0x60 + size_t(k) * 0x20;
        if (const uint32_t many = b.u32(o + 0x1C)) { out.push_back({k, {}}); packets(b, b.u32(o + 0x18), many & 255, out.back().strips); }
    }
    return out;
}

// ---------------------------------------------------------------- characters: .PS2 models with bones, moves
struct BodyBatch {
    uint32_t prim = 0;
    int row = 0;
    uint64_t clamp = 0;
    std::vector<float> uv;                         // 2 a corner
    std::vector<std::array<uint16_t, 2>> bones;
    std::vector<std::array<float, 8>> pos, nrm;    // for both bones: x y z w, already multiplied by the weight
    std::vector<uint8_t> skip;                     // no triangle ends here
    size_t corners() const { return bones.size(); }
    std::vector<uint32_t> triangles() const
    {
        std::vector<uint32_t> t;
        const uint32_t n = uint32_t(corners());
        if ((prim & 7) == 3) { for (uint32_t i = 0; i + 2 < n; i += 3) t.insert(t.end(), {i, i + 1, i + 2}); return t; }
        for (uint32_t i = 2; i < n; ++i) if (!skip[i]) { if (i & 1) t.insert(t.end(), {i - 1, i - 2, i}); else t.insert(t.end(), {i - 2, i - 1, i}); }
        return t;
    }
};
struct BodyModel { std::vector<int32_t> parents; std::vector<std::array<float, 9>> rest; std::vector<BodyBatch> batches; }; // rest: turn, scale, move
inline BodyModel bodyModel(Data b)
{
    if (std::memcmp(b.span(0, 4), "PS2 ", 4) != 0) throw Fault("an unknown character format");
    BodyModel out;
    const size_t so = b.u32(4), mo = b.u32(8), n = b.u16(so);
    for (size_t i = 0; i < n; ++i) { out.parents.push_back(b.i32(so + 4 + i * 4)); std::array<float, 9> r; std::memcpy(r.data(), b.span(so + 4 + 8 * n + i * 36, 36), 36); out.rest.push_back(r); }
    size_t o = mo + 16;
    for (uint32_t block = 0; block < b.u32(mo); ++block) {
        const size_t end = o + 16 + size_t(b.u32(o + 4)) * 16;
        for (size_t p = o + 16; p < end;) {
            const uint32_t code = b.u32(p), command = code >> 24 & 0x7F;
            p += 4;
            if (command == 0 || command == 0x14) continue;
            if (command != 0x6C) throw Fault("an unknown character format");
            const Data q = b.part(p, size_t(code >> 16 & 255) * 16);
            p += q.n;
            const uint32_t many = q.u32(48) & 0x7FFF;
            BodyBatch s;
            s.prim = q.u32(52) >> 15 & 0x7FF; s.row = int((q.u32(36) >> 5 & 0x3FFF) / 2); s.clamp = uint64_t(q.u32(16)) | uint64_t(q.u32(20)) << 32;
            const bool rigid = q.u32(64 + 8) == 128;
            for (uint32_t i = 0; i < many; ++i) {
                const size_t row = 64 + size_t(i) * 16, v = 64 + size_t(many) * 16 + size_t(i) * (rigid ? 32 : 64);
                s.uv.push_back(q.f32(row)); s.uv.push_back(q.f32(row + 4));
                s.bones.push_back(rigid ? std::array<uint16_t, 2>{} : std::array<uint16_t, 2>{uint16_t(q.u32(row + 8) / 4), uint16_t(q.u32(row + 12) / 4)});
                std::array<float, 8> nr{}, ps{};
                std::memcpy(nr.data(), q.span(v, rigid ? 16 : 32), rigid ? 16 : 32);
                std::memcpy(ps.data(), q.span(v + (rigid ? 16 : 32), rigid ? 16 : 32), rigid ? 16 : 32);
                s.skip.push_back(nr[3] == 2048.0f); s.nrm.push_back(nr); s.pos.push_back(ps);
            }
            out.batches.push_back(std::move(s));
        }
        o += size_t(b.u32(o + 8)) * 16;
    }
    return out;
}
// World matrices of the rest pose. Bones turn about X, then Y, then Z.
inline std::vector<Mat4> restPose(const BodyModel& m)
{
    const size_t n = m.parents.size();
    std::vector<Mat4> own(n), world(n);
    std::vector<uint8_t> done(n);
    for (size_t k = 0; k < n; ++k) {
        const auto& r = m.rest[k];
        const double sx = std::sin(double(r[0])), sy = std::sin(double(r[1])), sz = std::sin(double(r[2])), cx = std::cos(double(r[0])), cy = std::cos(double(r[1])), cz = std::cos(double(r[2]));
        const Mat3 X{{{1, 0, 0}, {0, cx, sx}, {0, -sx, cx}}}, Y{{{cy, 0, -sy}, {0, 1, 0}, {sy, 0, cy}}}, Z{{{cz, sz, 0}, {-sz, cz, 0}, {0, 0, 1}}}, t = X * Y * Z;
        own[k] = kSame;
        for (size_t a = 0; a < 3; ++a) { own[k][3][a] = r[6 + a]; for (size_t c = 0; c < 3; ++c) own[k][a][c] = t[a][c]; }
    }
    const std::function<const Mat4&(size_t, int)> get = [&](size_t k, int depth) -> const Mat4& {
        if (depth > 200) throw Fault("an unknown character format");
        if (!done[k]) { const int p = m.parents[k]; world[k] = p < 0 || size_t(p) >= n ? own[k] : own[k] * get(size_t(p), depth + 1); done[k] = 1; }
        return world[k];
    };
    for (size_t k = 0; k < n; ++k) get(k, 0);
    return world;
}
// .MOT, .PM, .FA: the bytes of each motion, from its channel count on; empty where there is none.
inline std::vector<Data> motions(Data b)
{
    const uint32_t n = b.u32(0);
    size_t o = (4 + 4 * size_t(n) + 15) & ~size_t(15);
    std::vector<Data> out;
    for (uint32_t i = 0; i < n; ++i) {
        const uint32_t z = b.u32(4 + size_t(i) * 4);
        out.push_back(z > 16 && b.u32(o + 4) ? b.part(o + 4, (z & ~3u) - 4) : Data{});
        o += z & ~3u;
    }
    return out;
}

// ---------------------------------------------------------------- the opening film (DATA/SCENE.SDF): "TMD20050" models and their pictures
struct FilmStrip { std::vector<float> uv, inPlace, normal; std::vector<int32_t> index; std::vector<uint8_t> colour; bool shared = false; };
struct FilmPart { int tex = 0; uint32_t bone = 0; std::vector<FilmStrip> strips; };
struct FilmModel { std::vector<Mat4> bones; std::vector<float> places, normals; std::vector<FilmPart> parts; }; // bones: for columns
inline FilmModel filmModel(Data d)
{
    if (std::memcmp(d.span(0, 8), "TMD20050", 8) != 0) throw Fault("an unknown film model");
    FilmModel out;
    size_t o = size_t(d.u32(0x14)) * 16;
    for (uint32_t k = 0; k < d.u32(0x10); ++k) {
        const int parent = d.i16(o + 4);
        const uint32_t many = d.u32(o + 12);
        const std::vector<float> s = d.floats(o + 0x10, 12), v = d.floats(o + 0x40, size_t(many) * 8);
        for (uint32_t i = 0; i < many; ++i) for (size_t a = 0; a < 3; ++a) { out.places.push_back(v[i * 8 + a]); out.normals.push_back(v[i * 8 + 4 + a]); }
        const double cx = std::cos(double(s[4])), sx = std::sin(double(s[4])), cy = std::cos(double(s[5])), sy = std::sin(double(s[5])), cz = std::cos(double(s[6])), sz = std::sin(double(s[6]));
        const Mat3 X{{{1, 0, 0}, {0, cx, -sx}, {0, sx, cx}}}, Y{{{cy, 0, sy}, {0, 1, 0}, {-sy, 0, cy}}}, Z{{{cz, -sz, 0}, {sz, cz, 0}, {0, 0, 1}}}, t = Z * Y * X;
        Mat4 m = kSame;
        for (size_t a = 0; a < 3; ++a) { m[a][3] = s[8 + a]; for (size_t c = 0; c < 3; ++c) m[a][c] = t[a][c] * s[c]; }
        out.bones.push_back(parent >= 0 && size_t(parent) < k ? out.bones[size_t(parent)] * m : m);
        o += size_t(d.u32(o)) * 16;
    }
    for (uint32_t k = 0; k < d.u32(0x28); ++k) {
        const size_t e = size_t(d.u32(0x2C)) * 16 + size_t(k) * 16, end = size_t(d.u32(e)) * 16 + size_t(d.u32(e + 4)) * 16;
        FilmPart part{d.u16(e + 14), d.u32(e + 8) >> 16, {}};
        for (size_t p = size_t(d.u32(e)) * 16; p < end && d.u8(p + 3) == 0x6C;) {
            const size_t n = d.u32(p + 4) & 0x7FFF;
            size_t q = p + 20;
            FilmStrip s;
            if (d.u8(q + 3) != 0x64) throw Fault("an unknown film model");
            s.uv = d.floats(q + 4, n * 2); q += 4 + n * 8;
            if (d.u8(q + 3) != 0x6E) throw Fault("an unknown film model");
            const uint8_t* c = d.span(q + 4, n * 4);
            s.colour.assign(c, c + n * 4); q += 4 + n * 4;
            const uint8_t kind = d.u8(q + 3);
            const size_t many = d.u8(q + 2);
            if (kind == 0x6C) { // with weights
                const std::vector<float> v = d.floats(q + 4, many * 4);
                q += 4 + many * 16;
                s.normal.assign(n * 3, 0.0f); s.inPlace.resize(n * 3);
                for (size_t i = 0; i < n; ++i) for (size_t a = 0; a < 3; ++a) s.inPlace[i * 3 + a] = v.at(i * 4 + a);
                if (d.u8(q + 3) == 0x68) { const size_t mn = d.u8(q + 2); const std::vector<float> r = d.floats(q + 4, mn * 3); std::copy_n(r.begin(), std::min(r.size(), n * 3), s.normal.begin()); q += 4 + mn * 12; }
            } else if (kind == 0x68) {
                const std::vector<float> v = d.floats(q + 4, many * 3);
                q += 4 + many * 12;
                if (many < n) throw Fault("an unknown film model");
                s.inPlace.assign(v.begin(), v.begin() + std::ptrdiff_t(n * 3)); s.normal.assign(n * 3, 0.0f);
                if (many >= 2 * n) std::copy_n(v.begin() + std::ptrdiff_t(n * 3), n * 3, s.normal.begin());
            } else {
                q = p + ((3 * n + 10) >> 2) * 16;
                s.shared = true; s.index.resize(n);
                std::memcpy(s.index.data(), d.span(q, n * 4), n * 4); q += n * 4;
            }
            part.strips.push_back(std::move(s));
            p = (q + 15) & ~size_t(15);
        }
        out.parts.push_back(std::move(part));
    }
    return out;
}
inline Picture filmPicture(Data d, int which)
{
    which = std::min(which, int(d.u32(0)) - 1);
    const size_t base = size_t(d.u32(4 + 4 * size_t(which))) * 16, levels = size_t(d.u16(base)) + 1;
    const uint32_t kind = d.u16(base + 4), colours = d.u16(base + 2);
    Picture out{d.u16(base + 8), d.u16(base + 10), true, {}};
    const size_t dots = size_t(out.width) * size_t(out.height), image = base + size_t(d.u32(base + 0x50)) * 16 + 16;
    out.dots.resize(dots * 4);
    if (kind == 0) std::memcpy(out.dots.data(), d.span(image, dots * 4), dots * 4);
    else {
        if ((kind != 0x13 && kind != 0x14) || !colours) throw Fault("an unknown film picture");
        const uint8_t* pal = d.span(base + size_t(d.u32(base + 0x50 + 4 * levels)) * 16 + 16, kind == 0x13 ? 1024 : 64);
        const uint8_t* in = d.span(image, kind == 0x13 ? dots : dots / 2);
        for (size_t i = 0; i < dots; ++i) {
            size_t k = kind == 0x13 ? in[i] : size_t(in[i / 2] >> (i & 1 ? 4 : 0) & 15);
            if (kind == 0x13) k = (k & ~size_t(0x18)) | (k & 8) << 1 | (k & 0x10) >> 1;
            std::memcpy(&out.dots[i * 4], pal + k * 4, 4);
        }
    }
    out.doubleAlpha();
    return out;
}
