// Search over the knit loop key points (StitchParams in src/stitch.hpp) at a fixed gauge and yarn
// radius. Hard constraint: every loop is pulled through the loop below it, in every test pattern.
// Among those, maximize clearance = min(centerline distance / 2R, curvature radius / R) over all
// patterns. Coordinate descent from the current defaults, then from random perturbations of the
// best so far. Prints values to paste into StitchParams.
// Run: make tune   (args: yarnRadius [restarts] [seed])
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <random>
#include "../src/check.hpp"

static const char* CASES[] = {"KKKKKK\nKKKKKK\nKKKKKK\nKKKKKK", "PPPPPP\nPPPPPP\nPPPPPP\nPPPPPP",
                              "KKKKKK\nPPPPPP\nKKKKKK\nPPPPPP", "KPKPKP\nPKPKPK\nKPKPKP\nPKPKPK",
                              "KKPPKK\nKKPPKK\nKKPPKK\nKKPPKK", "KKPKK\nKPKPK\nPKKKP\nKPKPK\nKKPKK"};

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
    int restarts = argc > 2 ? atoi(argv[2]) : 6;
    std::mt19937 rng(argc > 3 ? atoi(argv[3]) : 1);
    StitchParams& s = sp.stitch;
    float* v[] = {&s.sinkerX, &s.sinkerY, &s.crossX, &s.crossY, &s.legTopX, &s.legTopY, &s.legMid,
                  &s.shoulderX, &s.shoulderY, &s.headY, &s.frontDepth, &s.backDepth, &s.headDepth};
    const char* name[] = {"sinkerX", "sinkerY", "crossX", "crossY", "legTopX", "legTopY", "legMid",
                          "shoulderX", "shoulderY", "headY", "frontDepth", "backDepth", "headDepth"};
    const int N = 13;
    const float lo[N] = {0.02f, -0.3f, 0.2f, 0.0f, 0.0f, 0.5f, 0.1f, -0.1f, 0.8f, 1.0f, 0.0f, 0.0f, 0.0f};
    const float hi[N] = {0.45f, 0.6f, 0.48f, 0.8f, 0.4f, 1.8f, 0.9f, 0.35f, 2.0f, 2.4f, 0.6f, 0.6f, 0.6f};
    const float step0[N] = {0.04f, 0.04f, 0.03f, 0.05f, 0.04f, 0.08f, 0.1f, 0.04f, 0.08f, 0.08f, 0.03f, 0.03f, 0.03f};

    auto show = [&](const char* what, const float* x, float sc) {
        printf("%s", what);
        for (int i = 0; i < N; ++i) printf(" %s %.3f", name[i], x[i]);
        printf(" -> score %.3f\n", sc);
        fflush(stdout);
    };
    float best[N], cur[N];
    for (int i = 0; i < N; ++i) best[i] = *v[i];
    float bestScore = score(sp);
    show("start:", best, bestScore);

    for (int run = 0; run <= restarts; ++run) {
        for (int i = 0; i < N; ++i) {
            float x = best[i];
            if (run > 0) x += std::normal_distribution<float>(0, 2 * step0[i])(rng);
            *v[i] = std::clamp(x, lo[i], hi[i]);
        }
        float sc = score(sp);
        float step[N];
        std::copy(step0, step0 + N, step);
        for (int round = 0; round < 5; ++round) {
            bool improved = true;
            while (improved) {
                improved = false;
                for (int i = 0; i < N; ++i)
                    for (float dir : {1.0f, -1.0f}) {
                        float old = *v[i];
                        *v[i] = std::clamp(old + dir * step[i], lo[i], hi[i]);
                        float t = score(sp);
                        if (t > sc + 1e-4f) { sc = t; improved = true; }
                        else *v[i] = old;
                    }
            }
            for (float& st : step) st *= 0.5f;
        }
        for (int i = 0; i < N; ++i) cur[i] = *v[i];
        char label[32];
        snprintf(label, sizeof label, "run %d:", run);
        show(label, cur, sc);
        if (sc > bestScore) { bestScore = sc; std::copy(cur, cur + N, best); }
    }
    show("best:", best, bestScore);
    printf("(score >= 1 passes; 0..1 interlocked but overlapping; < 0 = -(loops not pulled through))\n");
}
