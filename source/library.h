// library.dat: every other model and picture (docs/files.md explains the format), with the game's own motions. Part of viewer.cpp.
#pragma once
#include "stage.h"

#include <array>
#include <map>
#include <string>

struct PictureInfo { uint32_t offset, width, height; uint8_t wrapU, wrapV, indexed, clear; uint32_t palettes; };
struct Move { std::string name; uint16_t number; uint8_t group; int horse; uint32_t offset, bytes; };
struct MoveSet { std::string name; std::vector<Move> moves; };
struct Style { std::string name; std::vector<int> sets; int right, left; };
struct Thing {
    int category = 0;
    std::string name, about;
    int model = -1, picture = -1;
    float hip = 1;
    int face = -1, colours = 1, colour = 0;
    bool upright = false, behind = false; // stood on its end (weapons); looked at from behind (banners: their writing)
    std::vector<Style> styles;
};
struct Category { std::string key, name; uint32_t cover; };

constexpr int kFaceGroup = 10; // moves of the face only: played over the standing one

struct Library {
    std::vector<Category> categories;
    std::vector<PictureInfo> pictures;
    std::vector<std::array<uint32_t, 2>> models;
    std::vector<MoveSet> sets;
    std::vector<Thing> things;
    int bow = -1, horse = -1, horseSet = -1, arrow = -1;
    mutable std::ifstream file;
    uint64_t start = 0;

    std::vector<uint8_t> read(uint32_t offset, size_t bytes) const
    {
        std::vector<uint8_t> out(bytes);
        file.clear();
        file.seekg(std::streamoff(start + offset));
        file.read(reinterpret_cast<char*>(out.data()), std::streamsize(bytes));
        if (!file) std::fill(out.begin(), out.end(), uint8_t(0));
        return out;
    }
    bool load(const fs::path& path)
    {
        file.open(path, std::ios::binary);
        char magic[8]{};
        uint32_t head[2]{};
        file.read(magic, 8); file.read(reinterpret_cast<char*>(head), 8);
        if (!file || std::memcmp(magic, "DW2ASSET", 8) != 0 || head[0] != 2 || head[1] > 50'000'000u) return false;
        const std::vector<uint8_t> index = read(16, head[1]);
        start = 16 + uint64_t(head[1]);
        size_t at = 0;
        const auto raw = [&](void* to, size_t n) { if (at + n <= index.size()) std::memcpy(to, index.data() + at, n); at += n; };
        const auto word = [&] { uint32_t v = 0; raw(&v, 4); return v; };
        const auto whole = [&] { return int(word()); };
        const auto byte = [&] { uint8_t v = 0; raw(&v, 1); return v; };
        const auto text = [&] { uint16_t n = 0; raw(&n, 2); std::string s(n, ' '); raw(s.data(), n); return s; };
        const auto count = [&] { return std::min<uint32_t>(word(), 1'000'000u); };
        categories.resize(count());
        for (auto& c : categories) { c.key = text(); c.name = text(); c.cover = word(); }
        pictures.resize(count());
        static_assert(sizeof(PictureInfo) == 20);
        for (auto& p : pictures) raw(&p, sizeof(p));
        models.resize(count());
        for (auto& m : models) raw(&m, 8);
        sets.resize(count());
        for (auto& s : sets) {
            s.name = text(); s.moves.resize(count());
            for (auto& m : s.moves) { m.name = text(); raw(&m.number, 2); m.group = byte(); m.horse = int(byte()) - 1; m.offset = word(); m.bytes = word(); }
        }
        things.resize(count());
        for (auto& t : things) {
            t.category = byte(); t.name = text(); t.about = text(); t.model = whole(); t.picture = whole(); raw(&t.hip, 4); t.face = whole(); t.colours = whole(); t.colour = whole();
            const uint8_t stand = byte(); t.upright = stand == 1; t.behind = stand == 2; t.styles.resize(byte());
            for (auto& s : t.styles) { s.name = text(); s.sets.resize(byte()); for (int& k : s.sets) k = whole(); s.right = whole(); s.left = whole(); }
        }
        bow = whole(); horse = whole(); horseSet = whole(); arrow = whole();
        return at == index.size() && !things.empty();
    }
    // A picture with one of its palettes, as RGBA.
    std::vector<uint8_t> pixels(int which, int palette) const
    {
        const PictureInfo& p = pictures[size_t(which)];
        const size_t dots = size_t(p.width) * p.height;
        if (!p.indexed) return read(p.offset, dots * 4);
        const std::vector<uint8_t> in = read(p.offset, dots + size_t(p.palettes) * 1024);
        const uint8_t* colours = in.data() + dots + size_t(std::clamp(palette, 0, int(p.palettes) - 1)) * 1024;
        std::vector<uint8_t> out(dots * 4);
        for (size_t i = 0; i < dots; ++i) std::memcpy(&out[i * 4], colours + in[i] * 4, 4);
        return out;
    }
    Texture2D texture(int which, int palette, bool smooth) const
    {
        if (which < 0 || size_t(which) >= pictures.size()) return {};
        const PictureInfo& p = pictures[size_t(which)];
        std::vector<uint8_t> dots = pixels(which, palette);
        if (smooth && p.clear) spread(dots, int(p.width), int(p.height));
        Texture2D t = LoadTextureFromImage(Image{dots.data(), int(p.width), int(p.height), 1, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8});
        if (smooth) { GenTextureMipmaps(&t); SetTextureFilter(t, TEXTURE_FILTER_TRILINEAR); rlTextureParameters(t.id, RL_TEXTURE_FILTER_ANISOTROPIC, 8); }
        rlTextureParameters(t.id, RL_TEXTURE_WRAP_S, p.wrapU ? RL_TEXTURE_WRAP_CLAMP : RL_TEXTURE_WRAP_REPEAT);
        rlTextureParameters(t.id, RL_TEXTURE_WRAP_T, p.wrapV ? RL_TEXTURE_WRAP_CLAMP : RL_TEXTURE_WRAP_REPEAT);
        return t;
    }
    // See-through dots get the colour of their neighbours, so that smoothing does not draw a dark edge around leaves.
    static void spread(std::vector<uint8_t>& a, int w, int h)
    {
        std::vector<uint8_t> known(size_t(w) * h);
        size_t left = 0;
        for (size_t i = 0; i < known.size(); ++i) { known[i] = a[i * 4 + 3] > 0; left += !known[i]; }
        if (left == known.size()) return;
        for (int round = 0; round < 16 && left; ++round) {
            const std::vector<uint8_t> before = known;
            for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) {
                const size_t i = size_t(y) * w + x;
                if (before[i]) continue;
                int sum[3]{}, n = 0;
                for (int dy = -1; dy <= 1; ++dy) for (int dx = -1; dx <= 1; ++dx) {
                    const size_t j = size_t((y + dy + h) % h) * w + size_t((x + dx + w) % w);
                    if (!before[j]) continue;
                    for (int k = 0; k < 3; ++k) sum[k] += a[j * 4 + k];
                    ++n;
                }
                if (!n) continue;
                for (int k = 0; k < 3; ++k) a[i * 4 + k] = uint8_t(sum[k] / n);
                known[i] = 1; --left;
            }
        }
    }
};

// ---------------------------------------------------------------- places and turns, as the game has them: v' = v * M
struct Place { float m[4][3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}, {0, 0, 0}}; };
inline Place operator*(const Place& a, const Place& b)
{
    Place r;
    for (int i = 0; i < 4; ++i) for (int k = 0; k < 3; ++k) r.m[i][k] = a.m[i][0] * b.m[0][k] + a.m[i][1] * b.m[1][k] + a.m[i][2] * b.m[2][k] + (i == 3 ? b.m[3][k] : 0.0f);
    return r;
}
inline Place turned(const float* r, const float* move) // X first, then Y, then Z
{
    const float sx = std::sin(r[0]), cx = std::cos(r[0]), sy = std::sin(r[1]), cy = std::cos(r[1]), sz = std::sin(r[2]), cz = std::cos(r[2]);
    const Place x{{{1, 0, 0}, {0, cx, sx}, {0, -sx, cx}, {0, 0, 0}}}, y{{{cy, 0, -sy}, {0, 1, 0}, {sy, 0, cy}, {0, 0, 0}}}, z{{{cz, sz, 0}, {-sz, cz, 0}, {0, 0, 1}, {move[0], move[1], move[2]}}};
    return x * y * z;
}
// From the game's space (up is -y, 100 units) to the viewer's, for things whose corners are already in the viewer's.
inline Matrix seen(const Place& p)
{
    const float f[3] = {1, -1, -1};
    const auto v = [&](int i, int k) { return p.m[i][k] * f[i] * f[k]; };
    Matrix r = MatrixIdentity();
    r.m0 = v(0, 0); r.m4 = v(1, 0); r.m8 = v(2, 0); r.m12 = p.m[3][0] / 100;
    r.m1 = v(0, 1); r.m5 = v(1, 1); r.m9 = v(2, 1); r.m13 = -p.m[3][1] / 100;
    r.m2 = v(0, 2); r.m6 = v(1, 2); r.m10 = v(2, 2); r.m14 = -p.m[3][2] / 100;
    return r;
}

struct Box {
    Vector3 min{1e9f, 1e9f, 1e9f}, max{-1e9f, -1e9f, -1e9f};
    void add(Vector3 p) { min = Vector3Min(min, p); max = Vector3Max(max, p); }
    bool empty() const { return min.x > max.x; }
};

// ---------------------------------------------------------------- models
struct Corner { float at[3], uv[2], normal[3]; uint8_t colour[4]; };
struct BoneCorner { float uv[2]; uint16_t bone[2]; float at[2][4], normal[2][3]; };
struct Bone { int32_t parent; float turn[3], move[3]; };
struct Part { int32_t picture, row, layer; uint32_t first, count; float scrollU, scrollV, alpha; };
static_assert(sizeof(Corner) == 36 && sizeof(BoneCorner) == 68 && sizeof(Bone) == 28 && sizeof(Part) == 32);

constexpr const char* kModelVs = R"(#version 330
layout(location = 0) in vec3 position; layout(location = 1) in vec2 uv; layout(location = 2) in vec3 normal; layout(location = 3) in vec4 color;
uniform mat4 viewProjection, world; uniform vec2 scroll; uniform vec3 toLight; uniform vec2 strength; // strength: all around, from the light
out vec2 at; out vec3 tint;
void main() {
    gl_Position = viewProjection * (world * vec4(position, 1.0));
    vec3 n = mat3(world) * normal; float size = length(n);
    at = uv + scroll; tint = color.rgb * (255.0 / 128.0) * (strength.x + strength.y * max(size > 0.0 ? dot(n / size, toLight) : 0.0, 0.0));
})";
constexpr const char* kModelFs = R"(#version 330
in vec2 at; in vec3 tint; out vec4 result;
uniform sampler2D picture; uniform float alpha; uniform int edges;
void main() {
    vec4 t = texture(picture, at);
    vec2 texels = at * vec2(textureSize(picture, 0)), dx = dFdx(texels), dy = dFdy(texels);
    float a = t.a * (1.0 + max(0.0, 0.5 * log2(max(dot(dx, dx), dot(dy, dy)))) * 0.25);
    if (edges == 1 ? a >= 0.5 || a < 0.03 : a < 0.5) discard;
    result = vec4(min(t.rgb * tint, vec3(1.0)), edges == 1 ? a * alpha : alpha);
})";

struct ModelShader {
    Shader shader{};
    int viewProjection = 0, world = 0, scroll = 0, toLight = 0, strength = 0, alpha = 0, edges = 0;
    void load()
    {
        shader = LoadShaderFromMemory(kModelVs, kModelFs);
        const auto at = [&](const char* n) { return GetShaderLocation(shader, n); };
        viewProjection = at("viewProjection"); world = at("world"); scroll = at("scroll"); toLight = at("toLight"); strength = at("strength"); alpha = at("alpha"); edges = at("edges");
    }
};

struct GameModel {
    int which = -1;
    Box box;
    std::vector<Bone> bones;
    std::vector<Part> parts;
    std::vector<BoneCorner> skin;
    std::vector<Corner> corners, triangles; // corners: every shape after the other
    std::vector<uint32_t> indices;
    size_t cornerCount = 0;
    uint32_t shapes = 1;
    float gain = 1; // for models with dark colours of their own
    unsigned int vao = 0, vbo = 0;
    std::vector<Texture2D> textures;
    std::vector<std::array<int, 2>> textureOf; // picture, palette
    std::vector<int> partTexture;

    void unload()
    {
        dropTextures();
        if (vbo) rlUnloadVertexBuffer(vbo);
        if (vao) rlUnloadVertexArray(vao);
        *this = {};
    }
    void dropTextures()
    {
        for (const auto& t : textures) UnloadTexture(t);
        textures.clear(); textureOf.clear(); partTexture.clear();
    }
    void colour(const Library& lib, int set, int step)
    {
        dropTextures();
        for (const Part& p : parts) {
            const std::array<int, 2> want{p.picture, set * step + p.row};
            size_t i = 0;
            while (i < textureOf.size() && textureOf[i] != want) ++i;
            if (i == textureOf.size()) { textureOf.push_back(want); textures.push_back(lib.texture(want[0], want[1], true)); }
            partTexture.push_back(int(i));
        }
    }
    bool load(const Library& lib, int number, int set = 0, int step = 4)
    {
        unload();
        if (number < 0 || size_t(number) >= lib.models.size()) return false;
        const std::vector<uint8_t> b = lib.read(lib.models[size_t(number)][0], lib.models[size_t(number)][1]);
        uint32_t head[6]{};
        float size[6]{};
        if (b.size() < 48) return false;
        std::memcpy(head, b.data(), 24); std::memcpy(size, b.data() + 24, 24);
        const size_t each = head[0] ? sizeof(BoneCorner) : sizeof(Corner);
        if (48 + size_t(head[1]) * sizeof(Bone) + size_t(head[2]) * sizeof(Part) + size_t(head[3]) * head[5] * each + size_t(head[4]) * 4 != b.size()) return false;
        which = number; cornerCount = head[3]; shapes = head[5];
        box.min = {size[0], size[1], size[2]}; box.max = {size[3], size[4], size[5]};
        const uint8_t* p = b.data() + 48;
        const auto take = [&](auto& to, size_t n) { to.resize(n); std::memcpy(to.data(), p, n * sizeof(to[0])); p += n * sizeof(to[0]); };
        take(bones, head[1]); take(parts, head[2]);
        if (head[0]) { take(skin, head[3]); corners.resize(head[3]); } else take(corners, size_t(head[3]) * head[5]);
        take(indices, head[4]);
        for (const uint32_t i : indices) if (i >= cornerCount) { unload(); return false; }
        for (const auto& s : skin) if (s.bone[0] >= bones.size() || s.bone[1] >= bones.size()) { unload(); return false; }
        for (size_t i = 0; i < skin.size(); ++i) { std::memcpy(corners[i].uv, skin[i].uv, 8); std::memset(corners[i].colour, 128, 4); }
        if (!head[0] && !indices.empty()) {
            double sum = 0;
            for (const uint32_t i : indices) sum += (corners[i].colour[0] + corners[i].colour[1] + corners[i].colour[2]) / 384.0;
            gain = std::clamp(float(double(indices.size()) / std::max(sum, 1.0)), 1.0f, 2.4f);
        }
        triangles.resize(indices.size());
        for (size_t i = 0; i < indices.size(); ++i) triangles[i] = corners[indices[i]];
        vao = rlLoadVertexArray();
        rlEnableVertexArray(vao);
        vbo = rlLoadVertexBuffer(triangles.data(), int(triangles.size() * sizeof(Corner)), head[0] || shapes > 1);
        rlSetVertexAttribute(0, 3, RL_FLOAT, false, 36, 0); rlEnableVertexAttribute(0);
        rlSetVertexAttribute(1, 2, RL_FLOAT, false, 36, 12); rlEnableVertexAttribute(1);
        rlSetVertexAttribute(2, 3, RL_FLOAT, false, 36, 20); rlEnableVertexAttribute(2);
        rlSetVertexAttribute(3, 4, RL_UNSIGNED_BYTE, true, 36, 32); rlEnableVertexAttribute(3);
        rlDisableVertexArray();
        colour(lib, set, step);
        return true;
    }
    void send()
    {
        for (size_t i = 0; i < indices.size(); ++i) { std::memcpy(triangles[i].at, corners[indices[i]].at, 12); std::memcpy(triangles[i].normal, corners[indices[i]].normal, 12); }
        rlUpdateVertexBuffer(vbo, triangles.data(), int(triangles.size() * sizeof(Corner)), 0);
    }
    // The skin on its bones: a corner lies on two bones, its places are already multiplied by their weights.
    void bend(const std::vector<Place>& at)
    {
        box = {};
        for (size_t i = 0; i < skin.size(); ++i) {
            const BoneCorner& s = skin[i];
            float p[3]{}, n[3]{};
            for (int b = 0; b < 2; ++b) {
                const Place& w = at[s.bone[b]];
                for (int k = 0; k < 3; ++k) {
                    p[k] += s.at[b][0] * w.m[0][k] + s.at[b][1] * w.m[1][k] + s.at[b][2] * w.m[2][k] + s.at[b][3] * w.m[3][k];
                    n[k] += s.normal[b][0] * w.m[0][k] + s.normal[b][1] * w.m[1][k] + s.normal[b][2] * w.m[2][k];
                }
            }
            Corner& c = corners[i];
            c.at[0] = p[0] / 100; c.at[1] = -p[1] / 100; c.at[2] = -p[2] / 100;
            c.normal[0] = n[0]; c.normal[1] = -n[1]; c.normal[2] = -n[2];
            box.add({c.at[0], c.at[1], c.at[2]});
        }
        send();
    }
    // Memory card icons: from one shape to the next.
    void change(double time)
    {
        if (shapes < 2) return;
        const double at = std::fmod(time * 6.0, double(shapes));
        const size_t a = size_t(at), b = (a + 1) % shapes;
        const float s = float(at - double(a));
        for (size_t i = 0; i < indices.size(); ++i) {
            const Corner &x = corners[a * cornerCount + indices[i]], &y = corners[b * cornerCount + indices[i]];
            for (int k = 0; k < 3; ++k) triangles[i].at[k] = x.at[k] + (y.at[k] - x.at[k]) * s;
        }
        rlUpdateVertexBuffer(vbo, triangles.data(), int(triangles.size() * sizeof(Corner)), 0);
    }
    void draw(const ModelShader& sh, const Matrix& place, double time, int edges) const
    {
        if (!vao) return;
        rlSetUniformMatrix(sh.world, place);
        rlEnableVertexArray(vao);
        for (size_t i = 0; i < parts.size(); ++i) {
            const Part& p = parts[i];
            if (edges && p.layer != 1) continue;
            rlActiveTextureSlot(0); rlEnableTexture(textures[size_t(partTexture[i])].id);
            const Vector2 scroll{float(std::fmod(time * 60.0 * p.scrollU, 1.0)), float(std::fmod(time * 60.0 * p.scrollV, 1.0))};
            rlSetUniform(sh.scroll, &scroll, RL_SHADER_UNIFORM_VEC2, 1);
            rlSetUniform(sh.alpha, &p.alpha, RL_SHADER_UNIFORM_FLOAT, 1);
            rlDrawVertexArray(int(p.first), int(p.count));
        }
        rlDisableVertexArray();
    }
};

// ---------------------------------------------------------------- the game's motions
// The game moves only the bones of the horse's skin (run_motion 0x212E70). Its moves also turn bone 20, the saddle, by a quarter or a half: that is left out,
// or the rider would sit sideways.
constexpr uint32_t kHorseBones = 20;
inline uint32_t moveFrames(const std::vector<uint8_t>& b) { uint32_t n[2]{}; if (b.size() >= 8) std::memcpy(n, b.data(), 8); return n[1]; }
// run_frame_motion 0x212AE8: channels {bone | axis << 8 | floats a key << 13 | keys << 18}; a key {end frame, a, b, c, d}: a s^3 + b s^2 + c s + d.
inline void sampleMove(const std::vector<uint8_t>& b, float t, std::vector<std::array<float, 6>>& pose, float hip, uint32_t bones = 256)
{
    uint32_t channels = 0;
    if (b.size() < 8) return;
    std::memcpy(&channels, b.data(), 4);
    size_t at = 8;
    for (uint32_t c = 0; c < channels && at + 4 <= b.size(); ++c) {
        uint32_t w = 0;
        std::memcpy(&w, b.data() + at, 4); at += 4;
        const uint32_t bone = w & 255, axis = w >> 8 & 31, wide = w >> 13 & 7, keys = w >> 18;
        const size_t bytes = size_t(wide) * keys * 4;
        if (at + bytes > b.size() || !keys) return;
        const auto key = [&](uint32_t k, uint32_t i) { float f = 0; std::memcpy(&f, b.data() + at + (size_t(k) * wide + i) * 4, 4); return f; };
        float value = key(0, 0);
        if (wide == 5) {
            uint32_t k = 0;
            while (k + 1 < keys && key(k, 0) <= t) ++k;
            const float from = k ? key(k - 1, 0) : 0.0f, end = key(k, 0), s = end != from ? std::min((t - from) / (end - from), 1.0f) : 0.0f;
            value = ((key(k, 1) * s + key(k, 2)) * s + key(k, 3)) * s + key(k, 4);
        }
        if (bone < pose.size() && bone < bones && axis < 6) pose[bone][axis] = bone == 0 && axis == 4 ? value * hip : value;
        at += bytes;
    }
}
inline std::vector<Place> placeBones(const GameModel& m, const std::vector<std::array<float, 6>>& pose, const Place& base)
{
    const size_t n = m.bones.size();
    std::vector<Place> own(n), out(n);
    std::vector<uint8_t> done(n);
    for (size_t i = 0; i < n; ++i) own[i] = turned(pose[i].data(), pose[i].data() + 3);
    const auto place = [&](auto&& self, size_t i, int depth) -> const Place& { // (parents can come later in the list)
        if (!done[i]) { const int p = m.bones[i].parent; out[i] = own[i] * (p < 0 || size_t(p) >= n || depth > 100 ? base : self(self, size_t(p), depth + 1)); done[i] = 1; }
        return out[i];
    };
    for (size_t i = 0; i < n; ++i) place(place, i, 0);
    return out;
}
inline std::vector<std::array<float, 6>> restPose(const GameModel& m)
{
    std::vector<std::array<float, 6>> p(m.bones.size());
    for (size_t i = 0; i < p.size(); ++i) { std::memcpy(p[i].data(), m.bones[i].turn, 12); std::memcpy(p[i].data() + 3, m.bones[i].move, 12); }
    return p;
}

// ---------------------------------------------------------------- a thing as it is shown: colours, weapon, move, horse
struct Figure {
    const Library* lib = nullptr;
    int thing = -1, colour = 0, style = 0, move = -1; // move: in `moves`; -1: as it was modelled
    bool armed = true;
    double frame = 0, wait = 0;
    GameModel body, right, left, bow, arrow, horse;
    std::vector<const Move*> moves;
    std::vector<uint8_t> motion, horseMotion, faceMotion, before;
    std::vector<Place> at, horseAt;
    bool loops = true, ended = false;
    Vector3 root{};

    const Thing& info() const { return lib->things[size_t(thing)]; }
    int colourCount() const { return std::max(1, std::abs(info().colours)); }
    bool people() const { return !body.skin.empty() && !moves.empty(); }
    bool human() const { return people() && body.bones.size() > 50; } // (a horse has 45)
    void close() { body.unload(); right.unload(); left.unload(); bow.unload(); arrow.unload(); horse.unload(); moves.clear(); faceMotion.clear(); thing = -1; move = -1; }

    bool open(const Library& l, int which)
    {
        close();
        lib = &l; thing = which; colour = info().colour; style = 0; armed = true;
        if (info().model < 0) return true;
        if (!body.load(l, info().model, colour, info().colours < 0 ? 1 : 4)) return false;
        setStyle(0);
        return true;
    }
    void setColour(int c)
    {
        colour = (c + colourCount()) % colourCount();
        if (body.vao) body.colour(*lib, colour, info().colours < 0 ? 1 : 4);
    }
    void setStyle(int s)
    {
        const Thing& t = info();
        if (t.styles.empty()) { move = -1; return; }
        const int number = move >= 0 && moves[size_t(move)]->group != kFaceGroup ? moves[size_t(move)]->number : 0;
        style = (s + int(t.styles.size())) % int(t.styles.size());
        const Style& st = t.styles[size_t(style)];
        moves.clear();
        for (const int k : st.sets) for (const Move& m : lib->sets[size_t(k)].moves) moves.push_back(&m);
        if (t.face >= 0) for (const Move& m : lib->sets[size_t(t.face)].moves) moves.push_back(&m);
        if (st.right >= 0) right.load(*lib, st.right); else right.unload();
        if (st.left >= 0) left.load(*lib, st.left); else left.unload();
        if (moves.empty()) { move = -1; return; }
        int pick = 0;
        for (size_t i = 0; i < moves.size(); ++i) if (moves[i]->number == number && moves[i]->group != kFaceGroup) { pick = int(i); break; }
        setMove(pick);
    }
    void setMove(int m)
    {
        move = (m + int(moves.size())) % int(moves.size());
        const Move* chosen = moves[size_t(move)];
        faceMotion.clear();
        if (chosen->group == kFaceGroup) {
            faceMotion = lib->read(chosen->offset, chosen->bytes);
            for (const Move* one : moves) if (one->group != kFaceGroup && one->number == 0) { chosen = one; break; }
        }
        const Move& mv = *chosen;
        motion = lib->read(mv.offset, mv.bytes);
        // Getting off and falling off begin in the saddle; for one officer they hold nothing but his way.
        before.clear();
        if (mv.number == 0x52 || mv.number == 0x5E || mv.number == 0x5F)
            for (const Move* one : moves) if (one->number == 0x51 && one->group != kFaceGroup) { before = lib->read(one->offset, one->bytes); break; }
        frame = wait = 0; ended = false;
        if (mv.horse >= 0 && lib->horse >= 0) {
            if (!horse.vao) horse.load(*lib, lib->horse, 0, 1);
            const Move& h = lib->sets[size_t(lib->horseSet)].moves[size_t(mv.horse)];
            horseMotion = lib->read(h.offset, h.bytes);
        }
        if (isAiming(mv.number)) { if (!bow.vao) bow.load(*lib, lib->bow); if (!arrow.vao) arrow.load(*lib, lib->arrow); }
        // Does the last frame lead back to the first? Then it goes round and round, else it rests a moment at its end.
        pose(float(std::max(1u, moveFrames(motion)) - 1));
        const std::vector<Place> end = at;
        pose(0);
        float apart = 0;
        for (size_t i = 0; i < std::min<size_t>(34, at.size()); ++i) for (int k = 0; k < 3; ++k) apart = std::max(apart, std::fabs(end[i].m[3][k] - at[i].m[3][k]));
        loops = apart < 9.0f;
    }
    bool rides() const { return move >= 0 && moves[size_t(move)]->horse >= 0 && horse.vao; }
    // For an arrow (its tip is at +x): from one hand through the other, whatever the hand's own turn.
    static Place fromTo(const Place& a, const Place& b)
    {
        const Vector3 from{a.m[3][0], a.m[3][1], a.m[3][2]}, way = Vector3Normalize(Vector3Subtract({b.m[3][0], b.m[3][1], b.m[3][2]}, from));
        const Vector3 y = Vector3Normalize(Vector3CrossProduct({0, 0.6f, 0.8f}, way)), z = Vector3CrossProduct(way, y);
        return {{{way.x, way.y, way.z}, {y.x, y.y, y.z}, {z.x, z.y, z.z}, {from.x, from.y, from.z}}};
    }
    static bool isAiming(int number) { return number >= 0x43 && number <= 0x4E; }
    int number() const { return move < 0 || moves[size_t(move)]->group == kFaceGroup ? -1 : moves[size_t(move)]->number; }
    bool aims() const { return isAiming(number()) && bow.vao && !info().styles.empty(); }
    bool ownBow() const { return info().styles[size_t(style)].name.find("ow") != std::string::npos; } // bowmen and crossbowmen; everybody else is given a bow for these moves
    // An arrow in the right hand, as the game does it. (Everybody else's last shooting move was never meant to be seen: there it would go through his head.)
    bool arrowOn() const { return aims() && arrow.vao && (number() == 0x44 || (number() == 0x4E && ownBow())); }
    void advance(double dt)
    {
        ended = false;
        if (move < 0) return;
        const double length = std::max(1u, moveFrames(motion));
        if (wait > 0) { wait -= dt; if (wait <= 0) { frame = 0; ended = true; } return; }
        frame += dt * 60.0;
        if (loops) { if (frame >= length) { frame = std::fmod(frame, length); ended = true; } }
        else if (frame >= length - 1) { frame = length - 1; wait = 0.5; }
    }
    // Every bone's own turn and place at a moment: his, and his horse's when he rides.
    void locals(float t, std::vector<std::array<float, 6>>& p, std::vector<std::array<float, 6>>& h) const
    {
        p = restPose(body); h.clear();
        if (move < 0) return;
        if (rides()) {
            h = restPose(horse);
            const int m = moves[size_t(move)]->horse;
            const bool once = m >= 3 && m != 7 && m < 10; // setting off, turning, stopping, rearing up: the last frame stays; all others go round
            const float length = float(std::max(1u, moveFrames(horseMotion)));
            sampleMove(horseMotion, once ? std::min(t, length - 1) : std::fmod(t, length), h, 1.0f, kHorseBones);
        }
        // Some moves leave out how the left hand holds things (in the game it stays as before). All others turn it like this:
        if (aims() && p.size() > 33) { p[33][0] = PI / 2; p[33][1] = 0; p[33][2] = -PI / 2; }
        if (!before.empty()) sampleMove(before, 0, p, info().hip);
        sampleMove(motion, t, p, info().hip);
        if (!faceMotion.empty()) { // there, a moment's rest, and back
            const float last = float(std::max(1u, moveFrames(faceMotion)) - 1), round = std::fmod(t, 2 * last + 40);
            sampleMove(faceMotion, round < last ? round : round < last + 20 ? last : round < 2 * last + 20 ? 2 * last + 20 - round : 0.0f, p, 1.0f);
        }
    }
    void pose(float t)
    {
        if (!body.skin.size()) return;
        std::vector<std::array<float, 6>> p, h;
        locals(t, p, h);
        Place base;
        if (!h.empty()) { horseAt = placeBones(horse, h, {}); horse.bend(horseAt); base = horseAt[kHorseBones]; } // the rider's root hangs on the saddle
        at = placeBones(body, p, base);
        body.bend(at);
        root = {at[0].m[3][0] / 100, -at[0].m[3][1] / 100, -at[0].m[3][2] / 100};
    }
    // Everything drawn, with its place.
    template <class F> void each(F&& f)
    {
        if (!body.vao) return;
        f(body, thing >= 0 && info().upright ? MatrixRotateZ(PI / 2) : MatrixIdentity());
        if (move >= 0 && at.size() > 33) {
            if (arrowOn() && armed) f(arrow, seen(ownBow() ? at[32] : fromTo(at[32], at[33])));
            if (aims() && !ownBow()) { if (armed) f(bow, seen(at[33])); }
            else if (armed) { if (right.vao) f(right, seen(at[32])); if (left.vao) f(left, seen(at[33])); }
            if (rides()) f(horse, MatrixIdentity());
        }
    }
    Box box(bool weapons)
    {
        Box b;
        each([&](const GameModel& m, const Matrix& w) {
            if (!weapons && &m != &body && &m != &horse) return;
            for (int i = 0; i < 8; ++i) b.add(Vector3Transform({i & 1 ? m.box.max.x : m.box.min.x, i & 2 ? m.box.max.y : m.box.min.y, i & 4 ? m.box.max.z : m.box.min.z}, w));
        });
        return b;
    }
    void draw(const ModelShader& sh, const Matrix& viewProjection, Vector3 toLight, double time, float light)
    {
        rlDrawRenderBatchActive();
        rlDisableBackfaceCulling(); rlEnableDepthTest(); rlEnableDepthMask();
        rlEnableShader(sh.shader.id);
        rlSetUniformMatrix(sh.viewProjection, viewProjection);
        rlSetUniform(sh.toLight, &toLight, RL_SHADER_UNIFORM_VEC3, 1);
        // The game's people by day: 0.4 all around + 0.9 from the sun. Scenery has darker colours of its own, made for the light of its stage: more for it.
        const Vector2 strength{0.42f * light * body.gain, 0.9f * light * body.gain};
        rlSetUniform(sh.strength, &strength, RL_SHADER_UNIFORM_VEC2, 1);
        for (int edges = 0; edges < 2; ++edges) {
            rlSetUniform(sh.edges, &edges, RL_SHADER_UNIFORM_INT, 1);
            if (edges) { rlEnableColorBlend(); rlDisableDepthMask(); rlSetBlendFactorsSeparate(RL_SRC_ALPHA, RL_ONE_MINUS_SRC_ALPHA, RL_ONE, RL_ONE_MINUS_SRC_ALPHA, RL_FUNC_ADD, RL_FUNC_ADD); rlSetBlendMode(RL_BLEND_CUSTOM_SEPARATE); rlEnableShader(sh.shader.id); } // (changing the mode switches the shader off)
            else rlDisableColorBlend();
            each([&](const GameModel& m, const Matrix& w) { m.draw(sh, w, time, edges); });
        }
        rlEnableDepthMask(); rlDisableTexture(); rlDisableShader();
        rlDisableDepthTest(); rlEnableColorBlend(); rlSetBlendMode(RL_BLEND_ALPHA); rlEnableBackfaceCulling();
    }
};
