#include "check.hpp"
#include <algorithm>
#include <cstdint>
#include <unordered_map>

std::vector<Vec3> stitchLoop(const Swatch& sw, int row, int col) {
    const LoopRange& L = sw.loops[row][col];
    const auto& cv = sw.strands[L.strand];
    int a = L.a, b = L.b;
    std::vector<Vec3> out;
    for (int i = a; i <= b; ++i) out.push_back(cv[i].p);
    return out;   // closing chord b -> a is implicit
}

std::vector<Vec3> legThroughPath(const Swatch& sw, int row, int col, bool rightLeg) {
    const LoopRange& L = sw.loops[row][col];
    const auto& cv = sw.strands[L.strand];
    int a = L.a, b = L.b, m = (a + b) / 2;
    std::vector<Vec3> out;
    if (!rightLeg) for (int i = a; i <= m; ++i) out.push_back(cv[i].p);   // sinker -> head apex
    else           for (int i = b; i >= m; --i) out.push_back(cv[i].p);
    // Close far outside the fabric: straight up from the apex, back behind everything, and down to
    // the sinker from directly behind it. Only the yarn part can pass through the loop below.
    Vec3 S = out.front(), A = out.back();
    const float F = 50.0f;
    out.push_back({A.x, A.y + F, A.z});
    out.push_back({A.x, A.y + F, -F});
    out.push_back({S.x, S.y, -F});
    return out;   // closing segment back to S is implicit
}

double linkingNumber(const std::vector<Vec3>& A, const std::vector<Vec3>& B) {
    // Klenin & Langowski (2000): exact solid angle subtended by each segment pair.
    auto clamp1 = [](double v) { return v < -1 ? -1.0 : (v > 1 ? 1.0 : v); };
    auto nrm = [](Vec3 v) { return normalize(v); };
    double sum = 0;
    size_t na = A.size(), nb = B.size();
    for (size_t i = 0; i < na; ++i) {
        Vec3 p1 = A[i], p2 = A[(i + 1) % na];
        for (size_t j = 0; j < nb; ++j) {
            Vec3 p3 = B[j], p4 = B[(j + 1) % nb];
            Vec3 r13 = p3 - p1, r14 = p4 - p1, r23 = p3 - p2, r24 = p4 - p2;
            Vec3 n1 = nrm(cross(r13, r14)), n2 = nrm(cross(r14, r24));
            Vec3 n3 = nrm(cross(r24, r23)), n4 = nrm(cross(r23, r13));
            double om = std::asin(clamp1(dot(n1, n2))) + std::asin(clamp1(dot(n2, n3))) +
                        std::asin(clamp1(dot(n3, n4))) + std::asin(clamp1(dot(n4, n1)));
            double sg = dot(cross(p4 - p3, p2 - p1), r13);
            sum += (sg > 0 ? om : -om);
        }
    }
    return sum / (4 * 3.14159265358979);
}

namespace { struct Ref { int strand; int idx; }; }

GeometryReport checkSwatch(const Swatch& sw, float sepFactor) {
    GeometryReport rep;
    const float R = sw.radius, lim = 2.0f * R, cell = lim;
    auto key = [](int x, int y, int z) {
        return ((int64_t)(x + 1024) << 42) | ((int64_t)(y + 1024) << 21) | (int64_t)(z + 1024);
    };
    std::unordered_map<int64_t, std::vector<Ref>> grid;
    for (int r = 0; r < (int)sw.strands.size(); ++r)
        for (int i = 0; i < (int)sw.strands[r].size(); ++i) {
            Vec3 p = sw.strands[r][i].p;
            grid[key((int)std::floor(p.x / cell), (int)std::floor(p.y / cell), (int)std::floor(p.z / cell))]
                .push_back({r, i});
        }

    for (int r = 0; r < (int)sw.strands.size(); ++r) {
        const auto& cv = sw.strands[r];
        for (int i = 0; i < (int)cv.size(); ++i) {
            Vec3 p = cv[i].p;
            int cx = (int)std::floor(p.x / cell), cy = (int)std::floor(p.y / cell), cz = (int)std::floor(p.z / cell);
            for (int dx = -1; dx <= 1; ++dx) for (int dy = -1; dy <= 1; ++dy) for (int dz = -1; dz <= 1; ++dz) {
                auto it = grid.find(key(cx + dx, cy + dy, cz + dz));
                if (it == grid.end()) continue;
                for (const Ref& o : it->second) {
                    if (o.strand < r || (o.strand == r && o.idx <= i)) continue;   // each pair once
                    if (o.strand == r && std::fabs(sw.strands[o.strand][o.idx].s - cv[i].s) < sepFactor * R) continue;
                    Vec3 q = sw.strands[o.strand][o.idx].p;
                    float d = length(p - q);
                    if (d < rep.minDistance) { rep.minDistance = d; rep.worstA = p; rep.worstB = q; }
                    if (d < lim) ++rep.violations;
                }
            }
        }
        // Minimum radius of curvature from consecutive triples (circumradius).
        for (size_t i = 1; i + 1 < cv.size(); ++i) {
            Vec3 a = cv[i - 1].p, b = cv[i].p, c = cv[i + 1].p;
            float ab = length(b - a), bc = length(c - b), ca = length(a - c);
            float area2 = length(cross(b - a, c - a));
            if (area2 > 1e-9f) rep.minCurvatureRadius = std::min(rep.minCurvatureRadius, ab * bc * ca / (2.0f * area2));
        }
    }
    for (int r = 0; r + 1 < (int)sw.loops.size(); ++r)
        for (int col = 0; col < (int)sw.loops[r].size(); ++col) {
            std::vector<Vec3> ring = stitchLoop(sw, r, col);
            double lkL = linkingNumber(ring, legThroughPath(sw, r + 1, col, false));
            double lkR = linkingNumber(ring, legThroughPath(sw, r + 1, col, true));
            ++rep.loopPairs;
            // Each leg, traced from its sinker up to the head, must pass through the loop below
            // exactly once, both in the same direction (back->front for knit, front->back for purl).
            if (std::fabs(std::fabs(lkL) - 1.0) > 0.25 || std::fabs(lkL - lkR) > 0.25) {
                if (rep.unlinked++ == 0) { rep.badRow = r; rep.badCol = col; }
            }
        }
    rep.ok = (rep.violations == 0) && (rep.minCurvatureRadius >= R) && (rep.unlinked == 0);
    return rep;
}
