#include "tube.hpp"

static Vec3 reflect(Vec3 v, Vec3 axis, float c) {   // c = dot(axis,axis)
    return v - axis * (2.0f / c * dot(axis, v));
}

std::vector<Vec3> rotationMinimizingFrame(const std::vector<CurveSample>& c) {
    std::vector<Vec3> frame;
    if (c.empty()) return frame;
    frame.reserve(c.size());
    Vec3 t0 = c[0].t;
    Vec3 helper = (std::fabs(t0.y) < 0.9f) ? Vec3{0, 1, 0} : Vec3{1, 0, 0};
    Vec3 r = normalize(cross(t0, helper));
    frame.push_back(r);
    for (size_t i = 1; i < c.size(); ++i) {   // propagate the frame from sample i-1 to i
        Vec3 v1 = c[i].p - c[i - 1].p;
        float c1 = dot(v1, v1);
        if (c1 > 1e-12f) {
            Vec3 rL = reflect(r, v1, c1);
            Vec3 tL = reflect(c[i - 1].t, v1, c1);
            Vec3 v2 = c[i].t - tL;
            float c2 = dot(v2, v2);
            r = (c2 > 1e-12f) ? reflect(rL, v2, c2) : rL;
        }
        r = normalize(r - c[i].t * dot(r, c[i].t));   // re-orthogonalize against drift
        frame.push_back(r);
    }
    return frame;
}

void appendTube(Mesh& mesh, const std::vector<CurveSample>& c, float radius, int sides) {
    if (c.size() < 2 || sides < 3) return;
    const float PI2 = 6.28318530718f;
    std::vector<Vec3> frame = rotationMinimizingFrame(c);

    unsigned base = (unsigned)mesh.verts.size();
    for (size_t i = 0; i < c.size(); ++i) {
        Vec3 r = frame[i];
        Vec3 s = cross(c[i].t, r);
        for (int j = 0; j <= sides; ++j) {
            float a = PI2 * j / sides;
            Vec3 n = r * std::cos(a) + s * std::sin(a);
            mesh.verts.push_back({c[i].p + n * radius, n, c[i].t, c[i].s, (float)j / sides});
        }
    }
    unsigned ring = (unsigned)sides + 1;
    for (size_t i = 0; i + 1 < c.size(); ++i)
        for (int j = 0; j < sides; ++j) {
            unsigned a = base + (unsigned)i * ring + j, b = a + 1, d = a + ring, e = d + 1;
            mesh.indices.insert(mesh.indices.end(), {a, d, b, b, d, e});
        }
}
