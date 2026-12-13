// Minimal GLFW viewer for the knit swatch. Needs only GLFW (all GL entry points are loaded with
// glfwGetProcAddress, so no separate loader is required). OpenGL 3.3 core.
//   Drag left mouse: orbit    Scroll: zoom    Up/Down: previous/next pattern file
//   Y: plied yarn / plain tube    F: fuzz on/off    R: reload    W: wireframe
//   P: save a screenshot (screenshot_N.png)    Escape: quit
// Run from the project root:  ./knit_swatch [patterns/rib2x2.txt]
//                             ./knit_swatch --screenshot out.png [pattern] [--plain] [--no-fuzz]
//                                           [--zoom 3] [--yaw 0.5] [--pitch 0.3]     (one frame, no window)
//
// Plied mode draws the swatch with Yubeen's yarn (see plied_yarn.hpp and ply_preview.cpp in the repo
// root): 3 twisted plies, fiber ridges and grain, her studio lights and colours, contact shading and fuzz.
#define _CRT_SECURE_NO_WARNINGS
#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#if __has_include(<filesystem>)
#include <filesystem>
#endif
#include "plied_yarn.hpp"
#include "swatch.hpp"

// ---- minimal GL declarations --------------------------------------------------------------
typedef unsigned int GLenum, GLuint, GLbitfield; typedef int GLint, GLsizei; typedef float GLfloat;
typedef char GLchar; typedef unsigned char GLboolean; typedef ptrdiff_t GLsizeiptr;
#ifndef APIENTRY
#define APIENTRY
#endif
#define GL_COLOR_BUFFER_BIT 0x4000
#define GL_DEPTH_BUFFER_BIT 0x100
#define GL_DEPTH_TEST 0x0B71
#define GL_BLEND 0x0BE2
#define GL_MULTISAMPLE 0x809D
#define GL_LINES 0x0001
#define GL_TRIANGLES 0x0004
#define GL_UNSIGNED_BYTE 0x1401
#define GL_UNSIGNED_INT 0x1405
#define GL_FLOAT 0x1406
#define GL_FALSE 0
#define GL_TRUE 1
#define GL_SRC_ALPHA 0x0302
#define GL_ONE_MINUS_SRC_ALPHA 0x0303
#define GL_ARRAY_BUFFER 0x8892
#define GL_ELEMENT_ARRAY_BUFFER 0x8893
#define GL_STATIC_DRAW 0x88E4
#define GL_VERTEX_SHADER 0x8B31
#define GL_FRAGMENT_SHADER 0x8B30
#define GL_COMPILE_STATUS 0x8B81
#define GL_LINK_STATUS 0x8B82
#define GL_FRONT_AND_BACK 0x0408
#define GL_LINE 0x1B01
#define GL_FILL 0x1B02
#define GL_TEXTURE_2D 0x0DE1
#define GL_TEXTURE0 0x84C0
#define GL_TEXTURE_MIN_FILTER 0x2801
#define GL_TEXTURE_MAG_FILTER 0x2800
#define GL_TEXTURE_WRAP_S 0x2802
#define GL_TEXTURE_WRAP_T 0x2803
#define GL_LINEAR 0x2601
#define GL_LINEAR_MIPMAP_LINEAR 0x2703
#define GL_REPEAT 0x2901
#define GL_R8 0x8229
#define GL_RED 0x1903
#define GL_RGB 0x1907
#define GL_UNPACK_ALIGNMENT 0x0CF5
#define GL_PACK_ALIGNMENT 0x0D05

#define GL_FUNCS(X) \
    X(void, glClear, (GLbitfield)) X(void, glClearColor, (GLfloat, GLfloat, GLfloat, GLfloat)) \
    X(void, glEnable, (GLenum)) X(void, glDisable, (GLenum)) X(void, glViewport, (GLint, GLint, GLsizei, GLsizei)) \
    X(void, glPolygonMode, (GLenum, GLenum)) X(void, glBlendFunc, (GLenum, GLenum)) X(void, glDepthMask, (GLboolean)) \
    X(void, glDrawElements, (GLenum, GLsizei, GLenum, const void*)) X(void, glDrawArrays, (GLenum, GLint, GLsizei)) \
    X(void, glGenVertexArrays, (GLsizei, GLuint*)) X(void, glBindVertexArray, (GLuint)) \
    X(void, glGenBuffers, (GLsizei, GLuint*)) X(void, glBindBuffer, (GLenum, GLuint)) \
    X(void, glBufferData, (GLenum, GLsizeiptr, const void*, GLenum)) \
    X(void, glVertexAttribPointer, (GLuint, GLint, GLenum, GLboolean, GLsizei, const void*)) \
    X(void, glEnableVertexAttribArray, (GLuint)) \
    X(GLuint, glCreateShader, (GLenum)) X(void, glShaderSource, (GLuint, GLsizei, const GLchar* const*, const GLint*)) \
    X(void, glCompileShader, (GLuint)) X(void, glGetShaderiv, (GLuint, GLenum, GLint*)) \
    X(void, glGetShaderInfoLog, (GLuint, GLsizei, GLsizei*, GLchar*)) X(void, glDeleteShader, (GLuint)) \
    X(GLuint, glCreateProgram, (void)) X(void, glAttachShader, (GLuint, GLuint)) \
    X(void, glLinkProgram, (GLuint)) X(void, glGetProgramiv, (GLuint, GLenum, GLint*)) \
    X(void, glGetProgramInfoLog, (GLuint, GLsizei, GLsizei*, GLchar*)) X(void, glUseProgram, (GLuint)) \
    X(GLint, glGetUniformLocation, (GLuint, const GLchar*)) \
    X(void, glUniformMatrix4fv, (GLint, GLsizei, GLboolean, const GLfloat*)) \
    X(void, glUniform3f, (GLint, GLfloat, GLfloat, GLfloat)) X(void, glUniform3fv, (GLint, GLsizei, const GLfloat*)) \
    X(void, glUniform1f, (GLint, GLfloat)) X(void, glUniform1i, (GLint, GLint)) \
    X(void, glGenTextures, (GLsizei, GLuint*)) X(void, glBindTexture, (GLenum, GLuint)) X(void, glActiveTexture, (GLenum)) \
    X(void, glTexParameteri, (GLenum, GLenum, GLint)) X(void, glGenerateMipmap, (GLenum)) \
    X(void, glTexImage2D, (GLenum, GLint, GLint, GLsizei, GLsizei, GLint, GLenum, GLenum, const void*)) \
    X(void, glPixelStorei, (GLenum, GLint)) \
    X(void, glReadPixels, (GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, void*))

#define DECL(ret, name, args) typedef ret(APIENTRY* name##_t) args; static name##_t name;
GL_FUNCS(DECL)
#undef DECL

static bool loadGL() {
    bool ok = true;
#define LOAD(ret, name, args) name = (name##_t)glfwGetProcAddress(#name); if (!name) { fprintf(stderr, "missing GL function %s\n", #name); ok = false; }
    GL_FUNCS(LOAD)
#undef LOAD
    return ok;
}

// ---- tiny matrix math (column-major, like GLSL) ---------------------------------------------
struct Mat4 { float m[16]; };
static Mat4 mul(const Mat4& a, const Mat4& b) {
    Mat4 r{};
    for (int c = 0; c < 4; ++c) for (int rI = 0; rI < 4; ++rI) {
        float s = 0; for (int k = 0; k < 4; ++k) s += a.m[k * 4 + rI] * b.m[c * 4 + k];
        r.m[c * 4 + rI] = s;
    }
    return r;
}
static Mat4 perspective(float fovy, float aspect, float n, float f) {
    float t = 1.0f / std::tan(fovy * 0.5f);
    Mat4 r{}; r.m[0] = t / aspect; r.m[5] = t; r.m[10] = (f + n) / (n - f); r.m[11] = -1; r.m[14] = 2 * f * n / (n - f);
    return r;
}
static Mat4 lookAt(Vec3 eye, Vec3 at, Vec3 up) {
    Vec3 f = normalize(at - eye), s = normalize(cross(f, up)), u = cross(s, f);
    Mat4 r{};
    r.m[0] = s.x; r.m[4] = s.y; r.m[8] = s.z;   r.m[12] = -dot(s, eye);
    r.m[1] = u.x; r.m[5] = u.y; r.m[9] = u.z;   r.m[13] = -dot(u, eye);
    r.m[2] = -f.x; r.m[6] = -f.y; r.m[10] = -f.z; r.m[14] = dot(f, eye);
    r.m[15] = 1;
    return r;
}

// ---- shaders ---------------------------------------------------------------------------------
// Plain tube: headlight shading, just enough to read the stitch shape.
static const char* TUBE_VS = R"(#version 330 core
layout(location=0) in vec3 aPos; layout(location=1) in vec3 aNormal;
uniform mat4 uMVP; out vec3 vN;
void main(){ vN = aNormal; gl_Position = uMVP * vec4(aPos, 1.0); })";
static const char* TUBE_FS = R"(#version 330 core
in vec3 vN; uniform vec3 uColor; out vec4 frag;
void main(){ float l = 0.35 + 0.65 * abs(normalize(vN).z * 0.6 + normalize(vN).y * 0.5 + 0.3);
             frag = vec4(uColor * clamp(l, 0.0, 1.0), 1.0); })";

// Plied yarn: Yubeen's look. Her fixed-function setup is reproduced here: 7 directional studio
// lights given in eye space, a strong ambient term, a soft specular on the key light, peach ply
// colours modulated by her fiber grain texture. The fibers inside each ply are helical ridges.
static const char* PLY_VS = R"(#version 330 core
layout(location=0) in vec3 aPos; layout(location=1) in vec3 aNormal; layout(location=2) in vec3 aTangent;
layout(location=3) in vec2 aUV; layout(location=4) in float aPly; layout(location=5) in float aAO;
uniform mat4 uMVP; uniform mat4 uView;
out vec3 vN; out vec3 vT; out vec2 vUV; flat out int vPly; out float vAO;
void main(){
    vN = mat3(uView) * aNormal; vT = mat3(uView) * aTangent;
    vUV = aUV; vPly = int(aPly + 0.5); vAO = aAO;
    gl_Position = uMVP * vec4(aPos, 1.0);
})";
static const char* PLY_FS = R"(#version 330 core
in vec3 vN; in vec3 vT; in vec2 vUV; flat in int vPly; in float vAO;
uniform sampler2D uGrain;
uniform float uFiberPitch, uFibers;
uniform vec3 uLightDir[7]; uniform vec3 uLightCol[7];
uniform vec3 uAmbient; uniform vec3 uSpecular;
out vec4 frag;
const vec3 plyColor[3] = vec3[3](vec3(0.74,0.52,0.45), vec3(0.77,0.55,0.48), vec3(0.76,0.54,0.47));
void main(){
    vec3 n = normalize(vN), t = normalize(vT);
    vec3 around = normalize(cross(t, n));
    // her fiber f sits at angle 2*pi*(f/fibers + s/fiberPitch) from the ply's outward side
    float phase = uFibers * (vUV.y - vUV.x / uFiberPitch);
    float f = fract(phase);
    float fiber = floor(phase);
    n = normalize(n + around * (2.0 * f - 1.0) * 0.75);      // round fiber cross-section
    float groove = mix(0.80, 1.0, sin(3.14159265 * f));       // dark gap between fibers
    float grain = texture(uGrain, vec2(vUV.x / (2.0 * uFiberPitch) + fiber * 0.173, f * 0.25 + fiber * 0.119)).r;
    vec3 base = plyColor[vPly % 3] * grain;
    vec3 light = uAmbient;
    for (int i = 0; i < 7; ++i) light += uLightCol[i] * max(dot(n, uLightDir[i]), 0.0);
    vec3 h = normalize(uLightDir[0] + vec3(0.0, 0.0, 1.0));
    float spec = dot(n, uLightDir[0]) > 0.0 ? pow(max(dot(n, h), 0.0), 12.0) : 0.0;
    frag = vec4((base * light * groove + uSpecular * spec) * vAO, 1.0);
})";

static const char* HAIR_VS = R"(#version 330 core
layout(location=0) in vec3 aPos; layout(location=1) in vec4 aColor;
uniform mat4 uMVP; out vec4 vC;
void main(){ vC = aColor; gl_Position = uMVP * vec4(aPos, 1.0); })";
static const char* HAIR_FS = R"(#version 330 core
in vec4 vC; out vec4 frag; void main(){ frag = vC; })";

// her studioLights (direction in eye space, diffuse colour) and material settings
static const float LIGHT_DIR[7][3] = {
    {-0.44f, 0.73f, 0.82f}, {-1.22f, 0.22f, 0.38f}, {0.83f, 0.78f, 0.40f}, {-0.48f, 1.20f, 0.12f},
    {-0.40f, -0.24f, 1.18f}, {1.15f, -0.18f, 0.44f}, {-0.10f, -1.12f, 0.23f}};
static const float LIGHT_COL[7][3] = {
    {0.058f, 0.056f, 0.053f}, {0.066f, 0.063f, 0.059f}, {0.065f, 0.064f, 0.063f}, {0.065f, 0.062f, 0.058f},
    {0.058f, 0.056f, 0.054f}, {0.097f, 0.105f, 0.115f}, {0.091f, 0.085f, 0.080f}};

// ---- viewer state ----------------------------------------------------------------------------
static std::vector<std::string> g_files;
static int g_cur = 0;
static bool g_dirty = true, g_wire = false, g_plied = true, g_fuzz = true, g_shot = false;
static double g_lastX, g_lastY; static bool g_drag = false;
static float g_yaw = 0.0f, g_pitch = 0.0f, g_dist = 12.0f;
static Vec3 g_center;

static GLuint compile(GLenum type, const char* src) {
    GLuint s = glCreateShader(type); glShaderSource(s, 1, &src, nullptr); glCompileShader(s);
    GLint ok = 0; glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) { char log[1024]; glGetShaderInfoLog(s, 1024, nullptr, log); fprintf(stderr, "shader error: %s\n", log); }
    return s;
}
static GLuint program(const char* vsSrc, const char* fsSrc) {
    GLuint vs = compile(GL_VERTEX_SHADER, vsSrc), fs = compile(GL_FRAGMENT_SHADER, fsSrc);
    GLuint p = glCreateProgram(); glAttachShader(p, vs); glAttachShader(p, fs); glLinkProgram(p);
    GLint ok = 0; glGetProgramiv(p, GL_LINK_STATUS, &ok);
    if (!ok) { char log[1024]; glGetProgramInfoLog(p, 1024, nullptr, log); fprintf(stderr, "link error: %s\n", log); return 0; }
    glDeleteShader(vs); glDeleteShader(fs);
    return p;
}

// Uncompressed PNG (stored deflate blocks), rows given bottom-up as glReadPixels returns them.
static bool writePNG(const char* path, int w, int h, const std::vector<unsigned char>& rgb) {
    unsigned crcTable[256];
    for (unsigned n = 0; n < 256; ++n) { unsigned c = n; for (int k = 0; k < 8; ++k) c = (c & 1) ? 0xEDB88320u ^ (c >> 1) : c >> 1; crcTable[n] = c; }
    auto be32 = [](std::vector<unsigned char>& v, unsigned x) { for (int s = 24; s >= 0; s -= 8) v.push_back((unsigned char)(x >> s)); };
    std::vector<unsigned char> raw;
    raw.reserve((size_t)(w * 3 + 1) * h);
    for (int y = h - 1; y >= 0; --y) { raw.push_back(0); raw.insert(raw.end(), rgb.begin() + (size_t)y * w * 3, rgb.begin() + (size_t)(y + 1) * w * 3); }
    std::vector<unsigned char> z = {0x78, 0x01};
    unsigned a = 1, b = 0;
    for (unsigned char c : raw) { a = (a + c) % 65521; b = (b + a) % 65521; }
    for (size_t off = 0; off < raw.size() || off == 0; off += 65535) {
        size_t n = std::min<size_t>(65535, raw.size() - off);
        z.push_back(off + n >= raw.size() ? 1 : 0);
        z.push_back((unsigned char)n); z.push_back((unsigned char)(n >> 8));
        z.push_back((unsigned char)~n); z.push_back((unsigned char)(~n >> 8));
        z.insert(z.end(), raw.begin() + off, raw.begin() + off + n);
        if (raw.empty()) break;
    }
    be32(z, (b << 16) | a);
    FILE* f = fopen(path, "wb");
    if (!f) return false;
    auto chunk = [&](const char* type, const std::vector<unsigned char>& data) {
        std::vector<unsigned char> c; be32(c, (unsigned)data.size());
        c.insert(c.end(), type, type + 4); c.insert(c.end(), data.begin(), data.end());
        unsigned crc = 0xFFFFFFFFu;
        for (size_t i = 4; i < c.size(); ++i) crc = crcTable[(crc ^ c[i]) & 255] ^ (crc >> 8);
        be32(c, crc ^ 0xFFFFFFFFu);
        fwrite(c.data(), 1, c.size(), f);
    };
    static const unsigned char sig[8] = {137, 80, 78, 71, 13, 10, 26, 10};
    fwrite(sig, 1, 8, f);
    std::vector<unsigned char> ihdr; be32(ihdr, (unsigned)w); be32(ihdr, (unsigned)h);
    ihdr.insert(ihdr.end(), {8, 2, 0, 0, 0});
    chunk("IHDR", ihdr); chunk("IDAT", z); chunk("IEND", {});
    return fclose(f) == 0;
}
static bool saveScreenshot(const char* path, int w, int h) {
    std::vector<unsigned char> px((size_t)w * h * 3);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, w, h, GL_RGB, GL_UNSIGNED_BYTE, px.data());
    bool ok = writePNG(path, w, h, px);
    fprintf(stderr, ok ? "saved %s\n" : "could not write %s\n", path);
    return ok;
}

static void scanPatterns() {
    g_files.clear();
#if __has_include(<filesystem>)
    namespace fs = std::filesystem;
    std::error_code ec;
    for (auto& e : fs::directory_iterator("patterns", ec))
        if (e.is_regular_file() && e.path().extension() == ".txt") g_files.push_back(e.path().generic_string());
    std::sort(g_files.begin(), g_files.end());
#endif
}

static void onKey(GLFWwindow* w, int key, int, int action, int) {
    if (action != GLFW_PRESS) return;
    if (key == GLFW_KEY_ESCAPE) glfwSetWindowShouldClose(w, 1);
    else if (key == GLFW_KEY_R) g_dirty = true;
    else if (key == GLFW_KEY_W) g_wire = !g_wire;
    else if (key == GLFW_KEY_Y) { g_plied = !g_plied; g_dirty = true; }
    else if (key == GLFW_KEY_F) g_fuzz = !g_fuzz;
    else if (key == GLFW_KEY_P) g_shot = true;
    else if ((key == GLFW_KEY_UP || key == GLFW_KEY_DOWN) && !g_files.empty()) {
        int n = (int)g_files.size();
        g_cur = (g_cur + (key == GLFW_KEY_DOWN ? 1 : n - 1)) % n;
        g_dirty = true;
    }
}
static void onMouse(GLFWwindow* w, int button, int action, int) {
    if (button != GLFW_MOUSE_BUTTON_LEFT) return;
    g_drag = (action == GLFW_PRESS);
    if (g_drag) glfwGetCursorPos(w, &g_lastX, &g_lastY);
}
static void onCursor(GLFWwindow*, double x, double y) {
    if (!g_drag) return;
    g_yaw += (float)(x - g_lastX) * 0.01f;
    g_pitch = std::max(-1.5f, std::min(1.5f, g_pitch + (float)(y - g_lastY) * 0.01f));
    g_lastX = x; g_lastY = y;
}
static void onScroll(GLFWwindow*, double, double dy) { g_dist = std::max(0.3f, g_dist * (float)std::pow(0.9, dy)); }

int main(int argc, char** argv) {
    const char* shotPath = nullptr;   // --screenshot: render one frame offscreen and exit
    float shotZoom = 1, shotYaw = 0, shotPitch = 0;   // --zoom / --yaw / --pitch (radians) for that frame
    std::string patternArg;
    for (int i = 1; i < argc; ++i) {
        if (!strcmp(argv[i], "--screenshot") && i + 1 < argc) shotPath = argv[++i];
        else if (!strcmp(argv[i], "--zoom") && i + 1 < argc) shotZoom = std::max(0.1f, (float)atof(argv[++i]));
        else if (!strcmp(argv[i], "--yaw") && i + 1 < argc) shotYaw = (float)atof(argv[++i]);
        else if (!strcmp(argv[i], "--pitch") && i + 1 < argc) shotPitch = (float)atof(argv[++i]);
        else if (!strcmp(argv[i], "--plain")) g_plied = false;
        else if (!strcmp(argv[i], "--no-fuzz")) g_fuzz = false;
        else patternArg = argv[i];
    }
    scanPatterns();
    if (!patternArg.empty()) {
        auto it = std::find(g_files.begin(), g_files.end(), patternArg);
        if (it == g_files.end()) { g_files.push_back(patternArg); g_cur = (int)g_files.size() - 1; }
        else g_cur = (int)(it - g_files.begin());
    }
    if (g_files.empty()) { fprintf(stderr, "no pattern files found in ./patterns (run from the project root)\n"); return 1; }

    if (!glfwInit()) { fprintf(stderr, "glfwInit failed\n"); return 1; }
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_SAMPLES, 4);
    if (shotPath) glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
#ifdef __APPLE__
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GLFW_TRUE);
#endif
    GLFWwindow* win = glfwCreateWindow(1000, 800, "Knit swatch", nullptr, nullptr);
    if (!win) { fprintf(stderr, "could not create an OpenGL 3.3 context\n"); glfwTerminate(); return 1; }
    glfwMakeContextCurrent(win);
    glfwSwapInterval(1);
    if (!loadGL()) return 1;
    glfwSetKeyCallback(win, onKey); glfwSetMouseButtonCallback(win, onMouse);
    glfwSetCursorPosCallback(win, onCursor); glfwSetScrollCallback(win, onScroll);

    GLuint tubeProg = program(TUBE_VS, TUBE_FS), plyProg = program(PLY_VS, PLY_FS), hairProg = program(HAIR_VS, HAIR_FS);
    if (!tubeProg || !plyProg || !hairProg) return 1;
    GLint uTubeMVP = glGetUniformLocation(tubeProg, "uMVP"), uTubeColor = glGetUniformLocation(tubeProg, "uColor");
    GLint uPlyMVP = glGetUniformLocation(plyProg, "uMVP"), uPlyView = glGetUniformLocation(plyProg, "uView");
    GLint uFiberPitch = glGetUniformLocation(plyProg, "uFiberPitch"), uFibers = glGetUniformLocation(plyProg, "uFibers");
    GLint uHairMVP = glGetUniformLocation(hairProg, "uMVP");
    glUseProgram(plyProg);
    {
        float dirs[21];
        for (int i = 0; i < 7; ++i) {
            Vec3 d = normalize({LIGHT_DIR[i][0], LIGHT_DIR[i][1], LIGHT_DIR[i][2]});
            dirs[i * 3] = d.x; dirs[i * 3 + 1] = d.y; dirs[i * 3 + 2] = d.z;
        }
        glUniform3fv(glGetUniformLocation(plyProg, "uLightDir"), 7, dirs);
        glUniform3fv(glGetUniformLocation(plyProg, "uLightCol"), 7, &LIGHT_COL[0][0]);
        glUniform3f(glGetUniformLocation(plyProg, "uAmbient"), 0.68f, 0.65f, 0.62f);
        glUniform3f(glGetUniformLocation(plyProg, "uSpecular"), 0.38f * 0.25f, 0.37f * 0.23f, 0.36f * 0.21f);
        glUniform1i(glGetUniformLocation(plyProg, "uGrain"), 0);
    }

    GLuint grainTex = 0;
    {
        const int size = 256;
        std::vector<unsigned char> px = fiberGrainTexture(size);
        glGenTextures(1, &grainTex);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, grainTex);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, size, size, 0, GL_RED, GL_UNSIGNED_BYTE, px.data());
        glGenerateMipmap(GL_TEXTURE_2D);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    }

    GLuint vao[3], vbo[3], ebo[2];   // 0: plain tube, 1: plied yarn, 2: fuzz
    glGenVertexArrays(3, vao); glGenBuffers(3, vbo); glGenBuffers(2, ebo);
    GLsizei indexCount = 0, hairCount = 0;
    float fiberPitch = 1, fibers = 7;
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_MULTISAMPLE);
    int shotCount = 0;

    while (!glfwWindowShouldClose(win)) {
        if (g_dirty) {
            g_dirty = false;
            Pattern pat = parsePatternFile(g_files[g_cur]);
            std::string title = "Knit swatch - " + g_files[g_cur];
            indexCount = hairCount = 0;
            if (!pat.error.empty()) {
                fprintf(stderr, "%s: %s\n", g_files[g_cur].c_str(), pat.error.c_str());
                title += "  (ERROR: " + pat.error + ")";
            } else {
                Swatch sw = buildSwatch(pat, SwatchParams());
                if (!g_plied) {
                    // position + normal only (6 floats per vertex)
                    std::vector<float> vb; vb.reserve(sw.mesh.verts.size() * 6);
                    for (const auto& v : sw.mesh.verts)
                        vb.insert(vb.end(), {v.pos.x, v.pos.y, v.pos.z, v.normal.x, v.normal.y, v.normal.z});
                    glBindVertexArray(vao[0]);
                    glBindBuffer(GL_ARRAY_BUFFER, vbo[0]);
                    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(vb.size() * sizeof(float)), vb.data(), GL_STATIC_DRAW);
                    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ebo[0]);
                    glBufferData(GL_ELEMENT_ARRAY_BUFFER, (GLsizeiptr)(sw.mesh.indices.size() * sizeof(unsigned)),
                                 sw.mesh.indices.data(), GL_STATIC_DRAW);
                    glEnableVertexAttribArray(0); glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 24, (const void*)0);
                    glEnableVertexAttribArray(1); glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 24, (const void*)12);
                    indexCount = (GLsizei)sw.mesh.indices.size();
                } else {
                    PliedYarn py = buildPliedYarn(sw);
                    fiberPitch = py.fiberPitch; fibers = (float)py.fibersPerPly;
                    static_assert(sizeof(PliedVertex) == 13 * sizeof(float), "PliedVertex layout");
                    glBindVertexArray(vao[1]);
                    glBindBuffer(GL_ARRAY_BUFFER, vbo[1]);
                    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(py.verts.size() * sizeof(PliedVertex)), py.verts.data(), GL_STATIC_DRAW);
                    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ebo[1]);
                    glBufferData(GL_ELEMENT_ARRAY_BUFFER, (GLsizeiptr)(py.indices.size() * sizeof(unsigned)),
                                 py.indices.data(), GL_STATIC_DRAW);
                    const GLsizei st = sizeof(PliedVertex);
                    glEnableVertexAttribArray(0); glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, st, (const void*)0);
                    glEnableVertexAttribArray(1); glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, st, (const void*)12);
                    glEnableVertexAttribArray(2); glVertexAttribPointer(2, 3, GL_FLOAT, GL_FALSE, st, (const void*)24);
                    glEnableVertexAttribArray(3); glVertexAttribPointer(3, 2, GL_FLOAT, GL_FALSE, st, (const void*)36);
                    glEnableVertexAttribArray(4); glVertexAttribPointer(4, 1, GL_FLOAT, GL_FALSE, st, (const void*)44);
                    glEnableVertexAttribArray(5); glVertexAttribPointer(5, 1, GL_FLOAT, GL_FALSE, st, (const void*)48);
                    indexCount = (GLsizei)py.indices.size();

                    static_assert(sizeof(HairVertex) == 7 * sizeof(float), "HairVertex layout");
                    glBindVertexArray(vao[2]);
                    glBindBuffer(GL_ARRAY_BUFFER, vbo[2]);
                    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(py.hairs.size() * sizeof(HairVertex)), py.hairs.data(), GL_STATIC_DRAW);
                    glEnableVertexAttribArray(0); glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 28, (const void*)0);
                    glEnableVertexAttribArray(1); glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, 28, (const void*)12);
                    hairCount = (GLsizei)py.hairs.size();
                }
                g_center = {sw.width * 0.5f, sw.height * 0.5f, 0};
                g_dist = (std::max(sw.width, sw.height) * 1.6f + 2.0f) / shotZoom;
                g_yaw = shotYaw; g_pitch = shotPitch;
                title += "  (" + std::to_string(pat.width) + " x " + std::to_string(pat.rows) + " stitches)";
                title += g_plied ? "  plied yarn [Y: plain tube, F: fuzz]" : "  plain tube [Y: plied yarn]";
            }
            glfwSetWindowTitle(win, title.c_str());
        }

        int w, h; glfwGetFramebufferSize(win, &w, &h);
        glViewport(0, 0, w, h);
        if (g_plied) glClearColor(0.84f, 0.82f, 0.78f, 1);   // her swatch pane background
        else glClearColor(0.12f, 0.12f, 0.14f, 1);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        if (indexCount > 0 && h > 0) {
            Vec3 dir = {std::sin(g_yaw) * std::cos(g_pitch), std::sin(g_pitch), std::cos(g_yaw) * std::cos(g_pitch)};
            Vec3 eye = g_center + dir * g_dist;
            Mat4 view = lookAt(eye, g_center, {0, 1, 0});
            Mat4 mvp = mul(perspective(0.8f, (float)w / h, 0.05f, 200.0f), view);
            glPolygonMode(GL_FRONT_AND_BACK, g_wire ? GL_LINE : GL_FILL);
            if (!g_plied) {
                glUseProgram(tubeProg);
                glUniformMatrix4fv(uTubeMVP, 1, GL_FALSE, mvp.m);
                glUniform3f(uTubeColor, 0.72f, 0.37f, 0.33f);
                glBindVertexArray(vao[0]);
                glDrawElements(GL_TRIANGLES, indexCount, GL_UNSIGNED_INT, nullptr);
            } else {
                glUseProgram(plyProg);
                glUniformMatrix4fv(uPlyMVP, 1, GL_FALSE, mvp.m);
                glUniformMatrix4fv(uPlyView, 1, GL_FALSE, view.m);
                glUniform1f(uFiberPitch, fiberPitch);
                glUniform1f(uFibers, fibers);
                glActiveTexture(GL_TEXTURE0);
                glBindTexture(GL_TEXTURE_2D, grainTex);
                glBindVertexArray(vao[1]);
                glDrawElements(GL_TRIANGLES, indexCount, GL_UNSIGNED_INT, nullptr);
                if (g_fuzz && hairCount > 0 && !g_wire) {
                    glUseProgram(hairProg);
                    glUniformMatrix4fv(uHairMVP, 1, GL_FALSE, mvp.m);
                    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
                    glDepthMask(GL_FALSE);
                    glBindVertexArray(vao[2]);
                    glDrawArrays(GL_LINES, 0, hairCount);
                    glDepthMask(GL_TRUE); glDisable(GL_BLEND);
                }
            }
        }
        if (shotPath) { bool ok = saveScreenshot(shotPath, w, h); glfwTerminate(); return ok ? 0 : 1; }
        if (g_shot) {
            g_shot = false;
            std::string name;
            auto exists = [](const std::string& n) { FILE* f = fopen(n.c_str(), "rb"); if (f) fclose(f); return f != nullptr; };
            do { name = "screenshot_" + std::to_string(++shotCount) + ".png"; } while (exists(name));
            saveScreenshot(name.c_str(), w, h);
        }
        glfwSwapBuffers(win);
        glfwPollEvents();
    }
    glfwTerminate();
    return 0;
}
