#include <GLFW/glfw3.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <iterator>
#include <random>
#include <string_view>
#include <vector>

struct Vec3 {
    double x, y, z;
    Vec3 operator+(Vec3 v) const { return {x + v.x, y + v.y, z + v.z}; }
    Vec3 operator-(Vec3 v) const { return {x - v.x, y - v.y, z - v.z}; }
    Vec3 operator*(double s) const { return {x * s, y * s, z * s}; }
};

struct Vertex {
    Vec3 position;
    Vec3 normal;
};

constexpr double tau = 6.283185307179586;

struct PlySpec {
    double pitch = 0.86;
    double fiberOrbit = 0.16;
    double fiberRadius = 0.071;
    int fibers = 7;
    int segments = 64;
    int sides = 12;
};

using Fiber = std::vector<Vertex>;
using Ply = std::vector<Fiber>;

Ply makePlyPeriod(const PlySpec& spec) {
    Ply ply(spec.fibers);
    const double climb = spec.pitch / tau;
    const double speed = std::hypot(spec.fiberOrbit, climb);

    for (int fiber = 0; fiber < spec.fibers; ++fiber) {
        for (int ring = 0; ring <= spec.segments; ++ring) {
            const double phase = tau * (double(fiber) / spec.fibers
                + double(ring % spec.segments) / spec.segments);
            const double c = std::cos(phase);
            const double s = std::sin(phase);
            const Vec3 radial{0, c, s};
            // A second unit vector in the plane perpendicular to the helix tangent.
            const Vec3 across{-spec.fiberOrbit / speed, -climb * s / speed, climb * c / speed};
            const Vec3 center = radial * spec.fiberOrbit
                + Vec3{spec.pitch * (double(ring) / spec.segments), 0, 0};

            for (int side = 0; side < spec.sides; ++side) {
                const double angle = tau * side / spec.sides;
                const Vec3 normal = radial * std::cos(angle) + across * std::sin(angle);
                ply[fiber].push_back({center + normal * spec.fiberRadius, normal});
            }
        }
    }
    return ply;
}

struct YarnSpec {
    double repeatLength = 1.72;
    double plyOrbit = 0.27;
    int fiberTurns = 2;
    int plyTurns = -1; // Opposite handedness to the twist inside each ply.
};

constexpr int plyCount = 3;
using Yarn = std::array<Ply, plyCount>;

Yarn makeYarnPeriod(const Ply& base, const PlySpec& fiberSpec, const YarnSpec& spec) {
    Yarn yarn;
    const double twist = tau * spec.plyTurns / spec.repeatLength;
    const int verticesPerPeriod = fiberSpec.sides * fiberSpec.segments;

    for (int strand = 0; strand < plyCount; ++strand) {
        Ply& ply = yarn[strand];
        ply.resize(base.size());
        const double offset = tau * strand / plyCount;
        for (std::size_t fiber = 0; fiber < base.size(); ++fiber) {
            const int vertexCount = spec.fiberTurns * verticesPerPeriod + fiberSpec.sides;
            for (int i = 0; i < vertexCount; ++i) {
                const Vertex& vertex = base[fiber][i % verticesPerPeriod];
                const double x = vertex.position.x + (i / verticesPerPeriod) * fiberSpec.pitch;
                const double phase = offset + twist * std::fmod(x, spec.repeatLength);
                const double c = std::cos(phase);
                const double s = std::sin(phase);
                const double y = vertex.position.y + spec.plyOrbit;
                const double z = vertex.position.z;
                const Vec3 n = vertex.normal;
                // Apply the inverse transpose of the twist deformation to the normal.
                const Vec3 normal{n.x + twist * (z * n.y - y * n.z),
                                  c * n.y - s * n.z, s * n.y + c * n.z};
                ply[fiber].push_back({{x, c * y - s * z, s * y + c * z},
                    normal * (1.0 / std::hypot(normal.x, normal.y, normal.z))});
            }
        }
    }
    return yarn;
}

bool verifyPeriod(const Ply& ply, int lastRing, int sides, double pitch) {
    const auto length = [](Vec3 v) { return std::hypot(v.x, v.y, v.z); };
    for (const Fiber& fiber : ply) {
        for (int side = 0; side < sides; ++side) {
            const Vertex& first = fiber[side];
            const Vertex& last = fiber[lastRing * sides + side];
            if (length(last.position - first.position - Vec3{pitch, 0, 0}) > 1e-12
                || length(last.normal - first.normal) > 1e-12) {
                return false;
            }
        }
    }
    return true;
}

Vec3 cross(Vec3 a, Vec3 b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}

double magnitude(Vec3 v) {
    return std::hypot(v.x, v.y, v.z);
}

Vec3 unit(Vec3 v) {
    return v * (1.0 / magnitude(v));
}

class StitchPath {
public:
    explicit StitchPath(double length) {
        for (int i = 1; i <= samples; ++i) {
            distances[i] = distances[i - 1] + magnitude(point(parameter(i)) - point(parameter(i - 1)));
        }
        scale = length / distances.back();
    }

    Vec3 map(double distance, double y, double z) const {
        const double tileLength = scale * distances.back();
        const double tile = std::floor(distance / tileLength);
        const double target = (distance - tile * tileLength) / scale;
        const auto next = std::lower_bound(distances.begin(), distances.end(), target);
        const auto i = std::clamp<std::ptrdiff_t>(next - distances.begin(), 1, samples);
        const double f = (target - distances[i - 1]) / (distances[i] - distances[i - 1]);
        const double angle = parameter(i - 1 + f);
        const Vec3 tangent = unit({widthCompression * (0.70 * std::cos(angle) + 0.16 * std::cos(2 * angle) - stitchAdvance),
                                   -0.55 * std::sin(angle) - 0.20 * std::cos(2 * angle),
                                    0.23 * std::cos(angle) - 0.06 * std::sin(angle)});
        const Vec3 across = unit(cross({0, 0, 1}, tangent));
        const Vec3 depth = cross(tangent, across);
        Vec3 center = point(angle);
        center.x *= widthCompression;
        return center * scale + Vec3{-tile * stitchWidth(), 0, 0}
            + across * (thickness * y) + depth * (thickness * z);
    }

    double stitchWidth() const { return widthCompression * stitchAdvance * tau * scale; }
    double rowSpacing() const { return 0.52 * scale; }

    Vertex bend(const Vertex& vertex, double offset) const {
        const auto [x, y, z] = vertex.position + Vec3{offset, 0, 0};
        constexpr double step = 1e-5;
        const Vec3 position = map(x, y, z);
        const Vec3 dx = (map(x + step, y, z) - map(x - step, y, z)) * (0.5 / step);
        const Vec3 dy = map(x, y + 1, z) - position;
        const Vec3 dz = map(x, y, z + 1) - position;
        const Vec3 n = vertex.normal;
        const Vec3 normal = unit(cross(dy, dz) * n.x + cross(dz, dx) * n.y + cross(dx, dy) * n.z);
        return {position, normal};
    }

private:
    static constexpr int samples = 1024;
    static constexpr double stitchAdvance = 0.195;
    static constexpr double widthCompression = 0.82;
    static constexpr double thickness = 0.42;

    static double parameter(double i) {
        return tau * (i / samples - 0.5);
    }

    static Vec3 point(double t) {
        return {0.70 * std::sin(t) + 0.08 * std::sin(2 * t) - stitchAdvance * t,
                0.55 * std::cos(t) - 0.10 * std::sin(2 * t),
                0.23 * std::sin(t) + 0.06 * std::cos(t)};
    }

    std::array<double, samples + 1> distances{};
    double scale = 1;
};

constexpr int repeats = 3;
using Stitch = std::array<Yarn, repeats>;

Stitch makeStitch(const Yarn& yarn, double repeatLength, const StitchPath& path) {
    Stitch stitch;
    for (int repeat = 0; repeat < repeats; ++repeat) {
        stitch[repeat] = yarn;
        for (Ply& ply : stitch[repeat]) {
            for (Fiber& fiber : ply) {
                for (Vertex& vertex : fiber) {
                    vertex = path.bend(vertex, repeat * repeatLength);
                }
            }
        }
    }
    return stitch;
}

bool verifyStitch(const Stitch& stitch, int sides, double stitchWidth) {
    for (int repeat = 1; repeat <= repeats; ++repeat) {
        const Vec3 shift{repeat == repeats ? -stitchWidth : 0, 0, 0};
        for (int strand = 0; strand < plyCount; ++strand) {
            const Ply& prev = stitch[repeat - 1][strand];
            const Ply& next = stitch[repeat % repeats][strand];
            for (std::size_t fiber = 0; fiber < prev.size(); ++fiber) {
                for (int side = 0; side < sides; ++side) {
                    const Vertex& end = prev[fiber][prev[fiber].size() - sides + side];
                    const Vertex& start = next[fiber][side];
                    if (!(magnitude(end.position - start.position - shift) < 1e-8
                          && magnitude(end.normal - start.normal) < 1e-7)) {
                        return false;
                    }
                }
            }
        }
    }
    return true;
}

GLuint makeFiberTexture(bool cloudy = false) {
    constexpr int size = 256;
    std::vector<GLubyte> pixels(size * size);
    // Each lattice wraps on both axes. The unequal cell counts stretch the
    // grain along the length of a fiber rather than across the strand.
    const auto noise = [](double u, double v, int nx, int ny, unsigned seed) {
        const auto sample = [=](int x, int y) {
            unsigned h = unsigned(x % nx) * 0x9e3779b9u
                       ^ unsigned(y % ny) * 0x85ebca6bu ^ seed;
            h ^= h >> 16;
            h *= 0x7feb352du;
            h ^= h >> 15;
            return double(h & 65535u) / 65535.0;
        };
        const double x = u * nx;
        const double y = v * ny;
        const int ix = static_cast<int>(x);
        const int iy = static_cast<int>(y);
        const auto smooth = [](double a) { return a * a * (3 - 2 * a); };
        const double a = smooth(x - ix);
        const double b = smooth(y - iy);
        const double bottom = sample(ix, iy) * (1 - a) + sample(ix + 1, iy) * a;
        const double top = sample(ix, iy + 1) * (1 - a) + sample(ix + 1, iy + 1) * a;
        return bottom * (1 - b) + top * b;
    };

    for (int y = 0; y < size; ++y) {
        for (int x = 0; x < size; ++x) {
            const double u = (x + 0.5) / size;
            const double v = (y + 0.5) / size;
            const double grain = 0.57 * noise(u, v, 14, 68, 301u)
                               + 0.29 * noise(u, v, 36, 110, 701u)
                               + 0.14 * noise(u, v, 64, 61, 193u);
            const double cloud = cloudy ? 0.67 * noise(u, v, 3, 4, 263u)
                                       + 0.33 * noise(u, v, 7, 9, 509u) - 0.5 : 0;
            const double broadFiber = cloudy ? 0.0 : 0.08 * (noise(u, v, 9, 31, 811u) - 0.5);
            const double contrast = cloudy ? 0.20 : 0.32;
            const double brightness = std::clamp(0.90 + contrast * (grain - 0.5)
                                                + 0.31 * cloud + broadFiber, 0.0, 1.0);
            pixels[y * size + x] = static_cast<GLubyte>(255 * brightness);
        }
    }

    GLuint texture = 0;
    glGenTextures(1, &texture);
    if (texture == 0) return 0;
    glBindTexture(GL_TEXTURE_2D, texture);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    for (int level = 0, width = size; width >= 1; ++level, width /= 2) {
        glTexImage2D(GL_TEXTURE_2D, level, GL_LUMINANCE8, width, width, 0,
                     GL_LUMINANCE, GL_UNSIGNED_BYTE, pixels.data());
        if (width > 1) {
            const int nextWidth = width / 2;
            std::vector<GLubyte> next(nextWidth * nextWidth);
            for (int y = 0; y < nextWidth; ++y) {
                for (int x = 0; x < nextWidth; ++x) {
                    const int i = 2 * (y * width + x);
                    next[y * nextWidth + x] = static_cast<GLubyte>(
                        (pixels[i] + pixels[i + 1] + pixels[i + width] + pixels[i + width + 1]) / 4);
                }
            }
            pixels.swap(next);
        }
    }
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    return texture;
}

GLuint makeDustTexture() {
    constexpr int size = 64;
    std::array<GLubyte, size * size> alpha{};
    for (int y = 0; y < size; ++y) {
        for (int x = 0; x < size; ++x) {
            const double u = 2.0 * x / (size - 1) - 1.0;
            const double v = 2.0 * y / (size - 1) - 1.0;
            const double shape = std::max(0.0, 1.0 - u * u - v * v);
            const double wisps = 0.81 + 0.12 * std::sin(26 * v + 5 * u * u)
                                      + 0.07 * std::sin(32 * v - 13 * u);
            alpha[y * size + x] = static_cast<GLubyte>(255 * shape * shape * wisps);
        }
    }

    GLuint texture = 0;
    glGenTextures(1, &texture);
    if (texture == 0) return 0;
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_ALPHA8, size, size, 0,
                 GL_ALPHA, GL_UNSIGNED_BYTE, alpha.data());
    return texture;
}

// Bake a small light-space depth map per stitch. Neighboring repeats cast into
// the map so contact shading continues across the tiled swatch.
class StitchShadow {
public:
    StitchShadow(const Stitch& stitch, int rings, int sides, double width, double spacing) {
        Vec3 low{1e9, 1e9, 0};
        Vec3 high{-1e9, -1e9, 0};
        for (const Yarn& period : stitch) {
            for (const Ply& ply : period) {
                for (const Fiber& fiber : ply) {
                    for (const Vertex& vertex : fiber) {
                        const Vec3 p = project(vertex.position);
                        low.x = std::min(low.x, p.x);
                        low.y = std::min(low.y, p.y);
                        high.x = std::max(high.x, p.x);
                        high.y = std::max(high.y, p.y);
                    }
                }
            }
        }
        origin = low;
        pixelsPerUnit = (size - 1 - 2 * padding) / std::max(high.x - low.x, high.y - low.y);
        depth.fill(-1e9f);

        constexpr int ringStep = 4;
        constexpr int sideStep = 2;
        for (int y = -1; y <= 1; ++y) {
            for (int x = -1; x <= 1; ++x) {
                const Vec3 offset{x * width, y * spacing, 0};
                for (const Yarn& period : stitch) {
                    for (const Ply& ply : period) {
                        for (const Fiber& fiber : ply) {
                            for (int ring = 0; ring < rings; ring += ringStep) {
                                const int nextRing = std::min(ring + ringStep, rings);
                                for (int side = 0; side < sides; side += sideStep) {
                                    const int nextSide = std::min(side + sideStep, sides) % sides;
                                    const Vec3 a = toTexel(fiber[ring * sides + side].position + offset);
                                    const Vec3 b = toTexel(fiber[nextRing * sides + side].position + offset);
                                    const Vec3 c = toTexel(fiber[ring * sides + nextSide].position + offset);
                                    const Vec3 d = toTexel(fiber[nextRing * sides + nextSide].position + offset);
                                    rasterize(a, b, c);
                                    rasterize(c, b, d);
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    double occlusion(const Vertex& vertex) const {
        const Vec3 p = toTexel(vertex.position);
        const int x = static_cast<int>(std::lround(p.x));
        const int y = static_cast<int>(std::lround(p.y));
        const double facing = std::max(0.0, dot(vertex.normal, light));
        const double bias = 0.045 + 0.025 * (1 - facing);
        double sum = 0;
        for (int dy : {-3, 0, 3}) {
            for (int dx : {-3, 0, 3}) {
                const double gap = depth[(y + dy) * size + x + dx] - p.z - bias;
                const double visibility = std::clamp(gap / 0.11, 0.0, 1.0);
                sum += visibility * visibility * (3 - 2 * visibility);
            }
        }
        return sum / 9;
    }

private:
    static constexpr int size = 176;
    static constexpr int padding = 5;
    const Vec3 light = unit({-0.38, 0.53, 1});
    const Vec3 across = unit(cross({0, 1, 0}, light));
    const Vec3 up = cross(light, across);
    Vec3 origin{};
    double pixelsPerUnit = 1;
    std::array<float, size * size> depth{};

    static double dot(Vec3 a, Vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }

    Vec3 project(Vec3 p) const { return {dot(p, across), dot(p, up), dot(p, light)}; }

    Vec3 toTexel(Vec3 position) const {
        const Vec3 p = project(position);
        return {(p.x - origin.x) * pixelsPerUnit + padding,
                (p.y - origin.y) * pixelsPerUnit + padding, p.z};
    }

    static double edge(Vec3 a, Vec3 b, double x, double y) {
        return (b.x - a.x) * (y - a.y) - (b.y - a.y) * (x - a.x);
    }

    void rasterize(Vec3 a, Vec3 b, Vec3 c) {
        const double area = edge(a, b, c.x, c.y);
        if (std::abs(area) < 1e-8) return;
        const int loX = std::max(0, static_cast<int>(std::ceil(std::min({a.x, b.x, c.x}))));
        const int hiX = std::min(size - 1, static_cast<int>(std::floor(std::max({a.x, b.x, c.x}))));
        const int loY = std::max(0, static_cast<int>(std::ceil(std::min({a.y, b.y, c.y}))));
        const int hiY = std::min(size - 1, static_cast<int>(std::floor(std::max({a.y, b.y, c.y}))));
        for (int y = loY; y <= hiY; ++y) {
            for (int x = loX; x <= hiX; ++x) {
                const double wa = edge(b, c, x, y) / area;
                const double wb = edge(c, a, x, y) / area;
                const double wc = 1 - wa - wb;
                if (std::min({wa, wb, wc}) >= -1e-8) {
                    float& value = depth[y * size + x];
                    value = std::max(value, static_cast<float>(wa * a.z + wb * b.z + wc * c.z));
                }
            }
        }
    }
};

void drawPeriod(const Ply& ply, int rings, int sides, int strand, const StitchShadow* shadow = nullptr, int ringStep = 1,
                int sideStep = 1, double shadowStrength = 0) {
    const Vertex* last = nullptr;
    glBegin(GL_TRIANGLE_STRIP);
    for (std::size_t i = 0; i < ply.size(); ++i) {
        const Fiber& fiber = ply[i];
        const float tint = float(i) / float(ply.size());
        constexpr float colors[plyCount][3] = {
            {0.96f, 0.72f, 0.63f}, {0.99f, 0.76f, 0.68f}, {0.96f, 0.74f, 0.66f}
        };
        constexpr float peaches[plyCount][3] = {
            {0.94f, 0.70f, 0.61f}, {0.97f, 0.74f, 0.65f}, {0.97f, 0.73f, 0.64f}
        };
        const auto& color = shadow ? peaches[strand] : colors[strand];
        const float highlight = 0.018f * tint;

        for (int ring = 0; ring < rings; ring += ringStep) {
            const int nextRing = std::min(ring + ringStep, rings);
            // Duplicate endpoints bridge strips without emitting visible triangles.
            if (last) {
                const Vec3 a = last->position;
                const Vec3 b = fiber[ring * sides].position;
                glVertex3d(a.x, a.y, a.z);
                glVertex3d(b.x, b.y, b.z);
            }
            for (int side = 0; side <= sides; side = std::min(side + sideStep, sides)) {
                for (int row : {ring, nextRing}) {
                    const Vertex& vertex = fiber[row * sides + side % sides];
                    // Stretch the shade variation along each fiber. Integer harmonics
                    // keep the variation continuous across rings and repeated periods.
                    const double axial = tau * row / rings;
                    const double angle = tau * (side % sides) / sides;
                    const double phase = double(i) * 1.73 + strand * 0.87;
                    const double grain = 0.025 * std::sin(3 * angle + 2 * axial + phase)
                                       + 0.015 * std::sin(5 * angle - axial + 2 * phase)
                                       + 0.013 * std::cos(7 * axial + phase);
                    const double occluded = shadow ? shadow->occlusion(vertex) : 0;
                    const double relief = shadow ? 0.6 * grain : grain;
                    const float shade = static_cast<float>((1 + relief) * (1 - shadowStrength * occluded));
                    glColor3f((color[0] + highlight) * shade, (color[1] + highlight) * shade,
                              (color[2] + highlight) * shade);
                    glTexCoord2d(double(row) / rings + i * 0.173,
                                 double(side) / sides + i * 0.119 + strand * 0.207);
                    Vec3 surfaceNormal = vertex.normal;
                    if (shadow) {
                        const int prevSide = (side + sides - 1) % sides;
                        const int nextSide = (side + 1) % sides;
                        const Vec3 across = fiber[row * sides + nextSide].position
                                          - fiber[row * sides + prevSide].position;
                        if (magnitude(across) > 1e-8) {
                            const double bump = 0.10 * std::sin(5 * angle + 9 * axial + phase)
                                              + 0.06 * std::cos(3 * angle - 13 * axial + 2 * phase);
                            surfaceNormal = unit(surfaceNormal + unit(across) * bump);
                        }
                    }
                    glNormal3d(surfaceNormal.x, surfaceNormal.y, surfaceNormal.z);
                    glVertex3d(vertex.position.x, vertex.position.y, vertex.position.z);
                }
                if (side == sides) break;
            }
            last = &fiber[nextRing * sides];
        }
    }
    glEnd();
}

void drawFlyaways(const Ply& ply, const PlySpec& spec, int repeats) {
    // Sample existing tube vertices so each hair starts on a visible fiber surface.
    std::mt19937 random(334);
    std::uniform_real_distribution<double> vary(0.0, 1.0);
    constexpr int count = 1520;
    constexpr int rings = 6;
    constexpr int sides = 5;
    const double length = repeats * spec.pitch;
    Vec3 last{};
    bool hasLast = false;

    glBegin(GL_TRIANGLE_STRIP);
    for (int hair = 0; hair < count; ++hair) {
        const int fiber = static_cast<int>(random() % ply.size());
        const int globalRing = 6 + static_cast<int>(random() % (repeats * spec.segments - 12));
        const int ring = globalRing % spec.segments;
        const int sideOffset = static_cast<int>(random() % spec.sides);
        const Vertex* root = nullptr;
        for (int n = 0; n < spec.sides; ++n) {
            const Vertex& candidate = ply[fiber][ring * spec.sides + (sideOffset + n) % spec.sides];
            const double outward = candidate.normal.y * candidate.position.y
                                 + candidate.normal.z * candidate.position.z;
            if (outward > 0.12) {
                root = &candidate;
                break;
            }
        }
        if (!root) continue;

        const Vec3 start = root->position + Vec3{(globalRing / spec.segments) * spec.pitch - length / 2, 0, 0}
                         - root->normal * 0.004;
        const Vec3 along = unit(Vec3{1, 0, 0} - root->normal * root->normal.x);
        const Vec3 around = cross(root->normal, along);
        const double loft = vary(random);
        const double rise = loft < 0.86
            ? 0.018 + 0.040 * std::pow(loft / 0.86, 1.8)
            : 0.058 + 0.060 * std::pow((loft - 0.86) / 0.14, 1.6);
        const double sweep = (vary(random) - 0.5) * (0.09 + 1.7 * rise);
        const double lateral = (vary(random) - 0.5) * (0.024 + 0.83 * rise);
        const double rootRadius = 0.00115 + 0.00165 * vary(random);
        const float tint = static_cast<float>(0.05 * vary(random));
        glColor3f(0.94f + tint, 0.76f + tint, 0.68f + tint);

        const auto emitRingVertex = [&](int row, double angle) {
            const double t = double(row) / rings;
            const Vec3 center = start + root->normal * (rise * t * (1.45 - 0.45 * t))
                              + along * (sweep * t * t) + around * (lateral * t * t);
            const Vec3 tangent = unit(root->normal * (rise * (1.45 - 0.9 * t))
                                 + along * (2 * sweep * t) + around * (2 * lateral * t));
            const Vec3 radial = unit(cross(tangent, along));
            const Vec3 normal = radial * std::cos(angle) + cross(tangent, radial) * std::sin(angle);
            const Vec3 point = center + normal * (rootRadius * (1.0 - 0.93 * t));
            glNormal3d(normal.x, normal.y, normal.z);
            glVertex3d(point.x, point.y, point.z);
            return point;
        };
        for (int row = 0; row < rings; ++row) {
            // Repeated endpoints join the strips without drawing between hairs.
            if (hasLast) {
                glVertex3d(last.x, last.y, last.z);
                emitRingVertex(row, 0);
            }
            for (int side = 0; side <= sides; ++side) {
                const double angle = tau * (side % sides) / sides;
                emitRingVertex(row, angle);
                last = emitRingVertex(row + 1, angle);
            }
            hasLast = true;
        }
    }
    glEnd();
}

void drawPlyDust(const Ply& ply, const PlySpec& spec, int repeats, GLuint texture) {
    std::mt19937 random(618);
    std::uniform_real_distribution<double> vary(0.0, 1.0);
    constexpr int count = 680;
    const int totalRings = repeats * spec.segments;
    const double length = repeats * spec.pitch;

    glBindTexture(GL_TEXTURE_2D, texture);
    glEnable(GL_TEXTURE_2D);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDepthMask(GL_FALSE);
    glBegin(GL_QUADS);
    for (int tuft = 0; tuft < count; ++tuft) {
        const int index = 4 + static_cast<int>(random() % (totalRings - 8));
        const Fiber& fiber = ply[random() % ply.size()];
        const Vertex* ring = &fiber[(index % spec.segments) * spec.sides];
        const Vertex& root = *std::max_element(ring, ring + spec.sides, [](const Vertex& a, const Vertex& b) {
            return std::hypot(a.position.y, a.position.z) < std::hypot(b.position.y, b.position.z);
        });
        const double x = root.position.x + (index / spec.segments) * spec.pitch - length / 2;
        const Vec3 outward = root.normal;
        const Vec3 along = unit(Vec3{1, 0, 0} - outward * outward.x);
        const Vec3 around = cross(outward, along);
        const double clump = 0.78 + 0.22 * std::sin(8.1 * x + 17 * root.position.z);
        const double rise = clump * (0.019 + 0.027 * vary(random));
        const Vec3 center = Vec3{x, root.position.y, root.position.z}
                          + outward * rise + around * ((vary(random) - 0.5) * 0.063);
        const Vec3 u = (along + around * (vary(random) - 0.5)) * (0.045 + 0.026 * vary(random));
        const float opacity = static_cast<float>(clump * (0.23 + 0.20 * vary(random)));
        glColor4f(1.0f, 0.89f, 0.82f, opacity);
        glNormal3d(outward.x, outward.y, outward.z);

        for (double lean : {-0.8, 0.8}) {
            const Vec3 v = (around + outward * lean) * (0.022 + 0.017 * vary(random));
            const auto corner = [&](double side, double height) {
                const Vec3 point = center + u * side + v * height;
                glTexCoord2d((side + 1) / 2, (height + 1) / 2);
                glVertex3d(point.x, point.y, point.z);
            };
            corner(-1, -1);
            corner(1, -1);
            corner(1, 1);
            corner(-1, 1);
        }
    }
    glEnd();
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
    glDisable(GL_TEXTURE_2D);
}

void drawSwatchFuzz(const Stitch& stitch, int sides, int hairsPerFiber, unsigned seed) {
    std::mt19937 random(seed);
    std::uniform_real_distribution<double> vary(0.0, 1.0);
    glDisable(GL_LIGHTING);
    glBegin(GL_LINES);
    for (const Yarn& period : stitch) {
        for (const Ply& ply : period) {
            for (const Fiber& fiber : ply) {
                const std::size_t rings = fiber.size() / sides;
                for (int hair = 0; hair < hairsPerFiber; ++hair) {
                    const std::size_t ring = 2 + random() % (rings - 4);
                    const std::size_t side = random() % sides;
                    const Vertex& root = fiber[ring * sides + side];
                    const Vec3 axis = unit(fiber[(ring + 1) * sides + side].position
                                        - fiber[(ring - 1) * sides + side].position);
                    const Vec3 across = cross(root.normal, axis);
                    const double length = vary(random);
                    const double lift = 0.012 + 0.071 * std::pow(length, 3);
                    const double sweep = (0.025 + 0.10 * length) * (vary(random) < 0.5 ? -1 : 1);
                    const double curl = (vary(random) - 0.5) * (0.035 + 0.055 * length);
                    const float tint = static_cast<float>(vary(random));
                    const float localLight = static_cast<float>(0.85 + 0.15 * std::max(0.0, root.normal.z));
                    const float opacity = 0.35f + 0.30f * tint;
                    const auto emit = [&](double t) {
                        const Vec3 point = root.position + axis * (sweep * t)
                                         + root.normal * (lift * t * (1.5 - 0.5 * t) - 0.004)
                                         + across * (curl * t * t);
                        glColor4f((0.69f + 0.29f * tint) * localLight,
                                  (0.46f + 0.33f * tint) * localLight,
                                  (0.37f + 0.34f * tint) * localLight,
                                  opacity * static_cast<float>(1 - 0.92 * t));
                        glVertex3d(point.x, point.y, point.z);
                    };
                    constexpr int segments = 4;
                    for (int segment = 0; segment < segments; ++segment) {
                        emit(double(segment) / segments);
                        emit(double(segment + 1) / segments);
                    }
                }
            }
        }
    }
    glEnd();
    glEnable(GL_LIGHTING);
}

struct StitchBounds {
    Vec3 center;
    Vec3 halfSize;
};

StitchBounds fuzzBounds(const Stitch& stitch) {
    Vec3 lo{1e9, 1e9, 1e9};
    Vec3 hi{-1e9, -1e9, -1e9};
    for (const Yarn& period : stitch) {
        for (const Ply& ply : period) {
            for (const Fiber& fiber : ply) {
                for (const Vertex& vertex : fiber) {
                    const Vec3 p = vertex.position;
                    lo = {std::min(lo.x, p.x), std::min(lo.y, p.y), std::min(lo.z, p.z)};
                    hi = {std::max(hi.x, p.x), std::max(hi.y, p.y), std::max(hi.z, p.z)};
                }
            }
        }
    }
    // Leave room for the longest curl beyond the mesh.
    return {(lo + hi) * 0.5, (hi - lo) * 0.5 + Vec3{0.24, 0.24, 0.24}};
}

struct DiffuseLight {
    std::array<GLfloat, 4> direction;
    std::array<GLfloat, 4> color;
};

// Five directions sample a broad window. Two weaker directions fill the
// opposite side and approximate light reflected up from a nearby surface.
constexpr DiffuseLight studioLights[] = {
    {{-0.44f,  0.73f, 0.82f, 0}, {0.058f, 0.056f, 0.053f, 1}},
    {{-1.22f,  0.22f, 0.38f, 0}, {0.066f, 0.063f, 0.059f, 1}},
    {{ 0.83f,  0.78f, 0.40f, 0}, {0.065f, 0.064f, 0.063f, 1}},
    {{-0.48f,  1.20f, 0.12f, 0}, {0.065f, 0.062f, 0.058f, 1}},
    {{-0.40f, -0.24f, 1.18f, 0}, {0.058f, 0.056f, 0.054f, 1}},
    {{ 1.15f, -0.18f, 0.44f, 0}, {0.097f, 0.105f, 0.115f, 1}},
    {{-0.10f, -1.12f, 0.23f, 0}, {0.091f, 0.085f, 0.080f, 1}}
};

struct PaneView {
    double pitch;
    double yaw;
    double zoom = 1;
};

struct PreviewInput {
    std::array<PaneView, 2> views{{{12, -8}, {7, 0}}};
    int activePane = -1;
    bool redraw = true;
    double lastX = 0;
    double lastY = 0;
};

int paneUnderCursor(GLFWwindow* window, double x) {
    int width, height;
    glfwGetWindowSize(window, &width, &height);
    return x < width * 0.5 ? 0 : 1;
}

void bindPreviewInput(GLFWwindow* window, PreviewInput& input) {
    glfwSetWindowUserPointer(window, &input);
    glfwSetMouseButtonCallback(window, [](GLFWwindow* w, int button, int action, int) {
        if (button != GLFW_MOUSE_BUTTON_LEFT) return;
        auto& state = *static_cast<PreviewInput*>(glfwGetWindowUserPointer(w));
        if (action == GLFW_PRESS) {
            glfwGetCursorPos(w, &state.lastX, &state.lastY);
            state.activePane = paneUnderCursor(w, state.lastX);
            state.redraw = true;
        } else if (action == GLFW_RELEASE) {
            state.activePane = -1;
            state.redraw = true;
        }
    });
    glfwSetCursorPosCallback(window, [](GLFWwindow* w, double x, double y) {
        auto& state = *static_cast<PreviewInput*>(glfwGetWindowUserPointer(w));
        if (state.activePane < 0) return;
        PaneView& view = state.views[state.activePane];
        constexpr double degreesPerPixel = 0.42;
        view.yaw = std::remainder(view.yaw + (x - state.lastX) * degreesPerPixel, 360.0);
        view.pitch = std::remainder(view.pitch + (y - state.lastY) * degreesPerPixel, 360.0);
        state.lastX = x;
        state.lastY = y;
        state.redraw = true;
    });
    glfwSetScrollCallback(window, [](GLFWwindow* w, double, double scroll) {
        auto& state = *static_cast<PreviewInput*>(glfwGetWindowUserPointer(w));
        double x, y;
        glfwGetCursorPos(w, &x, &y);
        PaneView& view = state.views[paneUnderCursor(w, x)];
        view.zoom = std::clamp(view.zoom * std::pow(1.12, scroll), 0.60, 3.0);
        state.redraw = true;
    });
    glfwSetWindowFocusCallback(window, [](GLFWwindow* w, int focused) {
        if (!focused) {
            auto& state = *static_cast<PreviewInput*>(glfwGetWindowUserPointer(w));
            state.activePane = -1;
            state.redraw = true;
        }
    });
    glfwSetWindowRefreshCallback(window, [](GLFWwindow* w) {
        static_cast<PreviewInput*>(glfwGetWindowUserPointer(w))->redraw = true;
    });
    glfwSetFramebufferSizeCallback(window, [](GLFWwindow* w, int, int) {
        static_cast<PreviewInput*>(glfwGetWindowUserPointer(w))->redraw = true;
    });
    glfwSetKeyCallback(window, [](GLFWwindow* w, int key, int, int action, int) {
        if (key == GLFW_KEY_ESCAPE && action == GLFW_PRESS) {
            glfwSetWindowShouldClose(w, GLFW_TRUE);
        }
    });
}

void beginPane(int x, int width, int height, double minHalfWidth, double minHalfHeight,
               Vec3 background, double zoom) {
    const double aspect = double(width) / height;
    const double halfHeight = std::max(minHalfHeight, minHalfWidth / aspect) / zoom;
    const double halfWidth = halfHeight * aspect;
    glViewport(x, 0, width, height);
    glEnable(GL_SCISSOR_TEST);
    glScissor(x, 0, width, height);
    glClearColor(static_cast<GLfloat>(background.x), static_cast<GLfloat>(background.y),
                 static_cast<GLfloat>(background.z), 1);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glDisable(GL_SCISSOR_TEST);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glOrtho(-halfWidth, halfWidth, -halfHeight, halfHeight, -20, 20);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    for (std::size_t i = 0; i < std::size(studioLights); ++i) {
        glLightfv(GL_LIGHT0 + static_cast<GLenum>(i), GL_POSITION, studioLights[i].direction.data());
    }
}

int main(int argc, char** argv) {
    const YarnSpec yarnSpec;
    PlySpec spec;
    spec.pitch = yarnSpec.repeatLength / yarnSpec.fiberTurns;
    const int yarnSegments = spec.segments * yarnSpec.fiberTurns;
    const Ply ply = makePlyPeriod(spec);
    const Yarn yarn = makeYarnPeriod(ply, spec, yarnSpec);
    if (!verifyPeriod(ply, spec.segments, spec.sides, spec.pitch)) {
        std::cerr << "Ply period endpoints do not match.\n";
        return EXIT_FAILURE;
    }
    for (const Ply& strand : yarn) {
        if (!verifyPeriod(strand, yarnSegments, spec.sides, yarnSpec.repeatLength)) {
            std::cerr << "Yarn period endpoints do not match.\n";
            return EXIT_FAILURE;
        }
    }

    const StitchPath path(repeats * yarnSpec.repeatLength);
    const Stitch stitch = makeStitch(yarn, yarnSpec.repeatLength, path);
    if (!verifyStitch(stitch, spec.sides, path.stitchWidth())) {
        std::cerr << "Bent yarn does not match across period boundaries.\n";
        return EXIT_FAILURE;
    }

    const std::string_view mode = argc > 1 ? argv[1] : "";
    if (mode == "--check") {
        std::cout << "Ply, curved yarn, and adjacent stitch boundaries match in position and normal.\n";
        return EXIT_SUCCESS;
    }
    const bool smokeClose = mode == "--smoke-close";
    const bool smoke = mode == "--smoke" || smokeClose;
    const bool onWsl = std::getenv("WSL_DISTRO_NAME") != nullptr;
#ifdef __linux__
    if (onWsl) setenv("LP_NUM_THREADS", "3", 0);
#endif
    glfwSetErrorCallback([](int, const char* message) { std::cerr << message << '\n'; });
    if (!glfwInit()) return EXIT_FAILURE;
    glfwWindowHint(GLFW_SAMPLES, onWsl ? 0 : 4);
    glfwWindowHint(GLFW_VISIBLE, smoke ? GLFW_FALSE : GLFW_TRUE);
    GLFWwindow* window = glfwCreateWindow(1280, 720, "Fabric Swatch | PLY (Left) / Swatch (Right)", nullptr, nullptr);
    if (!window) {
        glfwTerminate();
        return EXIT_FAILURE;
    }

    PreviewInput input;
    if (smokeClose) input.views[1].zoom = 2.5;
    bindPreviewInput(window, input);
    glfwMakeContextCurrent(window);
    glfwSwapInterval(1);
    const auto* renderer = glGetString(GL_RENDERER);
    if (renderer) std::cout << "OpenGL renderer: " << renderer << std::endl;
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_LIGHTING);
    for (std::size_t i = 0; i < std::size(studioLights); ++i) {
        const GLenum light = GL_LIGHT0 + static_cast<GLenum>(i);
        glEnable(light);
        glLightfv(light, GL_DIFFUSE, studioLights[i].color.data());
    }
    glColorMaterial(GL_FRONT_AND_BACK, GL_AMBIENT_AND_DIFFUSE);
    glEnable(GL_COLOR_MATERIAL);
    glClearColor(0.075f, 0.095f, 0.13f, 1);
    const GLfloat plyAmbient[] = {0.61f, 0.59f, 0.57f, 1};
    const GLfloat swatchAmbient[] = {0.68f, 0.65f, 0.62f, 1};
    const GLfloat noSpecular[] = {0, 0, 0, 1};
    const GLfloat swatchSpecular[] = {0.25f, 0.23f, 0.21f, 1};
    const GLfloat keySpecular[] = {0.38f, 0.37f, 0.36f, 1};
    glLightfv(GL_LIGHT0, GL_SPECULAR, keySpecular);
    glMaterialf(GL_FRONT_AND_BACK, GL_SHININESS, 12.0f);

    constexpr int columns = 9;
    constexpr int rows = 17;
    constexpr int plyRepeats = 4;
    const double plyLength = plyRepeats * spec.pitch;
    const GLuint texture = makeFiberTexture();
    const GLuint cloudyTexture = makeFiberTexture(true);
    const GLuint dustTexture = makeDustTexture();
    const GLuint stitchList = glGenLists(10);
    const GLuint plyList = stitchList + 1;
    if (stitchList == 0 || texture == 0 || cloudyTexture == 0 || dustTexture == 0) {
        std::cerr << "Could not allocate OpenGL preview resources.\n";
        glfwDestroyWindow(window);
        glfwTerminate();
        return EXIT_FAILURE;
    }
    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
    const StitchShadow shadow(stitch, yarnSegments, spec.sides, path.stitchWidth(), path.rowSpacing());
    const GLuint dragStitchList = stitchList + 3;
    const GLuint closeStitchList = stitchList + 4;
    const GLuint edgeStitchList = stitchList + 5;
    const GLuint closeEdgeStitchList = stitchList + 6;
    const auto compileStitch = [&](GLuint list, int ringStep, int sideStep, double shade) {
        glNewList(list, GL_COMPILE);
        glBindTexture(GL_TEXTURE_2D, texture);
        glEnable(GL_TEXTURE_2D);
        for (const Yarn& period : stitch) {
            for (int strand = 0; strand < plyCount; ++strand) {
                drawPeriod(period[strand], yarnSegments, spec.sides, strand, &shadow, ringStep, sideStep, shade);
            }
        }
        glDisable(GL_TEXTURE_2D);
        glEndList();
    };
    constexpr double interiorShadow = 0.22;
    constexpr double edgeShadow = 0.40;
    compileStitch(stitchList, 8, 2, interiorShadow);
    compileStitch(dragStitchList, 8, 3, interiorShadow);
    compileStitch(closeStitchList, 4, 2, interiorShadow);
    compileStitch(edgeStitchList, 8, 2, edgeShadow);
    compileStitch(closeEdgeStitchList, 4, 2, edgeShadow);
    glNewList(plyList, GL_COMPILE);
    glBindTexture(GL_TEXTURE_2D, cloudyTexture);
    glEnable(GL_TEXTURE_2D);
    for (int repeat = 0; repeat < plyRepeats; ++repeat) {
        glPushMatrix();
        glTranslated(repeat * spec.pitch - plyLength / 2, 0, 0);
        drawPeriod(ply, spec.segments, spec.sides, 1);
        glPopMatrix();
    }
    glDisable(GL_TEXTURE_2D);
    drawFlyaways(ply, spec, plyRepeats);
    drawPlyDust(ply, spec, plyRepeats, dustTexture);
    glEndList();
    const GLuint fuzzList = stitchList + 2;
    glNewList(fuzzList, GL_COMPILE);
    drawSwatchFuzz(stitch, spec.sides, 4, 419);
    glEndList();
    const GLuint closeFuzzList = stitchList + 7;
    bool closeFuzzReady = false;
    const StitchBounds tileBounds = fuzzBounds(stitch);

    const double frameInterval = onWsl ? 1.0 / 20.0 : 1.0 / 30.0;
    double nextFrame = 0;
    do {
        if (!smoke && input.redraw) {
            const double wait = nextFrame - glfwGetTime();
            if (wait > 0) {
                glfwWaitEventsTimeout(wait);
                continue;
            }
        }
        int width, height;
        glfwGetFramebufferSize(window, &width, &height);
        if (input.redraw && width >= 3 && height > 0) {
            input.redraw = false;
            const bool dragging = input.activePane >= 0;
            const int leftWidth = (width - 1) / 2;
            const int rightWidth = width - leftWidth - 1;
            const PaneView& plyView = input.views[0];
            const PaneView& swatchView = input.views[1];
            const bool closeUp = swatchView.zoom > 1.45;
            const GLuint swatchList = dragging ? dragStitchList : (closeUp ? closeStitchList : stitchList);
            const GLuint perimeterList = dragging ? dragStitchList
                : (closeUp ? closeEdgeStitchList : edgeStitchList);

            glClearColor(0.22f, 0.23f, 0.25f, 1);
            glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
            beginPane(0, leftWidth, height, plyLength * 0.58, 0.75f, {0.10, 0.11, 0.12}, plyView.zoom);
            glLightModelfv(GL_LIGHT_MODEL_AMBIENT, plyAmbient);
            glMaterialfv(GL_FRONT_AND_BACK, GL_SPECULAR, noSpecular);
            glRotated(plyView.pitch, 1, 0, 0);
            glRotated(plyView.yaw, 0, 1, 0);
            glRotated(18, 0, 0, 1);
            glCallList(plyList);

            beginPane(leftWidth + 1, rightWidth, height, path.stitchWidth() * (columns * 0.5 + 0.55),
                      path.rowSpacing() * (rows * 0.5 + 0.8), {0.84, 0.82, 0.78}, swatchView.zoom);
            glLightModelfv(GL_LIGHT_MODEL_AMBIENT, swatchAmbient);
            glMaterialfv(GL_FRONT_AND_BACK, GL_SPECULAR, swatchSpecular);
            glRotated(swatchView.pitch, 1, 0, 0);
            glRotated(swatchView.yaw, 0, 1, 0);
            for (int row = 0; row < rows; ++row) {
                for (int column = 0; column < columns; ++column) {
                    glPushMatrix();
                    glTranslated(((columns - 1) * 0.5 - column) * path.stitchWidth(),
                                 (row - (rows - 1) * 0.5) * path.rowSpacing(), 0);
                    const bool edge = row == 0 || row == rows - 1 || column == 0 || column == columns - 1;
                    glCallList(edge ? perimeterList : swatchList);
                    glPopMatrix();
                }
            }
            if (!dragging) {
                if (closeUp && !closeFuzzReady) {
                    for (GLuint variant = 0; variant < 3; ++variant) {
                        glNewList(closeFuzzList + variant, GL_COMPILE);
                        drawSwatchFuzz(stitch, spec.sides, 150, 431 + 89 * variant);
                        glEndList();
                    }
                    closeFuzzReady = true;
                }

                GLdouble view[16]{}, projection[16]{};
                glGetDoublev(GL_MODELVIEW_MATRIX, view);
                glGetDoublev(GL_PROJECTION_MATRIX, projection);
                const Vec3 extent = tileBounds.halfSize;
                const double extentX = std::abs(view[0]) * extent.x + std::abs(view[4]) * extent.y
                                     + std::abs(view[8]) * extent.z;
                const double extentY = std::abs(view[1]) * extent.x + std::abs(view[5]) * extent.y
                                     + std::abs(view[9]) * extent.z;
                const double visibleX = 1 / projection[0] + extentX;
                const double visibleY = 1 / projection[5] + extentY;
                glEnable(GL_BLEND);
                glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
                glDepthMask(GL_FALSE);
                for (int row = 0; row < rows; ++row) {
                    for (int column = 0; column < columns; ++column) {
                        const double x = ((columns - 1) * 0.5 - column) * path.stitchWidth();
                        const double y = (row - (rows - 1) * 0.5) * path.rowSpacing();
                        const Vec3 center = tileBounds.center + Vec3{x, y, 0};
                        const double screenX = view[0] * center.x + view[4] * center.y + view[8] * center.z;
                        const double screenY = view[1] * center.x + view[5] * center.y + view[9] * center.z;
                        if (std::abs(screenX) > visibleX || std::abs(screenY) > visibleY) continue;
                        glPushMatrix();
                        glTranslated(x, y, 0);
                        const GLuint variant = static_cast<GLuint>((row * 19 ^ column * 11) % 3);
                        glCallList(closeUp ? closeFuzzList + variant : fuzzList);
                        glPopMatrix();
                    }
                }
                glDepthMask(GL_TRUE);
                glDisable(GL_BLEND);
            }
            glfwSwapBuffers(window);
            nextFrame = glfwGetTime() + frameInterval;
        }
        if (!smoke) glfwWaitEvents();
    } while (!smoke && !glfwWindowShouldClose(window));

    glDeleteLists(stitchList, 10);
    const GLuint textures[] = {texture, cloudyTexture, dustTexture};
    glDeleteTextures(3, textures);
    const GLenum error = glGetError();
    if (error != GL_NO_ERROR) {
        std::cerr << "OpenGL error: " << error << '\n';
    }
    if (smoke && error == GL_NO_ERROR) {
        std::cout << "Rendered both panes, including a 9-by-17 chain swatch, with OpenGL " << glGetString(GL_VERSION) << '\n';
    }
    glfwDestroyWindow(window);
    glfwTerminate();
    return error == GL_NO_ERROR ? EXIT_SUCCESS : EXIT_FAILURE;
}
