// Coordinate search over the knit loop shape (StitchParams depth / legDepth / loopHeight / pinch /
// flatness) at a fixed gauge. Hard constraint: every loop is pulled through the loop below it, in
// every test pattern. Among those, maximize clearance = min(centerline distance / 2R,
// curvature radius / R) over all patterns. Prints values to paste into StitchParams (src/stitch.hpp).
// Run: make tune   (args: yarnRadius)
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include "../src/check.hpp"

static const char* CASES[] = {"KKKKKK\nKKKKKK\nKKKKKK\nKKKKKK", "PPPPPP\nPPPPPP\nPPPPPP\nPPPPPP",
                              "KKKKKK\nPPPPPP\nKKKKKK\nPPPPPP", "KPKPKP\nPKPKPK\nKPKPKP\nPKPKPK",
                              "KKPPKK\nKKPPKK\nKKPPKK\nKKPPKK"};

// >= 1: passes. 0..1: interlocked but yarns overlap. < 0: minus the number of loops not pulled through.
static float score(const SwatchParams& sp) {
    float worst = 10;
    int unlinked = 0;
    for (const char* c : CASES) {
        GeometryReport r = checkSwatch(buildSwatch(parsePatternText(c), sp));
        unlinked += r.unlinked;
        worst = std::min(worst, std::min(r.minDistance / (2 * sp.yarnRadius),
                                         r.minCurvatureRadius / sp.yarnRadius));
    }
    return unlinked ? -(float)unlinked : worst;
}

int main(int argc, char** argv) {
    SwatchParams sp;
    if (argc > 1) sp.yarnRadius = (float)atof(argv[1]);
    StitchParams& s = sp.stitch;
    float* v[] = {&s.depth, &s.legDepth, &s.loopHeight, &s.pinch, &s.flatness};
    const char* name[] = {"depth", "legDepth", "loopHeight", "pinch", "flatness"};
    float step[] = {0.10f, 0.05f, 0.2f, 0.04f, 0.2f};
    const float lo[] = {0.15f, 0.05f, 1.1f, 0.0f, 0.3f}, hi[] = {0.9f, 0.6f, 2.4f, 0.4f, 1.5f};
    auto show = [&](const char* what, float sc) {
        printf("%s", what);
        for (int i = 0; i < 5; ++i) printf(" %s %.3f", name[i], *v[i]);
        printf(" -> score %.3f\n", sc);
        fflush(stdout);
    };
    float best = score(sp);
    show("start:", best);
    for (int round = 0; round < 6; ++round) {
        bool improved = true;
        while (improved) {
            improved = false;
            for (int i = 0; i < 5; ++i)
                for (float dir : {1.0f, -1.0f}) {
                    float old = *v[i];
                    *v[i] = std::clamp(old + dir * step[i], lo[i], hi[i]);
                    float sc = score(sp);
                    if (sc > best + 1e-4f) { best = sc; improved = true; }
                    else *v[i] = old;
                }
        }
        show("  ", best);
        for (float& st : step) st *= 0.5f;
    }
    show("best:", best);
    printf("(score >= 1 passes; 0..1 interlocked but overlapping; < 0 = -(loops not pulled through))\n");
}
