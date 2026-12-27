// The 8 stages: reading stages/<n>.stage (docs/files.md explains the format) and drawing them. Part of viewer.cpp.
#pragma once
#include <raylib.h>
#include <raymath.h>
#include <rlgl.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <utility>
#include <vector>

namespace fs = std::filesystem;

constexpr int kStages = 8;
constexpr const char* kNames[kStages] = {"The Yellow Turban Rebellion", "Hu Lao Gate", "Guan Du", "Chang Ban", "Chi Bi", "He Fei", "Yi Ling", "Wu Zhang Plains"};

struct Batch {
    int32_t texture, layer;
    uint32_t first, count;
    float min[3], max[3], scrollU, scrollV, alpha;
};
static_assert(sizeof(Batch) == 52);

struct Stage {
    unsigned int vao = 0, vbo = 0;
    std::vector<Texture2D> textures, sky;
    std::vector<Batch> batches;
    float fogNear = 40, fogFar = 50;
    Vector3 fog{}, skyTop{}, skyBright{};
    bool loaded = false;
};

// ---------------------------------------------------------------- shaders
constexpr const char* kWorldVs = R"(#version 330
layout(location = 0) in vec3 position; layout(location = 1) in vec2 uv; layout(location = 2) in vec4 color;
uniform mat4 viewProjection; uniform vec2 scroll; uniform vec3 eye;
out vec2 at; out vec3 tint; out float away;
void main() { gl_Position = viewProjection * vec4(position, 1.0); at = uv + scroll; tint = color.rgb * (255.0 / 128.0); away = distance(position, eye); })";
// The GS: texture x colour / 128, at most white. Texels that are see-through are not drawn.
constexpr const char* kWorldFs = R"(#version 330
in vec2 at; in vec3 tint; in float away; out vec4 result;
uniform sampler2D picture; uniform float alpha, light; uniform vec4 fog; uniform float fogFar; uniform int edges;
void main() {
    vec4 t = texture(picture, at);
    // Leaves far away: their averaged pictures get thinner and thinner; this keeps about as much of them as there is near by.
    vec2 texels = at * vec2(textureSize(picture, 0)), dx = dFdx(texels), dy = dFdy(texels);
    float a = t.a * (1.0 + max(0.0, 0.5 * log2(max(dot(dx, dx), dot(dy, dy)))) * 0.25);
    if (edges == 1 ? a >= 0.5 || a < 0.03 : a < 0.5) discard; // edges: only the soft rims of leaves, blended over what is behind them
    vec3 c = min(t.rgb * tint, vec3(1.0)) * light;
    if (fog.a > 0.0) c = mix(c, fog.rgb * light, clamp((away - fog.a) / (fogFar - fog.a), 0.0, 1.0));
    result = vec4(min(c, vec3(1.0)), edges == 1 ? a * alpha : alpha);
})";
constexpr const char* kSkyVs = R"(#version 330
layout(location = 0) in vec3 position; out vec2 screen;
void main() { screen = position.xy; gl_Position = vec4(position.xy, 1.0, 1.0); })";
// The game's sky is a band of clouds behind everything, blending into one colour above and into the fog's colour below. Here it stands around
// the stage: the pictures go round four times, from the horizon to 38 degrees.
constexpr const char* kSkyFs = R"(#version 330
in vec2 screen; out vec4 result;
uniform sampler2D a, b, c, d; uniform int kind; uniform vec3 right, up, forward, fogColor, topColor, bright; uniform vec2 lens; uniform float light, drift;
vec4 band(sampler2D one, sampler2D two, float turn, float v) {
    float k = turn * 4.0; vec2 t = vec2(clamp(fract(k), 0.002, 0.998), clamp(v, 0.004, 0.996)); // (to the middle of the edge dots: no seam)
    vec2 dx = dFdx(vec2(k, v)), dy = dFdy(vec2(k, v));
    if (abs(dx.x) > 0.5) dx = vec2(0.0); if (abs(dy.x) > 0.5) dy = vec2(0.0);
    return int(floor(k)) % 2 == 0 ? textureGrad(one, t, dx, dy) : textureGrad(two, t, dx, dy);
}
void main() {
    vec3 way = normalize(forward + right * screen.x * lens.x + up * screen.y * lens.y);
    float height = asin(clamp(way.y, -1.0, 1.0)), turn = fract(atan(way.x, -way.z) / 6.2831853 + 1.0);
    float v = 1.0 - height / 0.66;                                      // 1 at the horizon, 0 at the band's upper edge
    vec3 color = fogColor;
    if (height > 0.0) {
        if (v <= 0.0) color = topColor;
        else if (kind == 0) color = band(a, b, fract(turn + drift), v).rgb * bright;
        else {                                                          // night: stars, moon, thin clouds (Yi Ling)
            color = band(a, a, turn, v).rgb * bright;
            vec2 m = vec2(turn - 0.49, height - 0.45) * vec2(6.2831853 * cos(height), 1.0) / 0.13 + 0.5;
            vec3 moon = m.x > 0.0 && m.x < 1.0 && m.y > 0.0 && m.y < 1.0 ? textureLod(b, vec2(m.x, 1.0 - m.y), 0.0).rgb : vec3(0.0);
            color = max(color, moon);
            if (kind == 2) { vec4 cloud = band(c, d, fract(turn + drift), v); color = mix(color, cloud.rgb * bright, cloud.a); }
        }
        color = mix(topColor, color, smoothstep(0.0, 0.12, v));
        color = mix(fogColor, color, smoothstep(0.0, 0.06, height));
    }
    result = vec4(min(color * light, vec3(1.0)), 1.0);
})";

struct Shaders {
    Shader world{}, sky{};
    int viewProjection, scroll, eye, alpha, light, fog, fogFar, edges;
    int right, up, forward, fogColor, topColor, bright, lens, skyLight, drift, kind, pictures[4];
    unsigned int quad = 0, quadBuffer = 0;
    void load()
    {
        world = LoadShaderFromMemory(kWorldVs, kWorldFs);
        sky = LoadShaderFromMemory(kSkyVs, kSkyFs);
        const auto w = [&](const char* n) { return GetShaderLocation(world, n); };
        const auto s = [&](const char* n) { return GetShaderLocation(sky, n); };
        viewProjection = w("viewProjection"); scroll = w("scroll"); eye = w("eye"); alpha = w("alpha"); light = w("light"); fog = w("fog"); fogFar = w("fogFar"); edges = w("edges");
        right = s("right"); up = s("up"); forward = s("forward"); fogColor = s("fogColor"); topColor = s("topColor"); bright = s("bright");
        lens = s("lens"); skyLight = s("light"); drift = s("drift"); kind = s("kind");
        const char* names[4] = {"a", "b", "c", "d"};
        for (int i = 0; i < 4; ++i) pictures[i] = s(names[i]);
        const float corners[9] = {-1, -1, 0, 3, -1, 0, -1, 3, 0};
        quad = rlLoadVertexArray();
        rlEnableVertexArray(quad);
        quadBuffer = rlLoadVertexBuffer(corners, sizeof(corners), false);
        rlSetVertexAttribute(0, 3, RL_FLOAT, false, 0, 0);
        rlEnableVertexAttribute(0);
        rlDisableVertexArray();
    }
};

// ---------------------------------------------------------------- a stage's file
Texture2D readTexture(std::ifstream& file, bool smooth)
{
    uint32_t head[4]{};
    file.read(reinterpret_cast<char*>(head), sizeof(head));
    if (!file || head[0] == 0 || head[1] == 0 || head[0] > 4096 || head[1] > 4096) return {};
    std::vector<uint8_t> pixels(size_t(head[0]) * head[1] * 4);
    file.read(reinterpret_cast<char*>(pixels.data()), std::streamsize(pixels.size()));
    Texture2D t = LoadTextureFromImage(Image{pixels.data(), int(head[0]), int(head[1]), 1, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8});
    if (smooth) {
        GenTextureMipmaps(&t);
        SetTextureFilter(t, TEXTURE_FILTER_TRILINEAR);
        rlTextureParameters(t.id, RL_TEXTURE_FILTER_ANISOTROPIC, 8);
    } else SetTextureFilter(t, TEXTURE_FILTER_BILINEAR);
    rlTextureParameters(t.id, RL_TEXTURE_WRAP_S, head[2] ? RL_TEXTURE_WRAP_CLAMP : RL_TEXTURE_WRAP_REPEAT);
    rlTextureParameters(t.id, RL_TEXTURE_WRAP_T, head[3] ? RL_TEXTURE_WRAP_CLAMP : RL_TEXTURE_WRAP_REPEAT);
    return t;
}

void unload(Stage& s)
{
    for (const auto& t : s.textures) UnloadTexture(t);
    for (const auto& t : s.sky) UnloadTexture(t);
    if (s.vbo) rlUnloadVertexBuffer(s.vbo);
    if (s.vao) rlUnloadVertexArray(s.vao);
    s = {};
}

bool load(Stage& s, const fs::path& path)
{
    unload(s);
    std::ifstream file(path, std::ios::binary);
    char magic[8]{}, name[64]{};
    uint32_t head[5]{};
    float values[11]{};
    file.read(magic, 8); file.read(reinterpret_cast<char*>(head), sizeof(head)); file.read(reinterpret_cast<char*>(values), sizeof(values)); file.read(name, 64);
    if (!file || std::memcmp(magic, "DW2STAGE", 8) != 0 || head[0] != 1 || head[3] > 20'000'000u) return false;
    s.fogNear = values[0]; s.fogFar = values[1];
    s.fog = {values[2], values[3], values[4]}; s.skyTop = {values[5], values[6], values[7]}; s.skyBright = {values[8], values[9], values[10]};
    for (uint32_t i = 0; i < head[1]; ++i) s.textures.push_back(readTexture(file, true));
    s.batches.resize(head[2]);
    file.read(reinterpret_cast<char*>(s.batches.data()), std::streamsize(s.batches.size() * sizeof(Batch)));
    std::vector<uint8_t> vertices(size_t(head[3]) * 24);
    file.read(reinterpret_cast<char*>(vertices.data()), std::streamsize(vertices.size()));
    for (uint32_t i = 0; i < head[4]; ++i) s.sky.push_back(readTexture(file, false));
    if (!file) { unload(s); return false; }
    s.vao = rlLoadVertexArray();
    rlEnableVertexArray(s.vao);
    s.vbo = rlLoadVertexBuffer(vertices.data(), int(vertices.size()), false);
    rlSetVertexAttribute(0, 3, RL_FLOAT, false, 24, 0); rlEnableVertexAttribute(0);
    rlSetVertexAttribute(1, 2, RL_FLOAT, false, 24, 12); rlEnableVertexAttribute(1);
    rlSetVertexAttribute(2, 4, RL_UNSIGNED_BYTE, true, 24, 20); rlEnableVertexAttribute(2);
    rlDisableVertexArray();
    s.loaded = true;
    return true;
}

// ---------------------------------------------------------------- the camera
struct View {
    Vector3 eye{-80, 300, 80};
    float pitch = -0.55f, yaw = 0.785f; // yaw 0 looks at the far (south) side, as the game's
    Vector3 speed{};
    Vector3 forward() const { return {std::sin(yaw) * std::cos(pitch), std::sin(pitch), -std::cos(yaw) * std::cos(pitch)}; }
    Vector3 right() const { return {std::cos(yaw), 0, std::sin(yaw)}; }
    Vector3 up() const { return Vector3CrossProduct(right(), forward()); }
};
constexpr View kStart{}, kTop{{400, 1130, -400.001f}, -1.5607f, 0.0f};

struct Look { bool fog = false; float light = 1.0f, lens = 45.0f; }; // lens: degrees from top to bottom (the game: 31.8)

void drawStage(const Stage& s, const Shaders& sh, const View& v, const Look& look, double time, int width, int height)
{
    const float fovY = look.lens * DEG2RAD, aspect = float(width) / float(std::max(height, 1));
    // Close things must not be cut when standing among them, far ones must not flicker when looking from high up.
    const float nearest = std::clamp(std::fabs(v.eye.y) * 0.02f, 0.25f, 6.0f), farthest = 2600.0f;
    const Matrix projection = MatrixPerspective(fovY, aspect, nearest, farthest);
    const Matrix all = MatrixMultiply(MatrixLookAt(v.eye, Vector3Add(v.eye, v.forward()), v.up()), projection);
    rlDrawRenderBatchActive();
    rlDisableBackfaceCulling();

    // Sky
    rlDisableDepthTest(); rlDisableDepthMask(); rlDisableColorBlend();
    rlEnableShader(sh.sky.id);
    const Vector3 r = v.right(), u = v.up(), f = v.forward();
    const Vector2 lens{std::tan(fovY / 2) * aspect, std::tan(fovY / 2)};
    const auto set3 = [](int at, Vector3 value) { rlSetUniform(at, &value, RL_SHADER_UNIFORM_VEC3, 1); };
    set3(sh.right, r); set3(sh.up, u); set3(sh.forward, f); set3(sh.fogColor, s.fog); set3(sh.topColor, s.skyTop); set3(sh.bright, s.skyBright);
    rlSetUniform(sh.lens, &lens, RL_SHADER_UNIFORM_VEC2, 1);
    rlSetUniform(sh.skyLight, &look.light, RL_SHADER_UNIFORM_FLOAT, 1);
    const float drift = float(std::fmod(time * 60.0 / 16.0 / 1024.0, 1.0)); // the game's: 1/16 dot a frame, 1024 dots all around
    rlSetUniform(sh.drift, &drift, RL_SHADER_UNIFORM_FLOAT, 1);
    // Day: two cloud pictures. Yi Ling: stars, moon, two thin clouds. Wu Zhang: moon, stars.
    const bool yiLing = s.sky.size() == 4, wuZhang = s.sky.size() == 2 && s.sky[0].width == 64;
    const int kind = yiLing ? 2 : wuZhang ? 1 : 0;
    rlSetUniform(sh.kind, &kind, RL_SHADER_UNIFORM_INT, 1);
    for (int i = 0; i < 4 && !s.sky.empty(); ++i) {
        const size_t pick = std::min<size_t>(wuZhang ? size_t(i ^ 1) : size_t(i), s.sky.size() - 1);
        rlActiveTextureSlot(i); rlEnableTexture(s.sky[pick].id);
        rlSetUniform(sh.pictures[i], &i, RL_SHADER_UNIFORM_INT, 1);
    }
    rlEnableVertexArray(sh.quad);
    rlDrawVertexArray(0, 3);
    for (int i = 3; i >= 0; --i) { rlActiveTextureSlot(i); rlDisableTexture(); }

    // Stage
    rlEnableDepthTest(); rlEnableDepthMask();
    rlEnableShader(sh.world.id);
    rlSetUniformMatrix(sh.viewProjection, all);
    set3(sh.eye, v.eye);
    rlSetUniform(sh.light, &look.light, RL_SHADER_UNIFORM_FLOAT, 1);
    // The game's fog ends 50 units away; from high up that would hide the whole stage, so it moves back as one climbs.
    const float lift = std::max(0.0f, v.eye.y - 20.0f) * 2.2f, fogEnd = s.fogFar + lift * 1.3f;
    const Vector4 fog{s.fog.x, s.fog.y, s.fog.z, look.fog ? s.fogNear + lift : 0.0f};
    rlSetUniform(sh.fog, &fog, RL_SHADER_UNIFORM_VEC4, 1);
    rlSetUniform(sh.fogFar, &fogEnd, RL_SHADER_UNIFORM_FLOAT, 1);
    rlEnableVertexArray(s.vao);
    // The four sides of the view, as planes through the eye.
    const Vector3 sides[4] = {Vector3Add(Vector3Scale(f, lens.x), r), Vector3Subtract(Vector3Scale(f, lens.x), r),
                              Vector3Add(Vector3Scale(f, lens.y), u), Vector3Subtract(Vector3Scale(f, lens.y), u)};
    const auto seen = [&](const Batch& b) {
        for (const Vector3& n : sides) {
            const Vector3 p{(n.x > 0 ? b.max[0] : b.min[0]) - v.eye.x, (n.y > 0 ? b.max[1] : b.min[1]) - v.eye.y, (n.z > 0 ? b.max[2] : b.min[2]) - v.eye.z};
            if (Vector3DotProduct(n, p) < 0) return false;
        }
        return true;
    };
    int texture = -1;
    // Solid, water's lowest layer, see-through things, the water's surface, the see-through things' soft rims.
    for (const auto& [layer, edges] : {std::pair{0, 0}, {2, 0}, {1, 0}, {3, 0}, {4, 0}, {1, 1}}) {
        if (layer >= 3 || edges) { rlEnableColorBlend(); rlSetBlendMode(RL_BLEND_ALPHA); }
        if (edges) rlDisableDepthMask();
        rlSetUniform(sh.edges, &edges, RL_SHADER_UNIFORM_INT, 1);
        for (const Batch& b : s.batches) {
            if (b.layer != layer || !seen(b) || size_t(b.texture) >= s.textures.size()) continue;
            if (texture != b.texture) { rlActiveTextureSlot(0); rlEnableTexture(s.textures[size_t(texture = b.texture)].id); }
            const Vector2 scroll{float(std::fmod(time * 60.0 * b.scrollU, 1.0)), float(std::fmod(time * 60.0 * b.scrollV, 1.0))};
            rlSetUniform(sh.scroll, &scroll, RL_SHADER_UNIFORM_VEC2, 1);
            rlSetUniform(sh.alpha, &b.alpha, RL_SHADER_UNIFORM_FLOAT, 1);
            rlDrawVertexArray(int(b.first), int(b.count));
        }
    }
    rlEnableDepthMask();
    rlDisableVertexArray(); rlDisableTexture(); rlDisableShader();
    rlDisableDepthTest(); rlEnableColorBlend(); rlSetBlendMode(RL_BLEND_ALPHA); rlEnableBackfaceCulling();
}
