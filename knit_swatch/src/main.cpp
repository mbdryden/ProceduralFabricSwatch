// Minimal GLFW viewer for the knit swatch. Needs only GLFW (all GL entry points are loaded with
// glfwGetProcAddress, so no separate loader is required). OpenGL 3.3 core.
//   Drag left mouse: orbit    Scroll: zoom    Up/Down: previous/next pattern file
//   R: reload current file    W: wireframe    Escape: quit
// Run from the project root:  ./knit_swatch [patterns/rib2x2.txt]
#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#if __has_include(<filesystem>)
#include <filesystem>
#endif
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
#define GL_TRIANGLES 0x0004
#define GL_UNSIGNED_INT 0x1405
#define GL_FLOAT 0x1406
#define GL_FALSE 0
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

#define GL_FUNCS(X) \
    X(void, glClear, (GLbitfield)) X(void, glClearColor, (GLfloat, GLfloat, GLfloat, GLfloat)) \
    X(void, glEnable, (GLenum)) X(void, glViewport, (GLint, GLint, GLsizei, GLsizei)) \
    X(void, glPolygonMode, (GLenum, GLenum)) \
    X(void, glDrawElements, (GLenum, GLsizei, GLenum, const void*)) \
    X(void, glGenVertexArrays, (GLsizei, GLuint*)) X(void, glBindVertexArray, (GLuint)) \
    X(void, glDeleteVertexArrays, (GLsizei, const GLuint*)) \
    X(void, glGenBuffers, (GLsizei, GLuint*)) X(void, glBindBuffer, (GLenum, GLuint)) \
    X(void, glDeleteBuffers, (GLsizei, const GLuint*)) \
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
    X(void, glUniform3f, (GLint, GLfloat, GLfloat, GLfloat))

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

// ---- viewer state ----------------------------------------------------------------------------
static const char* VS = R"(#version 330 core
layout(location=0) in vec3 aPos; layout(location=1) in vec3 aNormal;
uniform mat4 uMVP; out vec3 vN;
void main(){ vN = aNormal; gl_Position = uMVP * vec4(aPos, 1.0); })";
// Plain headlight shading: just enough to read the shape. (Yarn appearance is a separate task.)
static const char* FS = R"(#version 330 core
in vec3 vN; uniform vec3 uColor; out vec4 frag;
void main(){ float l = 0.35 + 0.65 * abs(normalize(vN).z * 0.6 + normalize(vN).y * 0.5 + 0.3);
             frag = vec4(uColor * clamp(l, 0.0, 1.0), 1.0); })";

static std::vector<std::string> g_files;
static int g_cur = 0;
static bool g_dirty = true, g_wire = false;
static double g_lastX, g_lastY; static bool g_drag = false;
static float g_yaw = 0.0f, g_pitch = 0.0f, g_dist = 12.0f;
static Vec3 g_center;

static GLuint compile(GLenum type, const char* src) {
    GLuint s = glCreateShader(type); glShaderSource(s, 1, &src, nullptr); glCompileShader(s);
    GLint ok = 0; glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) { char log[1024]; glGetShaderInfoLog(s, 1024, nullptr, log); fprintf(stderr, "shader error: %s\n", log); }
    return s;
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
static void onScroll(GLFWwindow*, double, double dy) { g_dist = std::max(1.0f, g_dist * (float)std::pow(0.9, dy)); }

int main(int argc, char** argv) {
    scanPatterns();
    if (argc > 1) {
        auto it = std::find(g_files.begin(), g_files.end(), argv[1]);
        if (it == g_files.end()) { g_files.push_back(argv[1]); g_cur = (int)g_files.size() - 1; }
        else g_cur = (int)(it - g_files.begin());
    }
    if (g_files.empty()) { fprintf(stderr, "no pattern files found in ./patterns (run from the project root)\n"); return 1; }

    if (!glfwInit()) { fprintf(stderr, "glfwInit failed\n"); return 1; }
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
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

    GLuint vs = compile(GL_VERTEX_SHADER, VS), fs = compile(GL_FRAGMENT_SHADER, FS);
    GLuint prog = glCreateProgram(); glAttachShader(prog, vs); glAttachShader(prog, fs); glLinkProgram(prog);
    GLint ok = 0; glGetProgramiv(prog, GL_LINK_STATUS, &ok);
    if (!ok) { char log[1024]; glGetProgramInfoLog(prog, 1024, nullptr, log); fprintf(stderr, "link error: %s\n", log); return 1; }
    glDeleteShader(vs); glDeleteShader(fs);
    GLint uMVP = glGetUniformLocation(prog, "uMVP"), uColor = glGetUniformLocation(prog, "uColor");

    GLuint vao = 0, vbo = 0, ebo = 0; GLsizei indexCount = 0;
    glGenVertexArrays(1, &vao); glGenBuffers(1, &vbo); glGenBuffers(1, &ebo);
    glEnable(GL_DEPTH_TEST);

    while (!glfwWindowShouldClose(win)) {
        if (g_dirty) {
            g_dirty = false;
            Pattern pat = parsePatternFile(g_files[g_cur]);
            std::string title = "Knit swatch - " + g_files[g_cur];
            if (!pat.error.empty()) {
                fprintf(stderr, "%s: %s\n", g_files[g_cur].c_str(), pat.error.c_str());
                title += "  (ERROR: " + pat.error + ")";
                indexCount = 0;
            } else {
                Swatch sw = buildSwatch(pat, SwatchParams());
                // Upload position + normal only (6 floats per vertex).
                std::vector<float> vb; vb.reserve(sw.mesh.verts.size() * 6);
                for (const auto& v : sw.mesh.verts)
                    vb.insert(vb.end(), {v.pos.x, v.pos.y, v.pos.z, v.normal.x, v.normal.y, v.normal.z});
                glBindVertexArray(vao);
                glBindBuffer(GL_ARRAY_BUFFER, vbo);
                glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(vb.size() * sizeof(float)), vb.data(), GL_STATIC_DRAW);
                glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ebo);
                glBufferData(GL_ELEMENT_ARRAY_BUFFER, (GLsizeiptr)(sw.mesh.indices.size() * sizeof(unsigned)),
                             sw.mesh.indices.data(), GL_STATIC_DRAW);
                glEnableVertexAttribArray(0); glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 24, (const void*)0);
                glEnableVertexAttribArray(1); glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 24, (const void*)12);
                indexCount = (GLsizei)sw.mesh.indices.size();
                g_center = {sw.width * 0.5f, sw.height * 0.5f, 0};
                g_dist = std::max(sw.width, sw.height) * 1.6f + 2.0f;
                g_yaw = g_pitch = 0.0f;
                title += "  (" + std::to_string(pat.width) + " x " + std::to_string(pat.rows) + " stitches)";
            }
            glfwSetWindowTitle(win, title.c_str());
        }

        int w, h; glfwGetFramebufferSize(win, &w, &h);
        glViewport(0, 0, w, h);
        glClearColor(0.12f, 0.12f, 0.14f, 1); glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        if (indexCount > 0 && h > 0) {
            Vec3 dir = {std::sin(g_yaw) * std::cos(g_pitch), std::sin(g_pitch), std::cos(g_yaw) * std::cos(g_pitch)};
            Vec3 eye = g_center + dir * g_dist;
            Mat4 mvp = mul(perspective(0.8f, (float)w / h, 0.1f, 200.0f), lookAt(eye, g_center, {0, 1, 0}));
            glUseProgram(prog);
            glUniformMatrix4fv(uMVP, 1, GL_FALSE, mvp.m);
            glUniform3f(uColor, 0.85f, 0.45f, 0.40f);
            glPolygonMode(GL_FRONT_AND_BACK, g_wire ? GL_LINE : GL_FILL);
            glBindVertexArray(vao);
            glDrawElements(GL_TRIANGLES, indexCount, GL_UNSIGNED_INT, nullptr);
        }
        glfwSwapBuffers(win);
        glfwPollEvents();
    }
    glfwTerminate();
    return 0;
}
