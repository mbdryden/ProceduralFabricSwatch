#include "stitch.hpp"
#include <cmath>

// Parametric knit loop, u = 2*pi*t:
//   x = width  * (t + pinch * sin 2u)      sin 2u > 0 on the lower legs (pinched in toward the
//                                          centre), < 0 around the head (widened)
//   y = height * loopHeight * (1 - cos u) / 2
//   z = legDepth * s_self * legs(u) - depth * (s_self * sinker(u) + s_above * head(u))
//       (plus a narrow blend to the shared junction depth at both ends)
// where legs/head/sinker are the positive parts of -cos 2u / cos 2u in each quarter of the loop.
// Because loopHeight > 1, the head of row r sits at the height of row r+1's lower legs. Those legs
// run from row r+1's sinker (behind for knit) to its legs (in front), passing INSIDE the widened
// head, so each loop is pulled through the one below it. tests/check_geometry verifies this
// topologically (linking number of vertically adjacent loops).

static float sgn(StitchType s) { return s == StitchType::Purl ? -1.0f : 1.0f; }

Vec3 stitchCurvePoint(const StitchContext& ctx, const StitchParams& p, float t) {
    const float PI = 3.14159265358979f;
    float u = 2 * PI * t;
    float c2 = std::cos(2 * u);
    float s = sgn(ctx.self), sa = sgn(ctx.above);

    auto pw = [&](float v) { return v > 0 ? std::pow(v, p.flatness) : 0.0f; };
    float legs = pw(-c2);
    float head = (u > 0.5f * PI && u < 1.5f * PI) ? pw(c2) : 0.0f;
    float sinkL = (u < 0.5f * PI) ? pw(c2) : 0.0f;
    float sinkR = (u > 1.5f * PI) ? pw(c2) : 0.0f;
    // Sinker depth AT the junction is shared with the neighbour: behind for K|K, in front for P|P,
    // the mid-plane for K|P. Just inside the stitch the yarn is back on its own side (behind for a
    // knit), because that is where it comes up through the loop below.
    float zL = -0.5f * (s + sgn(ctx.left)) * p.depth;
    float zR = -0.5f * (s + sgn(ctx.right)) * p.depth;
    float wL = std::exp(-(t / 0.03f) * (t / 0.03f));
    float wR = std::exp(-((1 - t) / 0.03f) * ((1 - t) / 0.03f));

    Vec3 q;
    q.x = p.width * (t + p.pinch * std::sin(2 * u));
    q.y = p.height * p.loopHeight * 0.5f * (1 - std::cos(u));
    q.z = p.legDepth * s * legs - p.depth * s * (sinkL + sinkR) - p.depth * sa * head +
          (zL + p.depth * s) * wL + (zR + p.depth * s) * wR;
    return q;
}

std::vector<Vec3> stitchControlPoints(const StitchContext& ctx, const StitchParams& p, int n) {
    std::vector<Vec3> pts;
    for (int i = 0; i <= n; ++i) pts.push_back(stitchCurvePoint(ctx, p, (float)i / n));
    pts.front() = {0, 0, pts.front().z};          // exact junctions so neighbours share the point
    pts.back() = {p.width, 0, pts.back().z};
    return pts;
}
