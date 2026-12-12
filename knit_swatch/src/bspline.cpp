#include "bspline.hpp"

Vec3 evalCubicBSegment(const Vec3& P0, const Vec3& P1, const Vec3& P2, const Vec3& P3, float t) {
    float t2 = t * t, t3 = t2 * t;
    float b0 = (1 - t) * (1 - t) * (1 - t) / 6.0f;
    float b1 = (3 * t3 - 6 * t2 + 4) / 6.0f;
    float b2 = (-3 * t3 + 3 * t2 + 3 * t + 1) / 6.0f;
    float b3 = t3 / 6.0f;
    return P0 * b0 + P1 * b1 + P2 * b2 + P3 * b3;
}

std::vector<CurveSample> sampleBSpline(const std::vector<Vec3>& ctrl, int spp, bool clampEnds) {
    std::vector<CurveSample> out;
    if (ctrl.size() < 2 || spp < 1) return out;

    std::vector<Vec3> Q;
    if (clampEnds) { Q.push_back(ctrl.front()); Q.push_back(ctrl.front()); }
    Q.insert(Q.end(), ctrl.begin(), ctrl.end());
    if (clampEnds) { Q.push_back(ctrl.back()); Q.push_back(ctrl.back()); }
    if (Q.size() < 4) return out;

    int segs = (int)Q.size() - 3;
    for (int i = 0; i < segs; ++i) {
        int kEnd = (i == segs - 1) ? spp : spp - 1;   // include t=1 only on the last segment
        for (int k = 0; k <= kEnd; ++k) {
            CurveSample cs;
            cs.p = evalCubicBSegment(Q[i], Q[i + 1], Q[i + 2], Q[i + 3], (float)k / spp);
            cs.s = 0; cs.t = {0, 0, 0};
            out.push_back(cs);
        }
    }
    // Arc length and tangents. Finite differences are used because the analytic derivative
    // is exactly zero at a clamped end (three identical control points).
    for (size_t i = 1; i < out.size(); ++i)
        out[i].s = out[i - 1].s + length(out[i].p - out[i - 1].p);
    for (size_t i = 0; i < out.size(); ++i) {
        size_t a = (i == 0) ? 0 : i - 1, b = (i + 1 == out.size()) ? i : i + 1;
        out[i].t = normalize(out[b].p - out[a].p);
    }
    return out;
}
