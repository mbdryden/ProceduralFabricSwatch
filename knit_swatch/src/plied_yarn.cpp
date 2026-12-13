#include "plied_yarn.hpp"
#include <algorithm>
#include <cmath>
#include <random>
#include <thread>

namespace {
const float TAU = 6.28318530718f;

float smoothstep(float a, float b, float x) {
    float t = std::min(1.0f, std::max(0.0f, (x - a) / (b - a)));
    return t * t * (3 - 2 * t);
}

// samples with central-difference tangents and cumulative arc length
std::vector<CurveSample> toCurve(const std::vector<Vec3>& p) {
    std::vector<CurveSample> c(p.size());
    float s = 0;
    for (size_t i = 0; i < p.size(); ++i) {
        if (i > 0) s += length(p[i] - p[i - 1]);
        size_t a = (i == 0) ? 0 : i - 1, b = std::min(i + 1, p.size() - 1);
        c[i] = {p[i], normalize(p[b] - p[a]), s};
    }
    return c;
}

// Yarn centerline points that shade their surroundings.
struct Occluder { Vec3 p; int strand; float s; };

// Uniform grid over the occluders, stored flat (cell start offsets + sorted indices): this runs
// once per vertex, so it avoids hashing and per-cell containers.
struct Grid {
    float cell = 1;
    int nx = 1, ny = 1, nz = 1;
    Vec3 lo;
    std::vector<int> start, items;
    int clampi(int v, int n) const { return v < 0 ? 0 : (v >= n ? n - 1 : v); }
    int cx(float v, float o, int n) const { return clampi((int)std::floor((v - o) / cell), n); }
    void build(const std::vector<Occluder>& occ, float cellSize) {
        cell = cellSize;
        Vec3 hi = lo = occ.empty() ? Vec3{} : occ[0].p;
        for (const Occluder& o : occ) {
            lo = {std::min(lo.x, o.p.x), std::min(lo.y, o.p.y), std::min(lo.z, o.p.z)};
            hi = {std::max(hi.x, o.p.x), std::max(hi.y, o.p.y), std::max(hi.z, o.p.z)};
        }
        nx = (int)((hi.x - lo.x) / cell) + 1; ny = (int)((hi.y - lo.y) / cell) + 1; nz = (int)((hi.z - lo.z) / cell) + 1;
        std::vector<int> cellOf(occ.size());
        start.assign((size_t)nx * ny * nz + 1, 0);
        for (size_t i = 0; i < occ.size(); ++i) {
            const Vec3& p = occ[i].p;
            cellOf[i] = (cx(p.z, lo.z, nz) * ny + cx(p.y, lo.y, ny)) * nx + cx(p.x, lo.x, nx);
            ++start[cellOf[i] + 1];
        }
        for (size_t c = 1; c < start.size(); ++c) start[c] += start[c - 1];
        items.resize(occ.size());
        std::vector<int> fill(start.begin(), start.end() - 1);
        for (size_t i = 0; i < occ.size(); ++i) items[fill[cellOf[i]]++] = (int)i;
    }
    // calls f(i) for occluders in the 3x3x3 cells around p
    template <class F> void near(const Vec3& p, F f) const {
        int x = (int)std::floor((p.x - lo.x) / cell), y = (int)std::floor((p.y - lo.y) / cell),
            z = (int)std::floor((p.z - lo.z) / cell);
        const int* st = start.data();
        const int* it = items.data();
        for (int k = std::max(0, z - 1); k <= std::min(nz - 1, z + 1); ++k)
            for (int j = std::max(0, y - 1); j <= std::min(ny - 1, y + 1); ++j) {
                int row = (k * ny + j) * nx;
                int a = st[row + std::max(0, x - 1)], b = st[row + std::min(nx - 1, x + 1) + 1];
                for (int q = a; q < b; ++q) f(it[q]);
            }
    }
};

// Where each ply vertex sits on the yarn: strand and dense-centerline sample.
struct Anchor { int strand, sample; };
}

PliedYarn buildPliedYarn(const Swatch& sw, const PlyLook& look) {
    PliedYarn out;
    const float R = sw.radius;
    const float outer = look.plyOrbit + look.fiberOrbit + look.fiberRadius;   // her yarn radius
    const float k = R / outer;
    const float repeat = k * look.repeatLength;
    const float plyTurnLength = repeat / std::max(1, std::abs(look.plyTurns));
    const float orbit = k * look.plyOrbit;
    const float plyRadius = k * (look.fiberOrbit + look.fiberRadius);
    const float step = plyTurnLength / std::max(4, look.samplesPerTurn);
    const int ring = look.sides + 1;
    out.scale = k;
    out.fiberPitch = repeat / std::max(1, look.fiberTurns);
    out.fibersPerPly = look.fibersPerPly;

    std::vector<std::vector<CurveSample>> dense(sw.strandControlPoints.size());
    std::vector<Anchor> anchor;                       // one per vertex
    struct Range { unsigned first, count; int strand; };
    std::vector<Range> plyRanges;                     // vertex range of each (strand, ply) tube
    std::vector<Occluder> occ;

    for (size_t s = 0; s < sw.strandControlPoints.size(); ++s) {
        const auto& ctrl = sw.strandControlPoints[s];
        if (ctrl.size() < 2 || sw.strands[s].empty()) continue;
        // Resample the same B-spline densely enough to follow the ply twist.
        float seg = sw.strands[s].back().s / (float)(ctrl.size() - 1);
        int sps = std::min(96, std::max(2, (int)std::ceil(seg / step)));
        dense[s] = sampleBSpline(ctrl, sps, true);
        const auto& d = dense[s];
        std::vector<Vec3> frame = rotationMinimizingFrame(d);

        // The plies are independent: build each one's vertices on its own thread, then append them
        // in ply order so the result does not depend on the thread count.
        struct PlyOut { std::vector<PliedVertex> verts; std::vector<unsigned> indices; };
        std::vector<PlyOut> plyOut(std::max(0, look.plies));
        auto buildPly = [&](int p) {
            std::vector<Vec3> pts(d.size());
            for (size_t i = 0; i < d.size(); ++i) {
                float th = TAU * p / look.plies + TAU * look.plyTurns * d[i].s / repeat;
                Vec3 b = cross(d[i].t, frame[i]);
                pts[i] = d[i].p + (frame[i] * std::cos(th) + b * std::sin(th)) * orbit;
            }
            Mesh m;
            appendTube(m, toCurve(pts), plyRadius, look.sides);
            PlyOut& po = plyOut[p];
            po.verts.reserve(m.verts.size());
            // fibers are placed by angle around the ply measured from the ply's outward direction
            // (yarn axis -> ply axis), turning with yarn length: phi = 2*pi*(f/fibers + s/fiberPitch).
            // So give each vertex u = yarn arc length and v = its angle from that outward direction.
            // The tube's own v starts at its rotation-minimizing frame; add that frame's angle from the
            // outward direction, unwrapped ring to ring so v stays continuous for interpolation.
            float prevOffset = 0;
            for (size_t i = 0; i * ring < m.verts.size(); ++i) {
                const TubeVertex& v0 = m.verts[i * ring];          // angle 0: normal = frame direction
                Vec3 e1 = pts[i] - d[i].p;
                e1 = normalize(e1 - v0.tangent * dot(e1, v0.tangent));
                Vec3 e2 = cross(v0.tangent, e1);
                float offset = std::atan2(dot(v0.normal, e2), dot(v0.normal, e1)) / TAU;
                if (i > 0) offset -= std::round(offset - prevOffset);
                prevOffset = offset;
                for (int j = 0; j < ring; ++j) {
                    const TubeVertex& tv = m.verts[i * ring + j];
                    po.verts.push_back({tv.pos, tv.normal, tv.tangent, d[i].s, tv.v + offset, (float)p, 1.0f});
                }
            }
            po.indices = std::move(m.indices);
        };
        {
            std::vector<std::thread> pool;
            for (int p = 0; p < look.plies; ++p) pool.emplace_back(buildPly, p);
            for (std::thread& th : pool) th.join();
        }
        for (int p = 0; p < look.plies; ++p) {
            PlyOut& po = plyOut[p];
            unsigned base = (unsigned)out.verts.size();
            out.verts.insert(out.verts.end(), po.verts.begin(), po.verts.end());
            for (size_t k = 0; k < po.verts.size(); ++k) anchor.push_back({(int)s, (int)(k / ring)});
            for (unsigned idx : po.indices) out.indices.push_back(base + idx);
            plyRanges.push_back({base, (unsigned)po.verts.size(), (int)s});
        }

        float spacing = d.back().s / std::max<size_t>(1, d.size() - 1);
        int stride = std::max(1, (int)std::lround(0.5f * R / std::max(1e-6f, spacing)));
        for (size_t i = 0; i < d.size(); i += stride) occ.push_back({d[i].p, (int)s, d[i].s});
    }

    // Contact shading. Two parts:
    //  - crevice: the side of a ply that faces the other plies (into the yarn) is darker
    //  - contact: other stretches of yarn within a few radii, on the side the surface faces
    //    (the role of the baked depth map in her StitchShadow)
    //
    // Every vertex of one ring (same ply, same centerline sample) lies within R of that sample, so
    // the occluders within 4R of any of them are all within 5R of the sample. They are gathered
    // once per ring and then tested per vertex: the same result as a per-vertex search, about an
    // order of magnitude less work. Rings are independent, so they are shaded on all cores.
    const float reach = 4 * R, gather = reach + R;
    Grid grid;
    grid.build(occ, gather);
    const Occluder* occData = occ.data();
    PliedVertex* verts = out.verts.data();
    const size_t ringCount = out.verts.size() / ring;
    auto shadeRings = [&](size_t firstRing, size_t endRing) {
        std::vector<int> nearby;
        for (size_t ri = firstRing; ri < endRing; ++ri) {
            const size_t v0 = ri * ring;
            const Anchor& an = anchor[v0];
            const CurveSample& c = dense[an.strand][an.sample];
            nearby.clear();
            grid.near(c.p, [&](int i) {
                const Occluder& o = occData[i];
                if (o.strand == an.strand && std::fabs(o.s - c.s) < 3 * R) return;
                Vec3 dv = o.p - c.p;
                if (dot(dv, dv) <= gather * gather) nearby.push_back(i);
            });
            for (int j = 0; j < ring; ++j) {
                PliedVertex& v = verts[v0 + j];
                Vec3 radial = v.pos - c.p;
                radial = normalize(radial - c.t * dot(radial, c.t));
                float crevice = 0.68f + 0.32f * smoothstep(-0.4f, 0.7f, dot(v.normal, radial));
                float sum = 0;
                for (int i : nearby) {
                    Vec3 dv = occData[i].p - v.pos;
                    float dist = length(dv);
                    if (dist > reach || dist < 1e-6f) continue;
                    float facing = dot(v.normal, dv) / dist;
                    if (facing > 0) sum += facing * (1 - smoothstep(1.2f * R, reach, dist));
                }
                v.ao = crevice * std::max(0.35f, 1 - 0.09f * sum);
            }
        }
    };
    unsigned threads = std::max(1u, std::min(16u, std::thread::hardware_concurrency()));
    std::vector<std::thread> pool;
    for (unsigned t = 0; t < threads; ++t)
        pool.emplace_back(shadeRings, ringCount * t / threads, ringCount * (t + 1) / threads);
    for (std::thread& th : pool) th.join();

    // Fuzz: short loose fibers rooted on the outward side of the plies (her drawSwatchFuzz),
    // with sizes rescaled from her yarn radius to this one.
    std::mt19937 rng(419);
    std::uniform_real_distribution<float> U(0.0f, 1.0f);
    const float hs = R / 0.18f;   // hair sizes, rescaled (swatch yarn radius ~0.27; a bit longer here)
    for (size_t s = 0; s < dense.size(); ++s) {
        if (dense[s].size() < 8) continue;
        std::vector<const Range*> mine;
        for (const Range& r : plyRanges) if (r.strand == (int)s) mine.push_back(&r);
        int hairs = (int)(look.hairsPerRadius * dense[s].back().s / R);
        for (int h = 0; h < hairs; ++h) {
            const Range& r = *mine[rng() % mine.size()];
            unsigned rings = r.count / ring;
            if (rings < 6) continue;
            unsigned vi = r.first + (2 + rng() % (rings - 4)) * ring + rng() % look.sides;
            const PliedVertex& root = out.verts[vi];
            const CurveSample& c = dense[s][anchor[vi].sample];
            Vec3 radial = root.pos - c.p;
            radial = normalize(radial - c.t * dot(radial, c.t));
            if (dot(root.normal, radial) < 0.3f) continue;   // must start on the outside of the yarn
            Vec3 axis = root.tangent;
            Vec3 across = cross(root.normal, axis);
            float len = U(rng);
            float lift = hs * (0.012f + 0.071f * len * len * len);
            float sweep = hs * (0.025f + 0.10f * len) * (U(rng) < 0.5f ? -1.0f : 1.0f);
            float curl = hs * (U(rng) - 0.5f) * (0.035f + 0.055f * len);
            float tint = U(rng);
            float opacity = 0.35f + 0.30f * tint;
            auto emit = [&](float t) {
                Vec3 p = root.pos + axis * (sweep * t) + root.normal * (lift * t * (1.5f - 0.5f * t) - 0.004f * hs)
                       + across * (curl * t * t);
                out.hairs.push_back({p, 0.69f + 0.29f * tint, 0.46f + 0.33f * tint, 0.37f + 0.34f * tint,
                                     opacity * (1 - 0.92f * t)});
            };
            const int segments = 4;
            for (int g = 0; g < segments; ++g) { emit((float)g / segments); emit((float)(g + 1) / segments); }
        }
    }
    return out;
}

std::vector<unsigned char> fiberGrainTexture(int size) {
    // value noise on a lattice that wraps on both axes (same hash and weights as makeFiberTexture)
    auto noise = [](double u, double v, int nx, int ny, unsigned seed) {
        auto sample = [=](int x, int y) {
            unsigned h = unsigned(x % nx) * 0x9e3779b9u ^ unsigned(y % ny) * 0x85ebca6bu ^ seed;
            h ^= h >> 16; h *= 0x7feb352du; h ^= h >> 15;
            return double(h & 65535u) / 65535.0;
        };
        double x = u * nx, y = v * ny;
        int ix = (int)x, iy = (int)y;
        auto smooth = [](double a) { return a * a * (3 - 2 * a); };
        double a = smooth(x - ix), b = smooth(y - iy);
        double bottom = sample(ix, iy) * (1 - a) + sample(ix + 1, iy) * a;
        double top = sample(ix, iy + 1) * (1 - a) + sample(ix + 1, iy + 1) * a;
        return bottom * (1 - b) + top * b;
    };
    std::vector<unsigned char> px((size_t)size * size);
    for (int y = 0; y < size; ++y)
        for (int x = 0; x < size; ++x) {
            double u = (x + 0.5) / size, v = (y + 0.5) / size;
            double grain = 0.57 * noise(u, v, 14, 68, 301u) + 0.29 * noise(u, v, 36, 110, 701u)
                         + 0.14 * noise(u, v, 64, 61, 193u);
            double broad = 0.08 * (noise(u, v, 9, 31, 811u) - 0.5);
            double b = std::min(1.0, std::max(0.0, 0.90 + 0.32 * (grain - 0.5) + broad));
            px[(size_t)y * size + x] = (unsigned char)(255 * b);
        }
    return px;
}
