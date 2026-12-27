// One .stage file from the game's own files: docs/files.md explains the format. No memory of a running battle is needed:
// light, fog and sky colours are worked out as the game does it (init_light_cof 213438, set_cof2light 2134C8, set_cof2light_fscn 294B40, init_stage_fog
// 2BBC90; the same numbers as in the memory of eight running battles). Gates and ships stand where the files put them. Part of maker.cpp.
#pragma once
#include "formats.h"

constexpr const char* kStageNames[8] = {"The Yellow Turban Rebellion", "Hu Lao Gate", "Guan Du", "Chang Ban", "Chi Bi", "He Fei", "Yi Ling", "Wu Zhang Plains"};

class StageMaker {
public:
    StageMaker(const Game& game, int stage) : g(game), st(stage), pictures(tis(g.file(stageFile(st, "pictures"))))
    {
        std::array<std::array<float, 3>, 4> c; // the stage's colour factors: people, objects, ground, far away
        for (uint32_t i = 0; i < 12; ++i) c[i / 3][i % 3] = g.number(uint32_t(0x33B040 + st * 48) + i * 4);
        lamps = g.file(stageFile(st, "light"));
        for (uint32_t a = 0; a < 3; ++a) {
            sunColour[a] = float(double(lamps.f32(16 + a * 4)) * c[1][a]);
            around[a] = float(double(lamps.f32(32 + a * 4)) * c[1][a]);
            ground[a] = float(double(g.number(0x3CC3A0 + a * 4)) * c[2][a]);
            sun[a] = lamps.f32(a * 4);
            const auto seen = [&](double v) { return std::trunc(std::clamp(double(float(v * c[3][a])), 0.0, 255.0)); };
            fog[a] = seen(g.program(uint32_t(0x370E30 + st * 4) + a, 1).u8(0)); sky[a] = seen(g.program(uint32_t(0x370E50 + st * 4) + a, 1).u8(0)); bright[a] = seen(128);
        }
        fogFrom = st == 3 ? 3500.0f : st == 2 || st == 4 || st == 6 || st == 7 ? 2500.0f : 4000.0f;
        shaded = g.number(0x3E04A8);
        for (uint32_t i = 0; i < 9; ++i) water[i / 3][i % 3] = g.number(uint32_t(0x350280 + st * 36) + i * 4);
    }
    void write(const fs::path& path)
    {
        build();
        std::vector<uint8_t> batches, corners;
        uint32_t first = 0, many = 0;
        const auto add = [](std::vector<uint8_t>& to, const auto& v) { const auto* p = reinterpret_cast<const uint8_t*>(&v); to.insert(to.end(), p, p + sizeof(v)); };
        for (const auto& [key, s] : soup) {
            const auto& [layer, picture, move] = key;
            const size_t n = s.C.size() / 9; // triangles
            std::vector<double> P(s.P.size());
            for (size_t i = 0; i < P.size(); ++i) P[i] = s.P[i] * (i % 3 ? -0.01 : 0.01);
            std::vector<std::pair<int, uint32_t>> order(n);
            for (size_t t = 0; t < n; ++t) {
                const double x = (P[t * 9] + P[t * 9 + 3] + P[t * 9 + 6]) / 3 * 100, z = (P[t * 9 + 2] + P[t * 9 + 5] + P[t * 9 + 8]) / 3 * 100;
                order[t] = {int(std::floor(x / 10000.0)) * 1000 + int(std::floor(-z / 10000.0)), uint32_t(t)};
            }
            std::sort(order.begin(), order.end());
            for (size_t a = 0; a < n;) {
                size_t b = a;
                std::array<float, 3> low{1e30f, 1e30f, 1e30f}, high{-1e30f, -1e30f, -1e30f};
                for (; b < n && order[b].first == order[a].first; ++b) for (size_t k = size_t(order[b].second) * 3; k < size_t(order[b].second) * 3 + 3; ++k) {
                    struct { float p[3], u[2]; uint8_t c[4]; } v;
                    for (size_t e = 0; e < 3; ++e) { v.p[e] = float(P[k * 3 + e]); low[e] = std::min(low[e], v.p[e]); high[e] = std::max(high[e], v.p[e]); v.c[e] = uint8_t(std::nearbyint(s.C[k * 3 + e])); }
                    v.u[0] = float(s.U[k * 2]); v.u[1] = float(s.U[k * 2 + 1]); v.c[3] = 128;
                    add(corners, v);
                }
                const uint32_t count = uint32_t(b - a) * 3;
                add(batches, int32_t(picture)); add(batches, int32_t(layer)); add(batches, first); add(batches, count); add(batches, low); add(batches, high);
                for (const double v : move) add(batches, float(v));
                first += count; ++many; a = b;
            }
        }
        std::ofstream f(path, std::ios::binary);
        const auto out = [&](const auto& v) { f.write(reinterpret_cast<const char*>(&v), sizeof(v)); };
        const auto all = [&](const Bytes& b) { f.write(reinterpret_cast<const char*>(b.data()), std::streamsize(b.size())); };
        std::map<int, Picture> clouds = tis(g.file(stageFile(st, "sky")));
        f.write("DW2STAGE", 8); out(uint32_t(1)); out(uint32_t(made.size())); out(many); out(first); out(uint32_t(clouds.size()));
        out(fogFrom / 100); out(50.0f);
        for (const double v : fog) out(float(v / 255));
        for (const double v : sky) out(float(v / 255));
        for (const double v : bright) out(float(v / 128));
        char name[64]{};
        std::memcpy(name, kStageNames[st], std::strlen(kStageNames[st]));
        out(name);
        for (const Made& m : made) { out(uint32_t(m.width)); out(uint32_t(m.height)); out(uint32_t(m.wrap[0])); out(uint32_t(m.wrap[1])); all(m.dots); }
        all(batches); all(corners);
        for (auto& [k, p] : clouds) { p.doubleAlpha(); out(uint32_t(p.width)); out(uint32_t(p.height)); out(uint32_t(0)); out(uint32_t(1)); all(p.dots); }
        if (!f.flush()) throw Fault("The files could not be written. Is the disk full? About 350 MB are needed.");
    }

private:
    using Move = std::array<double, 3>;
    struct Soup { std::vector<double> P, U, C; };
    struct Made { int width, height; std::array<int, 2> wrap; Bytes dots; };
    struct Cut { int number; std::array<double, 2> times, plus; };
    struct Light { std::array<double, 3> colour, way; };
    const Game& g;
    int st;
    std::map<int, Picture> pictures;
    Data lamps;
    std::array<double, 3> sunColour, around, ground, sun, fog, sky, bright;
    float fogFrom = 0;
    double shaded = 0;
    std::array<std::array<float, 3>, 3> water;
    std::map<std::tuple<int, int, Move>, Soup> soup; // layer, picture, movement
    std::vector<Made> made;
    std::map<std::pair<int, uint64_t>, Cut> cuts;

    // One picture for each way it is wrapped; parts of a picture (CLAMP modes 2 and 3) are cut out, so the card can wrap them.
    const Cut& cut(int tex, uint64_t clamp)
    {
        const auto known = cuts.find({tex, clamp});
        if (known != cuts.end()) return known->second;
        const auto found = pictures.find(tex);
        if (found == pictures.end()) throw Fault("a picture of a stage is missing");
        Picture a = found->second;
        a.doubleAlpha();
        Cut c{int(made.size()), {1, 1}, {0, 0}};
        std::array<int, 2> wrap{};
        a = cutOut(a, clamp, wrap, c.times, c.plus);
        bleed(a);
        made.push_back({a.width, a.height, wrap, std::move(a.dots)});
        return cuts[{tex, clamp}] = c;
    }

public:
    static Picture cutOut(const Picture& a, uint64_t clamp, std::array<int, 2>& wrap, std::array<double, 2>& times, std::array<double, 2>& plus)
    {
        const std::array<Axis, 2> axes = clampOf(clamp);
        const int size[2] = {a.width, a.height};
        int first[2] = {0, 0}, n[2] = {a.width, a.height};
        for (size_t k = 0; k < 2; ++k) {
            const auto [mode, low, high] = axes[k];
            if (mode < 2) { wrap[k] = mode; continue; }
            if (mode == 2) { first[k] = low % size[k]; n[k] = high - low + 1; wrap[k] = 1; plus[k] = double(-low) / n[k]; if (!low) plus[k] = 0; }
            else { first[k] = high % size[k]; n[k] = low + 1; wrap[k] = 0; }
            if (n[k] < 1) throw Fault("an unknown picture format");
            times[k] = double(size[k]) / n[k];
        }
        if (first[0] == 0 && first[1] == 0 && n[0] == a.width && n[1] == a.height) return a;
        Picture out{n[0], n[1], a.halves, {}};
        out.dots.resize(size_t(n[0]) * size_t(n[1]) * 4);
        for (int y = 0; y < n[1]; ++y) for (int x = 0; x < n[0]; ++x)
            std::memcpy(&out.dots[(size_t(y) * size_t(n[0]) + size_t(x)) * 4], &a.dots[(size_t((first[1] + y) % size[1]) * size_t(a.width) + size_t((first[0] + x) % size[0])) * 4], 4);
        return out;
    }

private:
    // See-through dots get the colour of their neighbours, so that smoothing does not draw a dark edge around leaves.
    static void bleed(Picture& a)
    {
        const int w = a.width, h = a.height;
        const size_t dots = size_t(w) * size_t(h);
        std::vector<uint8_t> solid(dots);
        size_t open = 0;
        for (size_t i = 0; i < dots; ++i) { solid[i] = a.dots[i * 4 + 3] > 0; open += !solid[i]; }
        if (!open || open == dots) return;
        std::vector<std::array<float, 3>> c(dots);
        for (size_t i = 0; i < dots; ++i) c[i] = {float(a.dots[i * 4]), float(a.dots[i * 4 + 1]), float(a.dots[i * 4 + 2])};
        for (int round = 0; round < 16 && open; ++round) {
            std::vector<std::pair<size_t, std::array<float, 3>>> next;
            for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) {
                const size_t i = size_t(y) * size_t(w) + size_t(x);
                if (solid[i]) continue;
                std::array<float, 3> sum{};
                float n = 0;
                for (const auto& [dy, dx] : {std::pair{0, 1}, {0, -1}, {1, 0}, {-1, 0}, {1, 1}, {1, -1}, {-1, 1}, {-1, -1}}) {
                    const size_t k = size_t((y - dy + h) % h) * size_t(w) + size_t((x - dx + w) % w);
                    if (solid[k]) { for (size_t e = 0; e < 3; ++e) sum[e] += c[k][e]; ++n; }
                }
                if (n > 0) next.push_back({i, {sum[0] / n, sum[1] / n, sum[2] / n}});
            }
            for (const auto& [i, v] : next) { c[i] = v; solid[i] = 1; }
            open -= next.size();
        }
        for (size_t i = 0; i < dots; ++i) for (size_t e = 0; e < 3; ++e) a.dots[i * 4 + e] = uint8_t(std::nearbyint(c[i][e]));
    }
    // The VU1 stage programs: corner colour x (light x N.L + light from around), at most 255; 128 = 1.0.
    static std::array<double, 3> shade(const float* colour, const std::array<double, 3>& n, const std::vector<Light>& lights, const std::array<double, 3>& ambient)
    {
        std::array<double, 3> s = ambient;
        for (const Light& l : lights) {
            const double length = std::sqrt(l.way[0] * l.way[0] + l.way[1] * l.way[1] + l.way[2] * l.way[2]);
            if (length <= 0) continue;
            const double d = std::max(-(n[0] * (l.way[0] / length) + n[1] * (l.way[1] / length) + n[2] * (l.way[2] / length)), 0.0);
            for (size_t e = 0; e < 3; ++e) s[e] += d * l.colour[e];
        }
        for (size_t e = 0; e < 3; ++e) s[e] = std::clamp(colour[e] * s[e], 0.0, 255.0);
        return s;
    }
    void strips(const std::vector<Strip>& all, int layer, const std::vector<Light>& lights, const std::array<double, 3>& ambient, const Mat4* matrix = nullptr, const Move& move = {0, 0, 1})
    {
        for (const Strip& s : all) {
            const Cut c = cut(s.tex, s.clamp);
            Soup& to = soup[{layer, c.number, move}];
            const size_t n = s.corners();
            std::vector<std::array<double, 3>> P(n), C(n);
            for (size_t i = 0; i < n; ++i) {
                std::array<double, 3> p{s.pos[i * 3], s.pos[i * 3 + 1], s.pos[i * 3 + 2]}, v{s.nrm[i * 3], s.nrm[i * 3 + 1], s.nrm[i * 3 + 2]};
                if (matrix) {
                    const Mat4& m = *matrix;
                    std::array<double, 3> a, b;
                    for (size_t e = 0; e < 3; ++e) { a[e] = p[0] * m[0][e] + p[1] * m[1][e] + p[2] * m[2][e] + m[3][e]; b[e] = v[0] * m[0][e] + v[1] * m[1][e] + v[2] * m[2][e]; }
                    p = a; v = b;
                }
                P[i] = p; C[i] = shade(&s.col[i * 3], v, lights, ambient);
            }
            for (const uint32_t i : s.triangles()) {
                to.P.insert(to.P.end(), P[i].begin(), P[i].end()); to.C.insert(to.C.end(), C[i].begin(), C[i].end());
                for (size_t e = 0; e < 2; ++e) to.U.push_back(double(s.uv[i * 2 + e]) * c.times[e] + c.plus[e]);
            }
        }
    }
    void floor()
    {
        const Data b = g.file(stageFile(st, "ground"));
        constexpr size_t kGrid = 161;
        const auto at = [&](size_t z, size_t x) { return b.part((z * kGrid + x) * 24, 24); };
        struct Cell { size_t z, x; uint32_t tile; };
        std::map<std::pair<int, uint64_t>, std::vector<Cell>> cells;
        const size_t tiles = kGrid * kGrid * 24;
        for (size_t z = 0; z < 160; ++z) for (size_t x = 0; x < 160; ++x) {
            const Data c = at(z, x);
            if (!(c.u16(22) & 7)) continue;
            const uint32_t t = c.u16(20);
            cells[{b.i32(tiles + size_t(t) * 48), b.get<uint64_t>(tiles + size_t(t) * 48 + 8)}].push_back({z, x, t});
        }
        for (const auto& [key, list] : cells) {
            const Cut c = cut(key.first, key.second);
            Soup& to = soup[{0, c.number, Move{0, 0, 1}}];
            for (const Cell& e : list) for (const size_t k : {0, 1, 2, 2, 1, 3}) {
                const size_t dx = k >> 1, dz = k & 1;
                const Data v = at(e.z + dz, e.x + dx);
                to.P.insert(to.P.end(), {double(e.x + dx) * 500, double(v.f32(12)), double(e.z + dz) * 500});
                for (size_t a = 0; a < 3; ++a) to.C.push_back(std::clamp(v.u8(16 + a) * ground[a], 0.0, 255.0));
                for (size_t a = 0; a < 2; ++a) to.U.push_back(double(b.f32(tiles + size_t(e.tile) * 48 + 16 + k * 8 + a * 4)) * c.times[a] + c.plus[a]);
            }
        }
    }
    void build()
    {
        floor();
        const Data hills = g.file(stageFile(st, "hills")); // hills and cliffs
        for (uint32_t i = 0, n = g.file(stageFile(st, "hillcount")).u32(12); i < n; ++i)
            if (const uint8_t many = hills.u8(size_t(i) * 8 + 4)) { std::vector<Strip> s; packets(hills, hills.u32(size_t(i) * 8), many, s); strips(s, 0, {}, ground); }
        const std::vector<std::vector<Strip>> models = ob2(g.file(stageFile(st, "objects")));
        std::vector<std::vector<Strip>> cloths;
        if (g.has(stageFile(st, "flags"))) cloths = van(g.file(stageFile(st, "flags")));
        const int fall = st == 5 ? 137 : st == 7 ? 99 : -1; // waterfalls: their picture runs down
        size_t cloth = 0;
        for (const Placed& o : placed(g.file(stageFile(st, "places")))) {
            const std::vector<Strip>* flag = o.pole && cloth < cloths.size() ? &cloths[cloth] : nullptr;
            cloth += o.pole;
            if (o.flags & 0x20000 || size_t(o.model) >= models.size()) continue; // not there until a stage script brings it
            std::vector<Light> lights;
            const bool unlit = (o.flags & 0x2000) != 0;
            if (!unlit) {
                const double f = o.flags & 0x10 ? shaded : 1.0;
                lights.push_back({{sunColour[0] * f, sunColour[1] * f, sunColour[2] * f}, sun});
                if (const size_t k = (o.flags & 0xF80) >> 7) { // a fire or lamp nearby (set_stage_effect_light_for_stage)
                    const std::vector<float> v = lamps.floats(k * 64, 9);
                    const std::array<double, 3> away{o.at[0] - v[0], o.at[1] - v[1], o.at[2] - v[2]};
                    const double far = std::sqrt(away[0] * away[0] + away[1] * away[1] + away[2] * away[2]), reach = v[8];
                    if (far > 0 && far <= reach) lights.push_back({{std::clamp(v[4] * (reach - far) / reach, 0.0, 2.0), std::clamp(v[5] * (reach - far) / reach, 0.0, 2.0), std::clamp(v[6] * (reach - far) / reach, 0.0, 2.0)}, away});
                }
            }
            const int layer = o.flags & 0x4000 ? 1 : 0;
            strips(models[size_t(o.model)], layer, lights, unlit ? ground : around, &o.matrix, o.model == fall ? Move{0, -0.01, 1} : Move{0, 0, 1});
            if (flag) strips(*flag, layer, lights, unlit ? ground : around, &o.matrix);
        }
        if (g.has(stageFile(st, "water"))) for (const WaterLayer& w : ob3(g.file(stageFile(st, "water")))) {
            const size_t k = size_t(w.layer);
            const float alpha = k == 2 ? water[1][2] : water[k][2]; // both upper layers are drawn with the first one's
            strips(w.strips, 2 + w.layer, {}, ground, nullptr, {double(water[k][0]), double(water[k][1]), k ? double(alpha) / 128 : 1.0});
        }
    }
};
