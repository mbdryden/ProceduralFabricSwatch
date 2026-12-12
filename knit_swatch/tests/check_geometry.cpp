// Builds representative grids and reports yarn-yarn distance, curvature, and whether every loop
// is pulled through the loop below it (linking number of vertically adjacent loops). Each case is
// run with rows joined into one yarn (flat knitting with turns at the edges) and as separate rows.
// Also checks that @worked (instruction-order) files convert to the right front view.
// Run: make check            (optional args: yarnRadius samplesPerSegment)
#include <cstdio>
#include <cstdlib>
#include <string>
#include "../src/check.hpp"

static int expectSameGrid(const char* name, const char* worked, const char* front) {
    Pattern a = parsePatternText(worked), b = parsePatternText(front);
    bool ok = a.error.empty() && b.error.empty() && a.grid == b.grid;
    printf("%-44s %s\n", name, ok ? "OK" : "FAIL");
    if (!a.error.empty()) printf("    %s\n", a.error.c_str());
    return ok ? 0 : 1;
}

int main(int argc, char** argv) {
    SwatchParams sp;
    if (argc > 1) sp.yarnRadius = (float)atof(argv[1]);
    if (argc > 2) sp.samplesPerSegment = atoi(argv[2]);
    const char* cases[][2] = {
        {"stockinette (all knit)", "KKKKKKKK\nKKKKKKKK\nKKKKKKKK\nKKKKKKKK\nKKKKKKKK\nKKKKKKKK"},
        {"all purl",               "PPPPPPPP\nPPPPPPPP\nPPPPPPPP\nPPPPPPPP\nPPPPPPPP\nPPPPPPPP"},
        {"garter (K row, P row)",  "KKKKKKKK\nPPPPPPPP\nKKKKKKKK\nPPPPPPPP\nKKKKKKKK\nPPPPPPPP"},
        {"rib 2x2",                "KKPPKKPP\nKKPPKKPP\nKKPPKKPP\nKKPPKKPP\nKKPPKKPP\nKKPPKKPP"},
        {"seed (checkerboard)",    "KPKPKPKP\nPKPKPKPK\nKPKPKPKP\nPKPKPKPK\nKPKPKPKP\nPKPKPKPK"},
    };
    int bad = 0;
    printf("yarn radius %.3f  -> need centerline distance >= %.3f\n", sp.yarnRadius, 2 * sp.yarnRadius);
    for (bool join : {true, false}) {
        sp.joinRows = join;
        printf("\n%s\n", join ? "rows joined (one yarn, turns at the edges)" : "rows as separate strands");
        for (auto& c : cases) {
            Pattern pat = parsePatternText(c[1]);
            if (!pat.error.empty()) { printf("%s: parse error: %s\n", c[0], pat.error.c_str()); return 2; }
            Swatch sw = buildSwatch(pat, sp);
            GeometryReport r = checkSwatch(sw);
            printf("%-24s strands %d  min dist %.3f  violations %d  min curv radius %.3f  interlocked %d/%d  %s\n",
                   c[0], (int)sw.strands.size(), r.minDistance, r.violations, r.minCurvatureRadius,
                   r.loopPairs - r.unlinked, r.loopPairs, r.ok ? "OK" : "FAIL");
            if (!r.ok) ++bad;
            if (r.unlinked)
                printf("    loop (row %d, col %d) is not pulled through by the loop above it\n", r.badRow, r.badCol);
            if (r.violations || r.minCurvatureRadius < sp.yarnRadius)
                printf("    closest pair near (%.2f %.2f %.2f) and (%.2f %.2f %.2f)\n",
                       r.worstA.x, r.worstA.y, r.worstA.z, r.worstB.x, r.worstB.y, r.worstB.z);
        }
    }

    printf("\n@worked (instructions) -> front view\n");
    // Garter: knit every row. Seen from the front, WS rows show purl bumps. Front files list the top row first.
    bad += expectSameGrid("garter: knit every row", "@worked\nKKKK\nKKKK\nKKKK\nKKKK", "PPPP\nKKKK\nPPPP\nKKKK");
    // Stockinette: knit RS rows, purl WS rows.
    bad += expectSameGrid("stockinette: K RS, P WS", "@worked\nKKKK\nPPPP\nKKKK", "KKKK\nKKKK\nKKKK");
    // RS rows are worked right to left, so the first stitch written is the rightmost one.
    // Row 1 "K3, P1" -> front "PKKK". Row 2 (WS) "K1, P3": first stitch is the leftmost, swapped -> "PKKK".
    bad += expectSameGrid("row direction and WS swap", "@worked\nKKKP\nKPPP", "PKKK\nPKKK");
    return bad ? 1 : 0;
}
