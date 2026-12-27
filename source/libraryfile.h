// library.dat from the game's own files (docs/files.md explains the format). The names of things and moves are ours, not the game's. Part of maker.cpp.
#pragma once
#include "stagefile.h"
#include "words.h"

#include <set>
#include <string_view>
#include <unordered_map>

class LibraryMaker {
public:
    LibraryMaker(const Game& game, std::function<void(double)> progress) : g(game), tell(std::move(progress)) {}
    int left = 0; // things that could not be read

    void write(const fs::path& path)
    {
        characters(); tell(0.2); objects(); tell(0.6); extras(); film(); tell(0.8); drawings(); tell(0.9);
        Text index;
        index.u32(uint32_t(std::size(kCategories)));
        for (size_t c = 0; c < std::size(kCategories); ++c) {
            size_t cover = things.size();
            for (size_t i = 0; i < things.size(); ++i) if (things[i].category == int(c)) {
                if (cover == things.size()) cover = i;
                if (!*kCategories[c].cover || things[i].name == kCategories[c].cover) { cover = i; break; }
            }
            if (cover == things.size()) cover = 0;
            index.str(kCategories[c].key); index.str(kCategories[c].name); index.u32(uint32_t(cover));
        }
        index.u32(uint32_t(pictures.size()));
        for (const auto& p : pictures) { index.u32(p.offset); index.u32(p.width); index.u32(p.height); index.u8(p.wrapU); index.u8(p.wrapV); index.u8(p.kind); index.u8(p.clear); index.u32(p.palettes); }
        index.u32(uint32_t(models.size()));
        for (const auto& m : models) { index.u32(m[0]); index.u32(m[1]); }
        index.u32(uint32_t(sets.size()));
        for (const Text& s : sets) index.add(s.b);
        index.u32(uint32_t(things.size()));
        for (const auto& t : things) index.add(t.bytes.b);
        for (const int v : last) index.i32(v);
        std::ofstream f(path, std::ios::binary);
        Text head;
        head.u32(1); head.u32(uint32_t(index.b.size()));
        f.write("DW2ASSET", 8);
        for (const Bytes* b : {&head.b, &index.b, &blobs}) f.write(reinterpret_cast<const char*>(b->data()), std::streamsize(b->size()));
        if (!f.flush()) throw Fault("The files could not be written. Is the disk full? About 350 MB are needed.");
    }

private:
    struct Text { // bytes, one after another
        Bytes b;
        void add(const Bytes& more) { b.insert(b.end(), more.begin(), more.end()); }
        void raw(const void* p, size_t n) { const auto* q = static_cast<const uint8_t*>(p); b.insert(b.end(), q, q + n); }
        void u8(int v) { b.push_back(uint8_t(v)); }
        void u16(int v) { const uint16_t x = uint16_t(v); raw(&x, 2); }
        void u32(uint32_t v) { raw(&v, 4); }
        void i32(int v) { raw(&v, 4); }
        void f32(double v) { const float x = float(v); raw(&x, 4); }
        void str(const std::string& s) { u16(int(s.size())); raw(s.data(), s.size()); }
    };
    struct Row { uint32_t offset, width, height; uint8_t wrapU, wrapV, kind, clear; uint32_t palettes; auto operator<=>(const Row&) const = default; };
    struct Thing { int category; std::string name; Text bytes; };
    struct Part { // corners and triangles with one picture
        int picture = 0, layer = 0;
        std::array<double, 3> move{0, 0, 1};
        std::vector<double> P, U, N, C; // 3, 2, 3, 3 a corner
        std::vector<uint32_t> T;
    };
    struct Motion { std::string name; int number = 0, group = 0, horse = -1; Data bytes; };
    struct Style { std::string name; std::vector<int> sets; int right = -1, left = -1; };
    struct More { int model = -1, picture = -1; double hip = 1; int face = -1, colours = 1, colour = 0, stand = 0; std::vector<Style> styles; };
    using Palette = std::array<uint32_t, 256>;

    const Game& g;
    std::function<void(double)> tell;
    Bytes blobs;
    std::unordered_map<uint64_t, std::vector<std::pair<uint32_t, uint32_t>>> stored; // hash -> offset, bytes
    std::vector<Row> pictures;
    std::map<Row, int> pictureOf;
    std::vector<std::array<uint32_t, 2>> models;
    std::vector<Text> sets;
    std::map<std::string, int> setOf;
    std::vector<Thing> things;
    std::array<int, 3> last{-1, -1, -1}; // crossbow, horse, the horse's moves

    // One thing that cannot be read (a changed copy of the game) does not spoil the others.
    template <class F> void each(F&& f) { try { f(); } catch (const std::exception&) { ++left; } }

    uint32_t blob(const Bytes& b)
    {
        uint64_t h = 0x9E3779B97F4A7C15ull ^ b.size();
        size_t i = 0;
        for (; i + 8 <= b.size(); i += 8) { uint64_t w; std::memcpy(&w, &b[i], 8); h = (h ^ w) * 0xD6E8FEB86659FD93ull; h ^= h >> 32; }
        for (; i < b.size(); ++i) h = (h ^ b[i]) * 0x100000001B3ull;
        for (const auto& [at, n] : stored[h]) if (n == b.size() && (!n || std::memcmp(&blobs[at], b.data(), n) == 0)) return at;
        while (blobs.size() % 16) blobs.push_back(0);
        const uint32_t at = uint32_t(blobs.size());
        blobs.insert(blobs.end(), b.begin(), b.end());
        stored[h].push_back({at, uint32_t(b.size())});
        return at;
    }

    // ---- pictures
    int row(const Bytes& b, int w, int h, std::array<int, 2> wrap, int kind, bool clear, size_t palettes)
    {
        const Row r{blob(b), uint32_t(w), uint32_t(h), uint8_t(wrap[0]), uint8_t(wrap[1]), uint8_t(kind), uint8_t(clear), uint32_t(palettes)};
        const auto [i, fresh] = pictureOf.insert({r, int(pictures.size())});
        if (fresh) pictures.push_back(r);
        return i->second;
    }
    // Few colours: 8 bit with a palette.
    int picture(const Picture& p, std::array<int, 2> wrap = {0, 0})
    {
        const size_t dots = size_t(p.width) * size_t(p.height);
        if (!dots) throw Fault("an empty picture");
        std::vector<uint32_t> all(dots);
        std::memcpy(all.data(), p.dots.data(), dots * 4);
        std::set<uint32_t> colours;
        uint32_t before = ~all[0];
        for (const uint32_t c : all) if (c != before) { colours.insert(c); before = c; if (colours.size() > 256) break; }
        if (colours.size() > 256) {
            bool clear = false;
            for (size_t i = 3; i < p.dots.size(); i += 4) clear |= p.dots[i] < 255;
            return row(p.dots, p.width, p.height, wrap, 0, clear, 0);
        }
        std::unordered_map<uint32_t, uint8_t> index;
        std::vector<Palette> palette(1);
        palette[0].fill(0);
        for (const uint32_t c : colours) { const size_t k = index.size(); palette[0][k] = c; index[c] = uint8_t(k); }
        Bytes small(dots);
        for (size_t i = 0; i < dots; ++i) small[i] = i && all[i] == all[i - 1] ? small[i - 1] : index[all[i]];
        return indexed(std::move(small), p.width, p.height, palette, wrap);
    }
    int indexed(Bytes b, int w, int h, const std::vector<Palette>& palettes, std::array<int, 2> wrap)
    {
        bool clear = false;
        for (const auto& p : palettes) for (const uint32_t c : p) clear |= c >> 24 < 255;
        const auto* q = reinterpret_cast<const uint8_t*>(palettes.data());
        b.insert(b.end(), q, q + palettes.size() * sizeof(Palette));
        return row(b, w, h, wrap, 1, clear, palettes.size());
    }
    static uint32_t colour(uint16_t w, uint8_t alpha) { uint8_t c[4]; put(c, w, alpha); uint32_t v; std::memcpy(&v, c, 4); return v; }
    static Picture picture15(const std::vector<uint16_t>& w, int width, int height, bool see)
    {
        Picture p{width, height, false, Bytes(w.size() * 4)};
        for (size_t i = 0; i < w.size(); ++i) put(&p.dots[i * 4], w[i], see && !w[i] ? 0 : 255);
        return p;
    }
    int white() { return picture(Picture{4, 4, false, Bytes(64, 255)}); }

    // ---- models
    struct Bounds
    {
        std::array<float, 3> low{1e30f, 1e30f, 1e30f}, high{-1e30f, -1e30f, -1e30f};
        void take(const float* p) { for (size_t e = 0; e < 3; ++e) { low[e] = std::min(low[e], p[e]); high[e] = std::max(high[e], p[e]); } }
    };
    int model(std::array<uint32_t, 6> head, const Bytes& bones, const Bytes& batches, const Bytes& corners, const std::vector<uint32_t>& indices, const Bounds& box)
    {
        Text t;
        t.raw(head.data(), 24); t.raw(box.low.data(), 12); t.raw(box.high.data(), 12); t.add(bones); t.add(batches); t.add(corners); t.raw(indices.data(), indices.size() * 4);
        models.push_back({blob(t.b), uint32_t(t.b.size())});
        return int(models.size()) - 1;
    }
    // shapes: more places for the same corners.
    int fixed(const std::vector<Part>& parts, const std::vector<std::vector<double>>& shapes = {})
    {
        std::map<std::tuple<int, int, std::array<double, 3>>, std::vector<const Part*>> groups;
        for (const Part& p : parts) groups[{p.layer, p.picture, p.move}].push_back(&p);
        struct Corner { float p[3], u[2], n[3]; uint8_t c[4]; };
        std::vector<Corner> V;
        std::vector<uint32_t> I;
        Text B;
        for (const auto& [key, list] : groups) {
            const auto& [layer, pic, move] = key;
            const uint32_t first = uint32_t(I.size());
            for (const Part* p : list) {
                const uint32_t base = uint32_t(V.size());
                for (size_t i = 0; i < p->P.size() / 3; ++i) {
                    Corner c;
                    for (size_t e = 0; e < 3; ++e) { c.p[e] = float(p->P[i * 3 + e]); c.n[e] = float(p->N[i * 3 + e]); c.c[e] = uint8_t(std::clamp(std::nearbyint(p->C[i * 3 + e]), 0.0, 255.0)); }
                    c.u[0] = float(p->U[i * 2]); c.u[1] = float(p->U[i * 2 + 1]); c.c[3] = 128;
                    V.push_back(c);
                }
                for (const uint32_t t : p->T) I.push_back(t + base);
            }
            B.i32(pic); B.i32(0); B.i32(layer); B.u32(first); B.u32(uint32_t(I.size()) - first);
            for (const double m : move) B.f32(m);
        }
        if (V.empty() || I.empty()) throw Fault("an empty model");
        Bounds box;
        for (const uint32_t i : I) box.take(V.at(i).p);
        Text all;
        all.raw(V.data(), V.size() * sizeof(Corner));
        for (const auto& P : shapes) { for (size_t i = 0; i < V.size(); ++i) for (size_t e = 0; e < 3; ++e) V[i].p[e] = float(P[i * 3 + e]); all.raw(V.data(), V.size() * sizeof(Corner)); }
        return model({0, 0, uint32_t(groups.size()), uint32_t(V.size()), uint32_t(I.size()), uint32_t(1 + shapes.size())}, {}, B.b, all.b, I, box);
    }
    struct Cut { int number; std::array<double, 2> times, plus; };
    std::map<std::pair<const uint8_t*, uint64_t>, Cut> cuts; // (only while the pictures stay where they are)
    Cut stagePicture(const Picture& a, uint64_t clamp)
    {
        if (const auto i = cuts.find({a.dots.data(), clamp}); i != cuts.end()) return i->second;
        Cut c{0, {1, 1}, {0, 0}};
        std::array<int, 2> wrap{};
        const Picture p = StageMaker::cutOut(a, clamp, wrap, c.times, c.plus);
        c.number = picture(p, wrap);
        return cuts[{a.dots.data(), clamp}] = c;
    }
    int scenery(const std::vector<Strip>& strips, const std::map<int, Picture>& from, std::array<double, 3> move = {0, 0, 1})
    {
        std::vector<Part> parts;
        for (const Strip& q : strips) {
            Part p;
            Cut c{0, {1, 1}, {0, 0}};
            if (q.tex < 0) c.number = white();
            else {
                const auto i = from.find(q.tex);
                if (i == from.end()) throw Fault("a picture is missing");
                c = stagePicture(i->second, q.clamp);
            }
            p.picture = c.number; p.layer = pictures[size_t(c.number)].clear; p.move = move; p.T = q.triangles();
            for (size_t i = 0; i < q.pos.size(); ++i) { p.P.push_back(double(q.pos[i]) * kFlip[i % 3] / 100); p.N.push_back(double(q.nrm[i]) * kFlip[i % 3]); p.C.push_back(q.col[i]); }
            for (size_t i = 0; i < q.uv.size(); ++i) p.U.push_back(double(q.uv[i]) * c.times[i & 1] + c.plus[i & 1]);
            parts.push_back(std::move(p));
        }
        return fixed(parts);
    }
    // A model with bones; its batches name palette rows 0-3 (x colour set) of one picture.
    int body(const BodyModel& m, int pic)
    {
        std::map<int, std::vector<uint32_t>> rows;
        Text V, B, bones;
        uint32_t base = 0;
        Bounds box;
        const std::vector<Mat4> world = restPose(m);
        for (const BodyBatch& b : m.batches) {
            for (size_t i = 0; i < b.corners(); ++i) {
                V.raw(&b.uv[i * 2], 8); V.raw(&b.bones[i], 4); V.raw(&b.pos[i], 32); V.raw(&b.nrm[i][0], 12); V.raw(&b.nrm[i][4], 12);
                float p[3];
                for (size_t e = 0; e < 3; ++e) {
                    double sum = 0;
                    for (size_t k = 0; k < 2; ++k) for (size_t c = 0; c < 4; ++c) sum += double(b.pos[i][k * 4 + c]) * world.at(b.bones[i][k])[c][e];
                    p[e] = float(sum * kFlip[e] / 100);
                }
                box.take(p);
            }
            auto& r = rows[b.row];
            for (const uint32_t t : b.triangles()) r.push_back(t + base);
            base += uint32_t(b.corners());
        }
        std::vector<uint32_t> I;
        for (const auto& [r, t] : rows) { B.i32(pic); B.i32(r); B.i32(0); B.u32(uint32_t(I.size())); B.u32(uint32_t(t.size())); B.f32(0); B.f32(0); B.f32(1); I.insert(I.end(), t.begin(), t.end()); }
        for (size_t k = 0; k < m.parents.size(); ++k) { bones.i32(m.parents[k]); bones.raw(&m.rest[k][0], 12); bones.raw(&m.rest[k][6], 12); }
        return model({1, uint32_t(m.parents.size()), uint32_t(rows.size()), base, uint32_t(I.size()), 1}, bones.b, B.b, V.b, I, box);
    }
    // Rigid, in the space of the hand's bone: the blade runs along +x.
    int weapon(const std::string& name, const Picture& from)
    {
        std::vector<Part> parts;
        for (const BodyBatch& b : bodyModel(g.file("people/" + name + ".model")).batches) {
            Part p;
            const Cut c = stagePicture(from, b.clamp); // (the shaft repeats a small part of the picture)
            p.picture = c.number; p.T = b.triangles();
            for (size_t i = 0; i < b.corners(); ++i) {
                for (size_t e = 0; e < 3; ++e) { p.P.push_back(double(b.pos[i][e]) * kFlip[e] / 100); p.N.push_back(double(b.nrm[i][e]) * kFlip[e]); p.C.push_back(128); }
                for (size_t e = 0; e < 2; ++e) p.U.push_back(double(b.uv[i * 2 + e]) * c.times[e] + c.plus[e]);
            }
            parts.push_back(std::move(p));
        }
        return fixed(parts);
    }
    struct Painted { int picture, rows; };
    Painted charaPicture(const std::string& name)
    {
        const Data b = g.file("people/" + name);
        const uint32_t length = b.u32(8), rows = b.u16(18);
        std::vector<Palette> palettes(rows);
        const std::vector<uint16_t> w = b.words(20, size_t(rows) * 256);
        for (size_t i = 0; i < w.size(); ++i) palettes[i / 256][i % 256] = colour(w[i], 255);
        const size_t p = 8 + size_t(length);
        const int width = b.u16(p + 8) * 2, height = b.u16(p + 10);
        const uint8_t* in = b.span(p + 12, size_t(width) * size_t(height));
        return {indexed(Bytes(in, in + size_t(width) * size_t(height)), width, height, palettes, {1, 1}), int(rows)};
    }

    // ---- moves
    int motionSet(const std::string& name, const std::vector<Motion>& moves)
    {
        if (const auto i = setOf.find(name); i != setOf.end()) return i->second;
        Text t;
        t.str(name); t.u32(uint32_t(moves.size()));
        for (const Motion& m : moves) { t.str(m.name); t.u16(m.number); t.u8(m.group); t.u8(m.horse + 1); t.u32(blob(Bytes(m.bytes.p, m.bytes.p + m.bytes.n))); t.u32(uint32_t(m.bytes.n)); }
        const int number = int(sets.size());
        sets.push_back(std::move(t));
        return setOf[name] = number;
    }
    void add(const std::string& category, const std::string& name, const std::string& about, const More& m)
    {
        Thing t{0, name, {}};
        while (category != kCategories[t.category].key) if (++t.category == int(std::size(kCategories))) throw Fault("an unknown category");
        Text& b = t.bytes;
        b.u8(t.category); b.str(name); b.str(about); b.i32(m.model); b.i32(m.picture); b.f32(m.hip); b.i32(m.face); b.i32(m.colours); b.i32(m.colour); b.u8(m.stand); b.u8(int(m.styles.size()));
        for (const Style& s : m.styles) { b.str(s.name); b.u8(int(s.sets.size())); for (const int k : s.sets) b.i32(k); b.i32(s.right); b.i32(s.left); }
        things.push_back(std::move(t));
    }
    void makeSets()
    {
        struct Name { int group; std::string name; int order; };
        std::map<int, Name> names;
        for (const MoveName& m : kMoves) {
            std::vector<int> ids;
            std::istringstream in(m.numbers);
            for (std::string w; in >> w;) { const int a = std::stoi(w, nullptr, 16), b = w.size() > 2 ? std::stoi(w.substr(3), nullptr, 16) : a; for (int k = a; k <= b; ++k) ids.push_back(k); }
            for (size_t i = 0; i < ids.size(); ++i) { const int order = int(names.size()); names[ids[i]] = {m.group, ids.size() == 1 ? m.name : std::string(m.name) + " " + std::to_string(i + 1), order}; }
        }
        const std::vector<Data> common = motions(g.file("people/everybody.moves")), horse = motions(g.file("people/horse.moves"));
        for (int bank = 0; bank < 24; ++bank) {
            const std::string file = std::string("people/") + kBanks[bank];
            const std::vector<Data> own = motions(g.file(file + ".moves"));
            const Data list = g.file(file + ".movelist");
            struct Entry { int group, order; Motion m; };
            std::vector<Entry> moves;
            std::set<std::pair<std::string_view, bool>> seen;
            for (int num = 0; size_t(num) < list.n / 16; ++num) {
                const size_t r = size_t(num) * 16;
                const uint32_t flags = list.u32(r), index = list.u32(r + 4);
                if ((!flags && !index && !list.u32(r + 8) && !list.u32(r + 12)) || (index >= 100 && index <= 104)) continue; // (100-104: .PM)
                const bool shared = (flags & 0x100000) != 0;
                const size_t j = shared ? index : index > 127 ? index - 23 : index;
                const std::vector<Data>& from = shared ? common : own;
                if (j >= from.size() || !from[j].n) continue;
                const Data b = from[j];
                char number[24];
                std::snprintf(number, sizeof(number), "Other move %02X", unsigned(num));
                const auto i = names.find(num);
                const Name name = i != names.end() ? i->second : Name{9, number, 1000 + num};
                int rides = num == 0x51 || (num >= 0x53 && num < 0x5E) || (num >= 0x90 && num < 0x9C) ? 0 : -1;
                if (num >= 0x53 && num < 0x58) { // setting off, turning, galloping: the horse's move of the same length
                    std::vector<int> same;
                    for (const int k : {3, 4, 5, 6, 7}) if (horse.at(size_t(k)).u32(4) == b.u32(4)) same.push_back(k);
                    rides = same.empty() ? 7 : same[num == 0x56 && same.size() > 1 ? 1 : 0];
                }
                if (seen.insert({std::string_view(reinterpret_cast<const char*>(b.p), b.n), rides < 0}).second) moves.push_back({name.group, name.order, {name.name, num, name.group, rides, b}});
            }
            std::stable_sort(moves.begin(), moves.end(), [](const Entry& a, const Entry& b) { return std::pair(a.group, a.order) < std::pair(b.group, b.order); });
            const auto plain = [](const std::string& s) { // without the number at its end
                size_t k = s.size();
                while (k && std::isdigit(static_cast<unsigned char>(s[k - 1]))) --k;
                return k && k < s.size() && s[k - 1] == ' ' ? s.substr(0, k - 1) : s;
            };
            std::map<std::pair<int, std::string>, int> many, count;
            for (const Entry& e : moves) ++many[{e.group, plain(e.m.name)}];
            std::vector<Motion> named; // numbered anew: moves used twice are listed once
            for (const Entry& e : moves) {
                Motion m = e.m;
                const std::pair key{e.group, plain(m.name)};
                if (m.name.rfind("Other", 0) != 0) { const int k = ++count[key]; m.name = many[key] == 1 ? key.second : key.second + " " + std::to_string(k); }
                named.push_back(m);
            }
            motionSet(kBanks[bank], named);
        }
        std::vector<Motion> all;
        for (size_t k = 0; k < horse.size() && k < std::size(kHorseMoves); ++k) all.push_back({kHorseMoves[k], int(k), 0, -1, horse[k]});
        motionSet("horse", all);
    }
    int poses(const std::string& who)
    {
        std::vector<Motion> all;
        const std::vector<Data> m = motions(g.file("people/" + who + ".poses"));
        for (size_t k = 0; k < m.size() && k < std::size(kPoses); ++k) all.push_back({kPoses[k], int(0x39 + k), 0, -1, m[k]});
        return motionSet(who + ".poses", all);
    }
    int face(const std::string& who)
    {
        std::vector<Motion> all;
        const std::vector<Data> m = motions(g.file("people/" + who + ".faces"));
        for (size_t k = 0; k < m.size() && k < std::size(kFaces); ++k) if (m[k].n) all.push_back({kFaces[k], int(k), 10, -1, m[k]});
        return motionSet(who + ".faces", all);
    }

    // ---- people, horses, weapons
    void characters()
    {
        const auto hip = [&](int k) { return double(g.number(uint32_t(0x372BA0 + k * 304 + 0xE8))); };
        const auto maker = [&](int bank) { return int(g.word(uint32_t(0x372B38 + bank * 4))); }; // the body a set of moves was made for
        const Data t = g.file("people/weapons.picture");
        const Plain w = timAt(t, 0);
        if (!w.found || w.palettes.empty()) throw Fault("an unknown picture format");
        Picture arms{w.width, w.height, false, Bytes(w.dots.size() * 4)};
        for (size_t i = 0; i < w.dots.size(); ++i) put(&arms.dots[i * 4], w.palettes[0].at(w.dots[i]), 255);
        std::vector<int> W;
        for (const char* n : kWeapons) W.push_back(weapon(n, arms));
        cuts.clear();
        makeSets();
        struct Body { int model, colours; };
        std::map<std::string, Body> bodies;
        const auto bodyOf = [&](int k) {
            const std::string name = kBodies[k];
            if (const auto i = bodies.find(name); i != bodies.end()) return i->second;
            const Painted p = charaPicture(name + ".picture");
            return bodies[name] = Body{body(bodyModel(g.file("people/" + name + ".model")), p.picture), p.rows / 4};
        };
        const auto style = [&](const std::string& name, int bank, std::vector<int> first = {}) {
            const bool left1 = bank == 3 || bank == 5 || bank == 14 || bank == 15, both = bank == 7 || bank == 8 || bank == 9 || bank == 13; // the hand a weapon is held in
            first.push_back(setOf.at(kBanks[bank]));
            return Style{name, first, left1 ? -1 : W.at(size_t(bank)), left1 || both ? W.at(size_t(bank)) : -1};
        };
        struct Unit { int id, body, colour, bank; std::string name; };
        std::vector<Unit> units;
        std::istringstream lines(kUnits);
        for (std::string line; std::getline(lines, line);) {
            std::vector<std::string> v;
            std::istringstream in(line);
            for (std::string s; std::getline(in, s, ',');) v.push_back(s);
            if (v.size() >= 5 && !v[0].empty() && std::isdigit(static_cast<unsigned char>(v[0][0]))) units.push_back({std::stoi(v[0]), std::stoi(v[2]), std::stoi(v[3]), v[4].empty() ? 0 : std::stoi(v[4]), v[1]});
        }
        for (int k = 0; k < 28; ++k) each([&] {
            const int bank = units.at(size_t(k)).bank;
            More m;
            m.model = bodyOf(k).model; m.hip = hip(k) / hip(maker(bank)); m.face = face(kBodies[k]); m.styles = {style("", bank, {poses(kBodies[k])})};
            add("officers", kOfficers[k], "", m);
        });
        each([&] {
            More m;
            const int p = charaPicture("xiahou-dun.picture").picture;
            m.model = body(bodyModel(g.file("people/xiahou-dun-before.model")), p); m.face = face("xiahou-dun"); m.styles = {style("", 3, {poses("xiahou-dun")})};
            add("officers", "Xiahou Dun, before the arrow", "A second body on the disc", m);
        });
        std::set<std::tuple<std::string, int, int, int>> seen;
        for (size_t i = 28; i < units.size(); ++i) {
            const Unit& u = units[i];
            if ((!(u.body >= 36 && u.body <= 38) && !(u.id >= 88 && u.id < 95) && u.name != "Shi Huan") || !seen.insert({u.name, u.body, u.colour, u.bank}).second) continue;
            each([&] {
                const Body b = bodyOf(u.body);
                More m;
                m.model = b.model; m.hip = hip(u.body) / hip(maker(u.bank)); m.face = face(kBodies[u.body]); m.colours = b.colours; m.colour = u.colour; m.styles = {style(kKinds[u.bank - 14], u.bank)};
                add("generals", u.name, "", m);
            });
        }
        for (const Soldier& s : kSoldiers) each([&] {
            const Body b = bodyOf(s.body);
            More m;
            m.model = b.model; m.hip = hip(s.body) / hip(28); m.face = face(kBodies[s.body]); m.colours = b.colours;
            for (const int bank : s.banks) if (bank) m.styles.push_back(style(kKinds[bank - 14], bank));
            add("soldiers", s.name, "", m);
        });
        for (int k = 0; k < 2; ++k) each([&] {
            const std::string name = "horse-" + std::to_string(k + 1);
            const Painted p = charaPicture(name + ".picture");
            More m;
            m.model = body(bodyModel(g.file("people/" + name + ".model")), p.picture); m.colours = -p.rows; m.styles = {Style{"", {setOf.at("horse")}, -1, -1}};
            if (!k) last[1] = m.model;
            add("horses", k ? "Horse with armour" : "Horse", "", m);
        });
        for (size_t k = 0; k < W.size(); ++k) {
            More m;
            m.model = W[k]; m.stand = 1;
            if (k < 14) add("weapons", std::string(kOfficers[k]) + "'s " + kOwn[k], (k >= 7 && k <= 9) || k == 13 ? "One in each hand" : "", m);
            else add("weapons", k < 24 ? kKinds[k - 14] : "Arrow", "", m);
        }
        each([&] { More m; const int p = charaPicture("controller.picture").picture; m.model = body(bodyModel(g.file("people/controller.model")), p); add("items", "Controller", "From the option screen", m); });
        last[0] = W.at(15); last[2] = setOf.at("horse");
    }

    // ---- the stages' objects: every shape with its pictures once
    void objects()
    {
        struct Seen { std::map<int, Picture> pictures; std::vector<std::vector<Strip>> models, cloths; };
        struct Shape { int stage; std::vector<Strip> strips; bool banner; std::set<int> where; };
        std::vector<Seen> stages(8);
        std::vector<Shape> shapes;
        std::map<std::string, size_t> met;
        for (int st = 0; st < 8; ++st) {
            Seen& s = stages[size_t(st)];
            s.pictures = tis(g.file(stageFile(st, "pictures")));
            s.models = ob2(g.file(stageFile(st, "objects")));
            std::map<int, const std::vector<Strip>*> pole;
            if (g.has(stageFile(st, "flags"))) s.cloths = van(g.file(stageFile(st, "flags")));
            size_t n = 0;
            for (const Placed& o : placed(g.file(stageFile(st, "places")))) if (o.pole && n < s.cloths.size()) pole.insert({o.model, &s.cloths[n++]});
            for (size_t i = 0; i < s.models.size(); ++i) {
                if (s.models[i].empty()) continue;
                Text key;
                std::set<int> used;
                for (const Strip& q : s.models[i]) { used.insert(q.tex); for (const float v : q.pos) { const float r = std::nearbyintf(v * 10.0f) / 10.0f; key.raw(&r, 4); } }
                for (const int t : used) if (const auto p = s.pictures.find(t); p != s.pictures.end()) key.add(p->second.dots);
                const auto flag = pole.find(int(i));
                const bool banner = flag != pole.end() && !flag->second->empty();
                std::vector<Strip> all = s.models[i];
                if (banner) all.insert(all.end(), flag->second->begin(), flag->second->end());
                const auto [at, fresh] = met.insert({std::string(key.b.begin(), key.b.end()), shapes.size()});
                if (fresh) { shapes.push_back({st, std::move(all), banner, {st}}); continue; }
                Shape& e = shapes[at->second];
                e.where.insert(st);
                if (banner && !e.banner) { e.stage = st; e.strips = std::move(all); e.banner = true; }
            }
            for (auto& [k, p] : s.pictures) p.doubleAlpha();
            tell(0.2 + 0.3 * (st + 1) / 8);
        }
        const auto show = [&](size_t k, const std::string& category, const std::string& name) {
            if (k >= shapes.size()) { ++left; return; }
            each([&] {
                const Shape& e = shapes[k];
                std::string places;
                for (const int st : e.where) places += (places.empty() ? "" : ", ") + shortName(st);
                More m;
                m.model = scenery(e.strips, stages[size_t(e.stage)].pictures, name.rfind("Waterfall", 0) == 0 ? std::array<double, 3>{0, -0.01, 1} : std::array<double, 3>{0, 0, 1});
                m.stand = name.find("anner") != std::string::npos ? 2 : 0;
                add(category, name, e.where.size() == 8 ? "On every stage" : places, m);
            });
        };
        std::set<size_t> named;
        std::istringstream lines(kObjectNames);
        for (std::string line; std::getline(lines, line);) {
            const size_t a = line.find('|'), b = a == std::string::npos ? a : line.find('|', a + 1);
            if (line.empty() || line[0] == '#' || b == std::string::npos) continue;
            const auto trim = [](std::string s) { while (!s.empty() && s.back() <= ' ') s.pop_back(); size_t k = 0; while (k < s.size() && s[k] == ' ') ++k; return s.substr(k); };
            const std::string category = trim(line.substr(0, a)), name = trim(line.substr(a + 1, b - a - 1));
            std::vector<size_t> ids;
            std::istringstream in(line.substr(b + 1));
            for (std::string w; in >> w;) { const size_t cut = w.find('-'), from = std::stoul(w), to = cut == std::string::npos ? from : std::stoul(w.substr(cut + 1)); for (size_t k = from; k <= to; ++k) ids.push_back(k); }
            for (size_t n = 0; n < ids.size(); ++n) { named.insert(ids[n]); show(ids[n], category, ids.size() == 1 ? name : name + " " + std::to_string(n + 1)); }
        }
        for (size_t k = 0, n = 0; k < shapes.size(); ++k) if (!named.count(k)) show(k, "things", "Unknown " + std::to_string(++n)); // (a changed copy of the game)
        cuts.clear();
    }
    static std::string shortName(int st) { const std::string s = kStageNames[st]; return s.rfind("The ", 0) == 0 ? s.substr(4) : s; }

    // ---- items, extras
    void extras()
    {
        std::map<int, Picture> T;
        each([&] { // item.tis: 4 bit; colour 0 is see-through, bit 15 is not
            const Data b = g.file("items/all.pictures");
            for (uint32_t i = 0; i < b.u32(0); ++i) {
                const Plain t = timAt(b, b.u32(8 + size_t(i) * 16));
                if (!t.found || t.palettes.empty()) throw Fault("an unknown picture format");
                std::vector<uint16_t> w;
                for (const uint16_t d : t.dots) w.push_back(t.palettes[0].at(d));
                T[b.u16(12 + size_t(i) * 16)] = picture15(w, t.width, t.height, true);
            }
        });
        each([&] {
            const auto items = ob2(g.file("items/all.objects"));
            for (size_t k = 0; k < items.size() && k < std::size(kItems); ++k) each([&] { More m; m.model = scenery(items[k], T); add("items", kItems[k], "Item", m); });
        });
        for (const auto& [f, n] : {std::pair{"shu", "Shu"}, {"wei", "Wei"}, {"wu", "Wu"}, {"crossed-swords", "Dynasty Warriors"}})
            each([&] { More m; m.model = icon(g.file(std::string("card/") + f + ".icon")); add("items", std::string("Memory card icon: ") + n, "Shown by the PlayStation 2 beside the saved game", m); });
        for (int st = 0; st < 8; ++st) each([&] { More m; m.model = scenery(minimap(g.file(stageFile(st, "minimap"))), {}); add("items", "Briefing map: " + shortName(st), "The small map of the briefing", m); });
        each([&] {
            const auto marks = ob2(g.file("briefing/models.objects"));
            for (size_t k = 0; k < marks.size(); ++k) each([&] { More m; m.model = scenery(marks[k], {}); add("items", "Briefing marker " + std::to_string(k + 1), "From the briefing", m); });
        });
        cuts.clear();
    }
    static std::vector<Strip> minimap(Data b)
    {
        std::vector<Strip> out;
        const uint32_t n = b.u32(0);
        if (n < 64) { packets(b, b.u32(4), b.u32(8) & 255, out); return out; }
        for (uint32_t i = 0; i < n / 8; ++i) if (const uint8_t many = b.u8(size_t(i) * 8 + 4)) packets(b, b.u32(size_t(i) * 8), many, out);
        return out;
    }
    // A memory card's icon (.ico): shapes it changes between; 4096 = 1.0; a picture of 128 x 128 15-bit colours.
    int icon(Data b)
    {
        const size_t shapes = b.u32(4), n = b.u32(16), step = shapes * 8 + 16;
        if (!shapes || shapes > 64) throw Fault("an unknown icon");
        std::vector<std::vector<double>> P(shapes);
        Part p;
        for (size_t i = 0; i < n; ++i) {
            const Data r = b.part(20 + i * step, step);
            for (size_t k = 0; k < shapes; ++k) for (size_t e = 0; e < 3; ++e) P[k].push_back(r.i16(k * 8 + e * 2) / 4096.0 * kFlip[e]);
            const size_t o = shapes * 8;
            for (size_t e = 0; e < 3; ++e) { p.N.push_back(r.i16(o + e * 2) / 4096.0 * kFlip[e] * -1); p.C.push_back(r.u8(o + 12 + e)); }
            for (size_t e = 0; e < 2; ++e) p.U.push_back(r.i16(o + 8 + e * 2) / 4096.0);
            p.T.push_back(uint32_t(i));
        }
        size_t o = 20 + n * step;
        const uint32_t count = b.u32(o + 16);
        o += 20;
        for (uint32_t k = 0; k < count; ++k) o += 8 + size_t(b.u32(o + 4)) * 8;
        constexpr size_t kDots = 128 * 128;
        p.picture = picture(picture15(b.words(o > b.n || b.n - o < kDots * 2 ? b.n - kDots * 2 : o, kDots), 128, 128, false));
        p.P = P[0];
        return fixed({p}, {P.begin() + 1, P.end()});
    }

    // ---- the opening film
    void film()
    {
        const Data scene{g.scene.data(), g.scene.size()};
        const auto piece = [&](uint32_t table, int k) { const uint32_t info = g.word(table + 8) + uint32_t(k) * 8; return scene.part(size_t(g.word(info)) * 2048, size_t(g.word(info + 4)) * 2048); };
        std::map<std::string, int> count;
        for (int k = 0; k < 87; ++k) {
            std::string name = k < int(std::size(kFilm)) ? kFilm[k] : "";
            if (k >= 62 && size_t(k - 62) < std::size(kFilmScenery)) name = kFilmScenery[k - 62];
            if (name.empty()) { const std::string kind = k == 53 || k == 54 ? "Horse" : "Land"; name = kind + " " + std::to_string(++count[kind]); }
            each([&] {
                const FilmModel m = filmModel(piece(0x3D9DB0, k));
                const Data pack = piece(0x3D9DA0, int(g.word(uint32_t(0x3D1270 + k * 4))));
                std::map<int, int> pics;
                std::vector<Part> parts;
                const size_t shared = m.places.size() / 3;
                for (const FilmPart& f : m.parts) {
                    if (!pics.count(f.tex)) pics[f.tex] = picture(filmPicture(pack, f.tex));
                    const int pic = pics[f.tex];
                    const Mat4& M = f.bone < m.bones.size() ? m.bones[f.bone] : kSame;
                    for (const FilmStrip& s : f.strips) {
                        Part p;
                        p.picture = pic; p.layer = pictures[size_t(pic)].clear;
                        const uint32_t n = uint32_t(s.uv.size() / 2);
                        bool good = n > 0;
                        for (const int32_t i : s.index) good &= i >= 0 && size_t(i) < shared;
                        if (!good) continue;
                        for (uint32_t i = 0; i < n; ++i) {
                            for (size_t e = 0; e < 3; ++e) {
                                if (s.shared) { p.P.push_back(double(m.places[size_t(s.index[i]) * 3 + e]) / 100); p.N.push_back(-double(m.normals[size_t(s.index[i]) * 3 + e])); }
                                else {
                                    const float *a = &s.inPlace[i * 3], *b = &s.normal[i * 3];
                                    p.P.push_back((a[0] * M[e][0] + a[1] * M[e][1] + a[2] * M[e][2] + M[e][3]) / 100); p.N.push_back(-(b[0] * M[e][0] + b[1] * M[e][1] + b[2] * M[e][2]));
                                }
                                p.C.push_back(s.colour[i * 4 + e] * (128.0 / 255)); // (its colours: 255 = 1.0)
                            }
                            p.U.push_back(s.uv[i * 2]); p.U.push_back(s.uv[i * 2 + 1]);
                            if (i + 2 < n) { if (i & 1) p.T.insert(p.T.end(), {i + 1, i, i + 2}); else p.T.insert(p.T.end(), {i, i + 1, i + 2}); }
                        }
                        parts.push_back(std::move(p));
                    }
                }
                More t;
                t.model = fixed(parts); t.stand = k >= 31 && k < 53;
                add("opening", name, "From the opening film", t);
            });
        }
    }

    // ---- pictures
    struct Found { Picture picture; Plain plain; };
    static std::vector<Found> scan(Data b) // every TIM / TIM2 picture in a file
    {
        std::vector<Found> out;
        for (size_t o = 0; o + 16 < b.n;) {
            if (b.u32(o) == 0x10) if (Plain t = timAt(b, o); t.found) { o = (t.end + 3) & ~size_t(3); out.push_back({{}, std::move(t)}); continue; }
            if (std::memcmp(b.p + o, "TIM2", 4) == 0) {
                Picture p = tim2(b, o);
                p.doubleAlpha();
                o += (16 + size_t(p.width) * size_t(p.height) / 2) & ~size_t(3);
                out.push_back({std::move(p), {}});
            } else o += 4;
        }
        if (out.empty()) throw Fault("no picture");
        return out;
    }
    // What the pictures of a message file say: each twice, the text and its glow (or the title and its date).
    static std::string lettering(const std::string& file, size_t i)
    {
        const size_t k = i / 2;
        const std::string glow = i & 1 ? "" : " (glow)";
        if (file == "signs/stages.lettering" && k < 8) return shortName(int(k)) + (i & 1 ? ": date" : ": title");
        if (file == "signs/battles.lettering" && k < 8) return shortName(int(k)) + glow;
        if (file == "signs/defeated.lettering" && k < 28) return std::string(kOfficers[k]) + " defeated" + glow;
        if (file == "signs/triumphant.lettering" && k < std::size(kSides)) return std::string(kSides[k]) + " triumphant" + glow;
        if (file == "signs/routed.lettering" && k < std::size(kSides)) return std::string(kSides[k]) + " routed" + glow;
        return "";
    }
    void drawing(const Drawing& d)
    {
        const std::string file = d.file;
        const auto show = [&](const std::string& name, const std::string& about, int pic, int colours = 1) { More m; m.picture = pic; m.colours = colours; add(d.category, name, about, m); };
        if (file == "gaps") { // pictures of the endings that no table names
            const Data all{g.packed.data(), g.packed.size()};
            std::set<int> seen;
            int scenes = 0, i = 0, japan = 0;
            Picture half;
            for (size_t o = 0x7B8C000; o < 0x8D21000 && o + 0x800 <= all.n; o += 0x800) {
                if (std::memcmp(all.p + o, "TIM2", 4) != 0) continue;
                Picture p = tim2(all, o);
                p.doubleAlpha();
                if (p.height == 448) { // the halves of two pictures left over from Japan: 15-bit colours, opaque
                    for (size_t k = 3; k < p.dots.size(); k += 4) p.dots[k] = 255;
                    if (half.dots.empty()) { half = std::move(p); continue; }
                    Picture both{half.width + p.width, p.height, true, {}};
                    if (half.height != p.height || size_t(japan) >= std::size(kJapan)) throw Fault("an unknown picture format");
                    for (int y = 0; y < p.height; ++y) for (const Picture* q : {&half, &p}) both.dots.insert(both.dots.end(), q->dots.begin() + y * q->width * 4, q->dots.begin() + (y + 1) * q->width * 4);
                    show(kJapan[japan][0], kJapan[japan][1], picture(both, {1, 1}));
                    ++japan; half.dots.clear();
                    continue;
                }
                const int n = i++, pic = picture(p, {1, 1});
                if (!seen.insert(pic).second) continue;
                if (n < 15) show(std::string(kPainted[9 + n]) + ", portrait", "", pic);
                else if (n < 29 || n > 52) show("Scene " + std::to_string(++scenes), "", pic);
                else show(std::string(kPainted[n - 29]) + ", full figure", "", pic);
            }
            return;
        }
        if (file == "options/show") { // two halves
            const std::vector<Found> a = scan(g.file("options/show-left.picture")), b = scan(g.file("options/show-right.picture"));
            const Plain &l = a[0].plain, &r = b[0].plain;
            if (l.height != r.height || !l.colours || !r.colours) throw Fault("an unknown picture format");
            std::vector<uint16_t> w;
            for (int y = 0; y < l.height; ++y) { w.insert(w.end(), l.dots.begin() + y * l.width, l.dots.begin() + (y + 1) * l.width); w.insert(w.end(), r.dots.begin() + y * r.width, r.dots.begin() + (y + 1) * r.width); }
            show(d.name, "Left over from a show in Japan: \"Look forward to it!\"", picture(picture15(w, l.width + r.width, l.height, false), {1, 1}));
            return;
        }
        const std::vector<Found> found = scan(g.file(file));
        for (size_t i = 0; i < found.size(); ++i) {
            const Plain& t = found[i].plain;
            int pic, colours = 1;
            if (!t.found) pic = picture(found[i].picture, {1, 1});
            else if (t.colours) pic = picture(picture15(t.dots, t.width, t.height, true), {1, 1});
            else {
                std::vector<Palette> P;
                const auto take = [&](const std::vector<uint16_t>& w) { Palette p{}; for (size_t k = 0; k < w.size() && k < 256; ++k) p[k] = colour(w[k], w[k] ? 255 : 0); P.push_back(p); };
                for (const auto& w : t.palettes) take(w);
                const std::string stem = file.substr(file.find('/') + 1, file.find('.') - file.find('/') - 1);
                if (stem.find("glow") != std::string::npos) for (const char c : {'b', 'c', 'g', 'p', 'r'}) if (const std::string more = "effects/" + stem + c + ".colours"; g.has(more)) take(g.file(more).words(20, 256));
                const auto empty = [](const Palette& p) { for (const uint32_t c : p) if (c >> 24) return false; return true; };
                if (empty(P[0])) { std::erase_if(P, empty); std::reverse(P.begin(), P.end()); } // (letters: the first colour set shows nothing, the last is white)
                if (P.empty()) throw Fault("an empty picture");
                colours = int(P.size());
                Bytes dots(t.dots.size());
                for (size_t k = 0; k < dots.size(); ++k) dots[k] = uint8_t(t.dots[k]);
                pic = indexed(std::move(dots), t.width, t.height, P, {1, 1});
            }
            const std::string said = lettering(file, i);
            show(!said.empty() ? said : found.size() == 1 ? d.name : std::string(d.name) + " " + std::to_string(i + 1), "", pic, colours);
        }
    }
    void drawings() { for (const Drawing& d : kDrawings) each([&] { drawing(d); }); }
};
