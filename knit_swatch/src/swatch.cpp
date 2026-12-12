#include "swatch.hpp"
#include <algorithm>

namespace {
struct PendingLoop { int row, col, ctrlA, ctrlB; };   // control-point indices within the strand
}

Swatch buildSwatch(const Pattern& pat, const SwatchParams& sp) {
    Swatch sw;
    sw.radius = sp.yarnRadius;
    sw.width = pat.width * sp.stitch.width;
    sw.height = pat.rows * sp.stitch.height;
    const auto& g = pat.grid;
    const int n = sp.pointsPerStitch;
    const float W = sp.stitch.width, H = sp.stitch.height;
    sw.loops.assign(g.size(), std::vector<LoopRange>(pat.width));

    std::vector<std::vector<Vec3>> strands;
    std::vector<std::vector<PendingLoop>> pending;

    for (int r = 0; r < (int)g.size(); ++r) {
        // Row r left to right (front view), stitch c spanning local control points c*n .. (c+1)*n.
        std::vector<Vec3> row;
        int w = (int)g[r].size();
        for (int c = 0; c < w; ++c) {
            StitchContext ctx;
            ctx.self = g[r][c];
            ctx.above = (r + 1 < (int)g.size()) ? g[r + 1][c] : ctx.self;
            ctx.left = (c > 0) ? g[r][c - 1] : ctx.self;
            ctx.right = (c + 1 < w) ? g[r][c + 1] : ctx.self;
            std::vector<Vec3> st = stitchControlPoints(ctx, sp.stitch, n);
            Vec3 off = {c * W, r * H, 0};
            // Adjacent stitches share a junction point: skip the first point except for stitch 0.
            for (size_t i = (c == 0 ? 0 : 1); i < st.size(); ++i) row.push_back(st[i] + off);
        }
        // The loop shape is symmetric, so working a row the other way is the same points reversed.
        bool rtl = rowWorkedRightToLeft(r);
        int L = (int)row.size();
        if (rtl) std::reverse(row.begin(), row.end());
        auto local = [&](int i) { return rtl ? L - 1 - i : i; };

        if (!(sp.joinRows && r > 0)) { strands.emplace_back(); pending.emplace_back(); }
        std::vector<Vec3>& ctrl = strands.back();
        if (!ctrl.empty()) {
            // Turning loop at the edge: from the end of the previous row up to the start of this
            // one, bulging outward past the edge so it clears the edge stitches.
            Vec3 E = ctrl.back(), S = row.front();
            float out = (E.x > 0.5f * sw.width) ? 1.0f : -1.0f;
            float reach = sp.turnReach * W;
            ctrl.push_back({E.x + out * 0.6f * reach, E.y + 0.15f * H, E.z});
            ctrl.push_back({E.x + out * reach, 0.5f * (E.y + S.y), 0.5f * (E.z + S.z)});
            ctrl.push_back({S.x + out * 0.6f * reach, S.y - 0.15f * H, S.z});
        }
        int base = (int)ctrl.size();
        ctrl.insert(ctrl.end(), row.begin(), row.end());
        for (int c = 0; c < w; ++c) {
            int a = base + local(c * n), b = base + local((c + 1) * n);
            pending.back().push_back({r, c, a, b});   // a = start in yarn order (b < a when rtl)
        }
    }

    for (size_t s = 0; s < strands.size(); ++s) {
        sw.strands.push_back(sampleBSpline(strands[s], sp.samplesPerSegment, true));
        int last = (int)sw.strands.back().size() - 1;
        // With the clamped spline (2 extra copies of each end point), the curve passes closest to
        // control point k at the start of segment k+1, i.e. sample (k+1)*samplesPerSegment.
        auto sample = [&](int k) {
            if (k == 0) return 0;
            if (k == (int)strands[s].size() - 1) return last;
            return std::min(last, (k + 1) * sp.samplesPerSegment);
        };
        for (const PendingLoop& p : pending[s]) {
            int a = sample(p.ctrlA), b = sample(p.ctrlB);
            sw.loops[p.row][p.col] = {(int)s, std::min(a, b), std::max(a, b)};
        }
        appendTube(sw.mesh, sw.strands.back(), sp.yarnRadius, sp.tubeSides);
        sw.strandControlPoints.push_back(std::move(strands[s]));
    }
    return sw;
}
