#include "stitch.hpp"
#include <algorithm>
#include <cmath>

// The loop is a centripetal Catmull-Rom curve through 13 key points: junction, sinker, crossing,
// leg, leg top, shoulder, head, then the same back down the right side (see stitch.hpp). Centripetal
// parameterisation does not overshoot or form cusps between unevenly spaced points. Each end gets
// a phantom point equal to the neighbour's sinker point, so the tangent at a junction is the same
// on both sides and the yarn stays smooth from one stitch into the next.
//
// Why it interlocks (knit): the legs leave the sinker BEHIND, cross z=0 at the bottom of the V
// and run up IN FRONT. One row up, the same column's legs cross z=0 at height crossY + 1 row, just
// inside this loop's shoulders (which are at z=0 near that height), while this loop's head is
// behind them. So each new leg passes from back to front through the old loop. tests/check_geometry
// verifies this with the linking number of every leg against the loop below.

static float sgn(StitchType s) { return s == StitchType::Purl ? -1.0f : 1.0f; }

namespace {
const int KEYS = 13;                  // key points per loop (6 up the left side, head, 6 down)
struct KeyPoints { Vec3 p[KEYS + 2]; };   // phantom, key points, phantom

KeyPoints keyPoints(const StitchContext& ctx, const StitchParams& p) {
    const float W = p.width, H = p.height;
    float s = sgn(ctx.self), sa = sgn(ctx.above);
    // Junction depth is shared with the neighbour: behind for K|K, in front for P|P, z=0 for K|P.
    float zL = -0.5f * (s + sgn(ctx.left)) * p.backDepth;
    float zR = -0.5f * (s + sgn(ctx.right)) * p.backDepth;

    Vec3 cross = {p.crossX * W, p.crossY * H, 0};
    Vec3 top = {p.legTopX * W, p.legTopY * H, 0};
    Vec3 mid = cross + (top - cross) * p.legMid;
    Vec3 half[7] = {
        {0, 0, 0},                                                          // junction (z per side)
        {p.sinkerX * W, p.sinkerY * H, -s * p.backDepth},                   // sinker
        cross,                                                              // crossing (bottom of V)
        {mid.x, mid.y, s * p.frontDepth},                                   // leg, on this loop's side
        // The upper leg turns toward the head, so like the head it takes the side of the stitch
        // worked into this loop. (For a purl under a knit this brings the leg top in front of the
        // knit row's sinker, which lies behind.)
        {top.x, top.y, sa * p.frontDepth},                                  // leg top
        {p.shoulderX * W, p.shoulderY * H, 0.5f * sa * (p.frontDepth - p.headDepth)},  // shoulder
        {0.5f * W, p.headY * H, -sa * p.headDepth},                         // head
    };
    KeyPoints k;
    for (int i = 0; i < 7; ++i) k.p[1 + i] = half[i];
    for (int i = 0; i < 6; ++i) k.p[KEYS - i] = {W - half[i].x, half[i].y, half[i].z};
    k.p[1].z = zL;
    k.p[KEYS].z = zR;
    // Each sinker point sits halfway between this loop's own side and its junction: unchanged for
    // K|K or P|P (the junction is already on that side), half depth for K|P, so the yarn does not
    // kink out to full depth and straight back between a mid-plane junction and the crossing.
    float own = -s * p.backDepth;
    k.p[2].z = 0.5f * (own + zL);
    k.p[KEYS - 1].z = 0.5f * (own + zR);
    // Phantom points: the neighbour's sinker point (same rule, so it is this one reflected through
    // the junction), which makes the junction a smooth pass from one stitch into the next.
    k.p[0] = {-half[1].x, half[1].y, 2 * zL - k.p[2].z};
    k.p[KEYS + 1] = {W + half[1].x, half[1].y, 2 * zR - k.p[KEYS - 1].z};
    return k;
}

// Centripetal Catmull-Rom between b and c (Barry-Goldman form), u in [0,1].
Vec3 catmullRom(const Vec3& a, const Vec3& b, const Vec3& c, const Vec3& d, float u) {
    auto knot = [](const Vec3& x, const Vec3& y) { return std::sqrt(std::max(length(y - x), 1e-6f)); };
    float t0 = 0, t1 = t0 + knot(a, b), t2 = t1 + knot(b, c), t3 = t2 + knot(c, d);
    float t = t1 + u * (t2 - t1);
    Vec3 A1 = a * ((t1 - t) / (t1 - t0)) + b * ((t - t0) / (t1 - t0));
    Vec3 A2 = b * ((t2 - t) / (t2 - t1)) + c * ((t - t1) / (t2 - t1));
    Vec3 A3 = c * ((t3 - t) / (t3 - t2)) + d * ((t - t2) / (t3 - t2));
    Vec3 B1 = A1 * ((t2 - t) / (t2 - t0)) + A2 * ((t - t0) / (t2 - t0));
    Vec3 B2 = A2 * ((t3 - t) / (t3 - t1)) + A3 * ((t - t1) / (t3 - t1));
    return B1 * ((t2 - t) / (t2 - t1)) + B2 * ((t - t1) / (t2 - t1));
}
}  // namespace

Vec3 stitchCurvePoint(const StitchContext& ctx, const StitchParams& p, float t) {
    KeyPoints k = keyPoints(ctx, p);
    const int segs = KEYS - 1;
    float f = std::fmin(std::fmax(t, 0.0f), 1.0f) * segs;
    int i = std::min((int)f, segs - 1);
    return catmullRom(k.p[i], k.p[i + 1], k.p[i + 2], k.p[i + 3], f - i);
}

std::vector<Vec3> stitchControlPoints(const StitchContext& ctx, const StitchParams& p, int n) {
    std::vector<Vec3> pts;
    for (int i = 0; i <= n; ++i) pts.push_back(stitchCurvePoint(ctx, p, (float)i / n));
    pts.front() = {0, 0, pts.front().z};          // exact junctions so neighbours share the point
    pts.back() = {p.width, 0, pts.back().z};
    return pts;
}
